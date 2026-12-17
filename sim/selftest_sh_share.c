#define _DEFAULT_SOURCE
/* selftest_sh_share.c - THE SEAHORSE'S SHARE OF THE PIECES (0.4.5, the 0.4.4 audit's SPS-12; Strato 12-01: "we'll widen the
 * choices the seahorse can make for 0.4.5"). Since 0.3.6 a grippable blade always outscored a post in sh_pick, so in a grown tank
 * the castle, the coral, the reef cluster and the volcano were never held; 0.4.4 gave the tree alone a share (SH_TREE_P).
 *
 *   --sh-share [hours] [grass]   (hidden, a measure): over `hours` of the tank's time (6) with every bed held at `grass` (0.55;
 *                                -1: every frond at its own ceiling),
 *                                for each mix of owned pieces, the percent of the seahorse's holds on each thing it holds.
 *                                PT_SH_SHARE_OLD=1: the 0.4.4 rule (tank_debug_sh_share_old), for the before column.
 *   --selftest-sh-share          A  grown grass and the castle at its third stage: at least SHS_CASTLE_MIN of the holds on the castle
 *                                B  grown grass and the castle, coral, reef cluster, volcano and tree: each at least SHS_EACH_MIN,
 *                                   the blades the largest share and SHS_BLADES_MIN+ (every world), no piece held twice running
 *                                C  no pieces: the post draw never runs (the random stream as before)
 *                                D  the castle alone, the grass cut low, from its rear tower: the towers held as 0.4.4 held them
 *                                PT_SH_SHARE_OLD=1 is its control: A and B must FAIL (make check-sh-share-control)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tank.h"
#include "advisor.h"
#include "progression.h"

const char *sim_shelf_dir(void);
goal_t advisor_rules(const tank_t *t, int fish_idx, bool request);
void tank_debug_sh_share_old(bool on);
long tank_debug_sh_post_draws(void);
static tank_t T;
static char sav[600];

enum { C_GRASS, C_LEAF, C_CASTLE, C_CORAL, C_REEF, C_VOLCANO, C_TREE, C_SAND, C_N };
static const char *CN[C_N] = { "grass", "leaf", "castle", "coral", "reef", "volcano", "tree", "sand" };
enum { M_CASTLE = 1, M_CORAL = 2, M_REEF = 4, M_VOLCANO = 8, M_SWORD = 16, M_TREE = 32 };

static int cat_now(void) {
    if (T.sh_akind == SH_ANCHOR_BLADE) return tank_veg_kind(&T, T.sh_bed) == VEG_KIND_SWORD ? C_LEAF : C_GRASS;
    if (T.sh_akind == SH_ANCHOR_POST)
        return T.sh_aitem == 2 ? C_CASTLE : T.sh_aitem == 3 ? C_CORAL : T.sh_aitem == 4 ? C_REEF : T.sh_aitem == 9 ? C_VOLCANO : C_TREE;
    return C_SAND;
}
/* a tank with the seahorse, the pieces in `mix` (each at its default spot, grown: the castle at its third stage), the beds at g */
static void beds_at(float g) {   /* g < 0: every frond at its own ceiling (a tank left to grow) */
    for (int b = 0; b < tank_veg_beds(&T); b++) {
        if (g >= 0) { tank_veg_set(&T, b, g); continue; }
        for (int i = 0; i < VEG_FRONDS_MAX; i++) T.veg_h[b][i] = tank_veg_cap(b, i);
        tank_veg_sync(&T);
    }
}
static void setup(uint32_t seed, int mix, float g) {
    remove(sav); tank_init(&T, seed); progression_boot(&T); progression_setup_done(&T);
    for (int i = 0; i < MAX_FOOD; i++) T.food[i].alive = false;
    T.sd_balance = 100000;
    progression_buy(&T, 7);
    if (mix & M_CASTLE) { progression_buy(&T, 2); T.castle_stage = 3; }
    if (mix & M_CORAL) { progression_buy(&T, 3); T.coral_growth = CORAL_FULL; }
    if (mix & M_REEF) { progression_buy(&T, 4); T.cluster_growth = 1; }
    if (mix & M_VOLCANO) progression_buy(&T, 9);
    if (mix & M_SWORD) progression_buy(&T, 0);
    if (mix & M_TREE) progression_buy(&T, 12);
    beds_at(g);
    if (!tank_crit_in(&T, SD_ITEM_SEAHORSE)) T.sd_unlocks |= SD_ITEM_SEAHORSE;
    tank_seahorse_place(&T);
}
/* hours of the tank's time by day, the beds held at g: the holds by what was held; `twice` = a piece taken straight after itself */
static int run(int hours, float g, int cnt[C_N], int *twice) {
    memset(cnt, 0, sizeof(int) * C_N); *twice = 0;
    int holds = 0, last_kind = -1, last_item = -2; float last_x = -1, last_y = -1; bool was_perch = false;
    for (long k = 0; k < (long)hours * 3600 * 10; k++) {
        tank_tick(&T, 0.1f, advisor_rules); T.night = false; T.light_override = true; T.light_on = true;
        if (k % 600 == 0) beds_at(g);   /* (held at that height) */
        const bool perch = T.sh_mode == SH_PERCH && !T.sh_hitched;
        if (perch && (!was_perch || T.sh_akind != last_kind || T.sh_aitem != last_item || T.sh_ax != last_x || T.sh_ay != last_y)) {
            if (T.sh_akind == SH_ANCHOR_POST && last_kind == SH_ANCHOR_POST && last_item == T.sh_aitem) (*twice)++;
            holds++; cnt[cat_now()]++;
            last_kind = T.sh_akind; last_item = T.sh_aitem; last_x = T.sh_ax; last_y = T.sh_ay;
        }
        was_perch = perch;
    }
    return holds;
}
static void init_save(void) {
    snprintf(sav, sizeof sav, "%s-shshare-%dx%d.sav", sim_shelf_dir(), TANK_W, TANK_H);
    setenv("POCKET_TANK_SAVE", sav, 1); remove(sav);
    if (getenv("PT_SH_SHARE_OLD")) tank_debug_sh_share_old(true);
}

int sh_share_table(int hours, float g) {
    init_save();
    static const struct { const char *name; int mix; } MX[] = {
        { "none", 0 }, { "castle", M_CASTLE }, { "coral", M_CORAL }, { "reef", M_REEF }, { "volcano", M_VOLCANO },
        { "sword", M_SWORD }, { "tree", M_TREE }, { "castle+tree", M_CASTLE | M_TREE },
        { "4 posts", M_CASTLE | M_CORAL | M_REEF | M_VOLCANO }, { "all", M_CASTLE | M_CORAL | M_REEF | M_VOLCANO | M_SWORD | M_TREE } };
    printf("sh-share: %s rule, grass %.2f, %d h each\n%-12s %6s", getenv("PT_SH_SHARE_OLD") ? "0.4.4" : "this build's", g, hours, "mix", "holds");
    for (int c = 0; c < C_N; c++) printf(" %8s", CN[c]);
    printf("  twice\n");
    for (unsigned m = 0; m < sizeof MX / sizeof MX[0]; m++) {
        setup(300 + m, MX[m].mix, g);
        int cnt[C_N], twice; const int holds = run(hours, g, cnt, &twice);
        printf("%-12s %6d", MX[m].name, holds);
        for (int c = 0; c < C_N; c++) printf(" %7.1f%%", holds ? 100.0 * cnt[c] / holds : 0.0);
        printf("  %d\n", twice);
    }
    remove(sav);
    return 0;
}

#define SHS_CASTLE_MIN 0.15f   /* A: the castle alone in grown grass */
#define SHS_EACH_MIN   0.04f   /* B: each of five pieces */
#define SHS_BLADES_MIN 0.30f   /* B: the blades (int-045 G2 12-02: on the big screens it went piece to piece, the blades 18%) */
int selftest_sh_share(void) {
    init_save();
    int nfail = 0; const int hours = getenv("PT_SH_SHARE_HOURS") ? atoi(getenv("PT_SH_SHARE_HOURS")) : 6;
    #define SHF(...) do { printf("FAIL: sh-share: "); printf(__VA_ARGS__); printf("\n"); nfail++; } while (0)
    int cnt[C_N], twice;
    {   /* A */
        setup(71, M_CASTLE, 0.55f);
        const int holds = run(hours, 0.55f, cnt, &twice); const float s = holds ? (float)cnt[C_CASTLE] / holds : 0;
        if (holds < 40 || s < SHS_CASTLE_MIN) SHF("A: grown grass and the castle: %d of %d holds on the castle (%.0f%%), want %.0f%%+", cnt[C_CASTLE], holds, s * 100, SHS_CASTLE_MIN * 100);
        if (twice) SHF("A: the castle taken %d times straight after itself", twice);
        printf("sh-share A: %d h, %d holds, castle %d (%.0f%%), blades %d\n", hours, holds, cnt[C_CASTLE], s * 100, cnt[C_GRASS]);
    }
    {   /* B */
        setup(72, M_CASTLE | M_CORAL | M_REEF | M_VOLCANO | M_TREE, 0.55f);
        const int holds = run(hours, 0.55f, cnt, &twice);
        static const int P[5] = { C_CASTLE, C_CORAL, C_REEF, C_VOLCANO, C_TREE };
        for (int k = 0; k < 5; k++) {
            const float s = holds ? (float)cnt[P[k]] / holds : 0;
            if (s < SHS_EACH_MIN) SHF("B: five pieces: %d of %d holds on the %s (%.1f%%), want %.0f%%+ each", cnt[P[k]], holds, CN[P[k]], s * 100, SHS_EACH_MIN * 100);
            if (cnt[C_GRASS] <= cnt[P[k]]) SHF("B: the %s (%d) as many holds as the blades (%d)", CN[P[k]], cnt[P[k]], cnt[C_GRASS]);
        }
        if (holds && cnt[C_GRASS] < SHS_BLADES_MIN * holds) SHF("B: the blades %d of %d holds (%.0f%%), want %.0f%%+ - piece to piece?", cnt[C_GRASS], holds, 100.0 * cnt[C_GRASS] / holds, SHS_BLADES_MIN * 100);
        if (twice) SHF("B: a piece taken %d times straight after itself", twice);
        printf("sh-share B: %d h, %d holds: blades %d, castle %d, coral %d, reef %d, volcano %d, tree %d\n", hours, holds, cnt[C_GRASS], cnt[C_CASTLE], cnt[C_CORAL], cnt[C_REEF], cnt[C_VOLCANO], cnt[C_TREE]);
    }
    {   /* C */
        setup(73, 0, 0.55f);
        const long d0 = tank_debug_sh_post_draws();
        const int holds = run(hours < 3 ? hours : 3, 0.55f, cnt, &twice);
        if (tank_debug_sh_post_draws() != d0 || holds < 40) SHF("C: no pieces: the post draw ran %ld times in %d holds (want 0 in 40+)", tank_debug_sh_post_draws() - d0, holds);
        printf("sh-share C: no pieces: %d holds, the post draw %ld times\n", holds, tank_debug_sh_post_draws() - d0);
    }
    {   /* D (int-045's review 12-02): the castle alone, the grass cut under SH_MIN_H, set on the rear tower. No blade to take and the
           castle the piece it is on: no draw, no skip - tower to tower, the nearest, exactly as 0.4.4 (the same towers in the same order).
           d4babcd1 skipped the castle's other towers once its first had been scored: rear <-> left, never the far-left */
        float seq[2][24]; int ns[2] = { 0, 0 };
        for (int r = 0; r < 2; r++) {
            tank_debug_sh_share_old(r == 1);
            setup(74, M_CASTLE, 0.15f);
            const float cx = tank_decor_x(&T, 2), fy = tank_decor_fy(&T, 2);
            T.sh_akind = SH_ANCHOR_POST; T.sh_aitem = 2; T.sh_ax = cx + 39; T.sh_ay = fy - 128; T.sh_ahw = 5; T.sh_aref = cx;   /* (tank.c sh_posts: the rear tower) */
            T.sh_front = T.sh_front_want = tank_decor_z(&T, 2) == DECOR_Z_FRONT; T.sh_x = T.sh_tx = T.sh_ax; T.sh_y = T.sh_ty = T.sh_ay;
            T.sh_mode = SH_PERCH; T.sh_stay = 1; T.sh_land = 0;
            float lx = T.sh_ax, ly = T.sh_ay;
            for (long k = 0; k < 3600L * 10 && ns[r] < 24; k++) {
                tank_tick(&T, 0.1f, advisor_rules); T.night = false; T.light_override = true; T.light_on = true;
                if (k % 600 == 0) beds_at(0.15f);
                if (T.sh_mode == SH_PERCH && !T.sh_hitched && (T.sh_ax != lx || T.sh_ay != ly)) {
                    lx = T.sh_ax; ly = T.sh_ay;
                    seq[r][ns[r]++] = T.sh_akind == SH_ANCHOR_POST && T.sh_aitem == 2 ? T.sh_ax - cx : 9999;
                }
            }
        }
        tank_debug_sh_share_old(getenv("PT_SH_SHARE_OLD") != NULL);
        bool same = ns[0] == ns[1] && ns[0] >= 6;
        for (int j = 0; same && j < ns[0]; j++) same = seq[0][j] == seq[1][j];
        if (!same) {
            SHF("D: the castle alone, grass cut low, from the rear tower: this build's towers vs 0.4.4's (want the same):");
            for (int r = 0; r < 2; r++) { printf("   %s:", r ? "0.4.4" : "this "); for (int j = 0; j < ns[r]; j++) printf(" %+.0f", seq[r][j]); printf("\n"); }
        }
        printf("sh-share D: castle alone, grass 0.15, from the rear tower: %d holds, %s 0.4.4's (", ns[0], same ? "the same as" : "NOT");
        for (int j = 0; j < ns[0] && j < 6; j++) printf("%s%+.0f", j ? " " : "", seq[0][j]);
        printf(" ...)\n");
    }
    remove(sav);
    printf("selftest-sh-share: %s\n", nfail ? "FAIL" : "PASS");
    return nfail ? 1 : 0;
}
