#define _DEFAULT_SOURCE   /* setenv under -std=c11 (glibc) */
/* write044.c - `fishsim --write-044 <out dir>`: real boards written by the 0.4.4 build (rel-0.4.4 17bef0e7), the fixtures
 * of --selftest-upgrade-044 (0.4.5 release prep). Not part of any release: built only in a scratch copy of 0.4.4, kept in
 * the repo as sim/testdata/upgrade-044/write044.c so the fixtures can be told apart and made again. write042.c's way,
 * with what 0.4.3 and 0.4.4 sold and saved.
 * Each board is a directory with everything the sim's board keeps: tank.sav (+ .visitors), storage.bin (the shelf: the
 * tanks on it, their saves), frame/ (the NVS records), and a sidecar want.txt: what 0.4.4 itself reads back after a boot
 * of the same directory (the board as a keeper would see it; upgrade044_dump.inc).
 *   plain   a new tank: the two starter fish named, an hour lived
 *   full    five fish: a PARAGON (a part kept), one READY TO EVOLVE (its three shown), one that DECLINED its three (the
 *           wait), one NEXT DOOR, and a fry made in THE FISH LAB (body and fins stretched, named); every item 0.4.4 sold
 *           (the pumpkin out of the shop): the castle in all three stages and LOCKED, the coral SHELVED, the seahorse
 *           SHELVED (the critter cap) and the OCTOPUS (named), the FESTIVE TREE; every critter named, two backgrounds (one
 *           of 0.4.2's), SELECTIVE BREEDING with a pair set, a day lived
 *   jelly   a crew board: the fish tank on the glass (the plant and the cluster shelved, the volcano and the tree locked,
 *           the castle at its starter, the crab named, 14 visitors collected: a page and the book), a SUNSET jelly tank, a
 *           PIRANHA tank and a MINNOWS tank on the shelf
 *   jellyon the jelly board again with the JELLY tank on the glass */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tank.h"
#include "advisor.h"
#include "progression.h"
#include "render.h"
#include "shelf.h"
#include "collection.h"
#include "gift.h"
#include "notice.h"
#include "setup.h"

const char *sim_shelf_dir(void);
goal_t advisor_rules(const tank_t *t, int fish_idx, bool request);
void sim_clock_shift(int64_t s);
void sim_clock_freeze(int on);

static tank_t T;
static gift_book_t G;
static char s_dir[600];
static int fails;
static bool s_fixed;                                  /* finish(): a tank's seed its own, as the 0.4.5 test boots it */
#define WF(...) do { printf("FAIL: write-044: "); printf(__VA_ARGS__); printf("\n"); fails++; } while (0)

static void board_env(const char *out, const char *name) {
    char p[800];
    snprintf(s_dir, sizeof s_dir, "%s/%s", out, name);
    char cmd[1400]; snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s/frame'", s_dir, s_dir); (void)system(cmd);
    snprintf(p, sizeof p, "%s/tank.sav", s_dir); setenv("POCKET_TANK_SAVE", p, 1);
    snprintf(p, sizeof p, "%s/storage.bin", s_dir); setenv("POCKET_TANK_STORAGE", p, 1);
    snprintf(p, sizeof p, "%s/frame", s_dir); setenv("POCKET_TANK_FRAME", p, 1);
    snprintf(p, sizeof p, "%s/wifi.txt", s_dir); setenv("POCKET_TANK_WIFI", p, 1);
    snprintf(p, sizeof p, "%s/code.txt", s_dir); setenv("POCKET_TANK_BOARD_CODE_FILE", p, 1);
    unsetenv("POCKET_TANK_BOARD_CODE"); setenv("POCKET_TANK_CREW", "1", 1);
}
static void boot(void) {                              /* main.c's order, as selftest_move.c */
    render_give_modal_close(); render_reset_close(); render_tap_press_end();
    if (setup_active()) setup_cancel(&T);
    progression_debug_bowl_type(-1);
    shelf_boot(clock_port_now_unix());
    static uint32_t boots;
    tank_init(&T, s_fixed ? 5 + 7919u * shelf_now()->id : 5 + 7919u * shelf_now()->id + 104729u * ++boots);   /* (fixed per tank while the board is read: the test's boots are fewer) */
    memset(&G, 0, sizeof G); G.persist = true; gift_attach(&T, &G);
    progression_set_jelly(shelf_now()->type == SHELF_TYPE_JELLY);
    progression_boot(&T);
    progression_swap_carry(&T);
    notice_sync(&T);
}
static void live(float s) { for (int i = 0; i < (int)(s * 25); i++) { tank_tick(&T, 0.04f, advisor_rules); progression_tick(&T, 0.04f); } }
static bool swap_to(int i) {
    static uint16_t thumb[200 * 200]; int w, h; render_shelf_thumb_size(&w, &h);
    for (int k = 0; k < w * h; k++) thumb[k] = (uint16_t)(k * 7);
    if (!progression_save(&T)) return false;
    progression_carry_t c; progression_carry_take(&T, &c);
    if (!shelf_swap(i, thumb, w, h, &c, sizeof c, clock_port_now_unix())) return false;
    boot();
    return true;
}
static int shelf_of_type(int type) { for (int i = 0; i < shelf_count(); i++) if (shelf_get(i)->type == type) return i; return -1; }
static int item_of(uint32_t bit) { for (int k = 0; k < SD_ITEM_COUNT; k++) if (SD_ITEMS[k].bit == bit) return k; return -1; }
static void fish_tank(int n, const char *const *names) {
    progression_setup_done(&T);
    while (T.n_fish < n) tank_add_fish(&T, 0, 1);
    while (progression_newborn() >= 0) progression_newborn_done(&T);
    for (int i = 0; i < T.n_fish && names[i]; i++) snprintf(T.fish[i].name, sizeof T.fish[i].name, "%s", names[i]);
}
static void collect(int j) {                          /* a visitor's COLLECT, as selftest_coll.c */
    fish_t *v = &T.fish[N_FISH_MAX]; *v = T.fish[0];
    v->uid = 0x77000000u + (uint32_t)j; v->stage = (stage_t)(1 + j % 3);
    v->color = 0x102030u * (uint32_t)(j % 7 + 1) & 0xffffff; v->shape = (uint8_t)(j % SHAPE_N); v->fins = (uint8_t)(j % FINS_N);
    v->evo = 0; v->evo_offer = 0; v->evo_wait = 0; v->evo_declined = 0;
    snprintf(v->name, sizeof v->name, "v%d", j);
    T.vis_used[0] = true; T.vis_badge[0] = (int8_t)(j % 4); T.vis_home[0] = 0x7100 + (uint32_t)j; T.vis_since[0] = T.clock;
    snprintf(T.vis_home_name[0], sizeof T.vis_home_name[0], "%s", j % 5 ? "" : "SAM'S REEF");
    if (!collection_add(&T, 0)) WF("COLLECT %d refused", j);
    T.vis_used[0] = false;
}

/* what a keeper would see (upgrade044_dump.inc: the same text in the 0.4.4 writer and the 0.4.5 test) */
#include "upgrade044_dump.inc"
static void finish(void) {                            /* saved, booted again by 0.4.4, every tank's read and save kept beside the board */
    if (!progression_save(&T)) WF("%s: the save", s_dir);
    sim_clock_freeze(1);                              /* (the board read at one second: a DORMANT tank lives nothing at its SWAP IN) */
    s_fixed = true; boot();
    char p[800]; snprintf(p, sizeof p, "%s/want.txt", s_dir);
    FILE *o = fopen(p, "w"); if (!o) { WF("no %s", p); return; }
    FILE *pre = fopen("/dev/null", "w"); char tmp[700]; snprintf(tmp, sizeof tmp, "%s/frame", s_dir);   /* every tank read once first: a */
    up_board_as(pre, tmp, swap_to, "pre"); fclose(pre);                          /* fresh one is made, the read below is a reload */
    { char cmd[900]; snprintf(cmd, sizeof cmd, "rm -f '%s'/pre-*.bin", tmp); (void)system(cmd); }
    fprintf(o, "now %lld\n", (long long)clock_port_now_unix());
    up_board(o, s_dir, swap_to);
    fclose(o);
    s_fixed = false; sim_clock_freeze(0);
    printf("write-044: %s (%d fish, %d on the shelf, %d SD)\n", s_dir, T.n_fish, shelf_count(), (int)T.sd_balance);
}
static bool buy_bit(uint32_t bit) {
    int k = item_of(bit); if (k < 0) return false;
    bool ok = progression_buy(&T, k); printf("write-044: buy %s %s\n", SD_ITEMS[k].name, ok ? "ok" : "refused"); return ok;
}

int write_044(const char *out) {
    static const char *const FIVE[] = { "otto", "mira", "pip", "lalo", NULL };
    /* plain */
    board_env(out, "plain"); boot(); fish_tank(2, FIVE); live(60); sim_clock_shift(3600); boot(); live(5); finish();
    /* full */
    board_env(out, "full"); boot(); fish_tank(4, FIVE);
    progression_sd_grant(&T, 30000);
    for (int k = 0; k < SD_ITEM_COUNT; k++) {
        if (SD_ITEMS[k].bit == SD_ITEM_OCTOPUS) continue;                  /* (after the seahorse is shelved: CRIT_CAP) */
        if (T.sd_unlocks & SD_ITEMS[k].bit) continue;
        bool ok = progression_buy(&T, k); printf("write-044: buy %s %s\n", SD_ITEMS[k].name, ok ? "ok" : "refused");
    }
    { const int c = item_of(SD_ITEM_CASTLE);                                /* the castle's two upgrades: stage 3 */
      while (progression_stage(&T, c) < progression_stages(c)) if (!progression_buy(&T, c)) { WF("the castle's stage %d", progression_stage(&T, c) + 1); break; } }
    if (!progression_shelve(&T, item_of(SD_ITEM_SEAHORSE))) WF("shelve the seahorse");
    if (!buy_bit(SD_ITEM_OCTOPUS)) WF("the octopus");
    if (!progression_bg_buy(&T, 1) || !progression_bg_buy(&T, 9)) WF("backgrounds");
    tank_set_crit_name(&T, CRIT_NAME_SNAIL, "turbo"); tank_set_crit_name(&T, CRIT_NAME_URCHIN, "spike");
    tank_set_crit_name(&T, CRIT_NAME_CRAB, "pinch"); tank_set_crit_name(&T, CRIT_NAME_SEAHORSE, "kelpy");
    tank_set_crit_name(&T, CRIT_NAME_OCTOPUS, "inky");
    if (!progression_lock(&T, item_of(SD_ITEM_CASTLE), true)) WF("lock the castle");
    if (!progression_shelve(&T, item_of(SD_ITEM_CORAL))) WF("shelve the coral");
    if (!progression_breed_buy(&T)) WF("breeding buy");
    if (!progression_breed_pair(&T, 1, 3)) WF("the pair");
    if (!progression_lab_buy(&T)) WF("THE FISH LAB");
    {   /* a fry made to order: its own body and fins, a name */
        fish_t r = T.fish[0]; memset(r.name, 0, sizeof r.name); snprintf(r.name, sizeof r.name, "labby");
        r.evo = 0; r.evo_offer = 0; r.evo_wait = 0; r.evo_declined = 0; r.shape = 1; r.fins = 2; r.pattern = 1; r.color = 0x30a0e0; r.fin = 0xe0c040;
        tank_set_body(&r, 19.0f, 8.0f); for (int k = 0; k < 3; k++) tank_set_fin_len(&r, k, 1.3f - 0.2f * k);
        if (progression_lab_pour(&T, &r) < 0) WF("the lab's pour (why %d)", progression_lab_why(&T));
        while (progression_newborn() >= 0) progression_newborn_done(&T);
    }
    live(60);
    T.fish[0].stage = STAGE_ELDER; T.fish[0].evo = 0; T.fish[0].evo_offer = 0; tank_evo_roll(&T, &T.fish[0]);   /* a PARAGON */
    if (!progression_evo_keep(&T, 0, 1)) WF("otto's KEEP");
    T.fish[1].stage = STAGE_ELDER; T.fish[1].evo = 0; T.fish[1].evo_offer = 0; tank_evo_roll(&T, &T.fish[1]);   /* READY, shown */
    progression_evo_shown(&T, 1);
    T.fish[2].stage = STAGE_ELDER; T.fish[2].evo = 0; T.fish[2].evo_offer = 0; tank_evo_roll(&T, &T.fish[2]);   /* DECLINED: the wait */
    if (!progression_evo_decline(&T, 2)) WF("pip's NONE");
    progression_save(&T);
    live(120); sim_clock_shift(86400); boot(); live(30);
    T.fish[3].away = true;                            /* next door when it was saved (save_t.link_away) */
    finish();
    /* jelly, then jellyon */
    for (int on = 0; on < 2; on++) {
        board_env(out, on ? "jellyon" : "jelly"); boot(); fish_tank(3, FIVE);
        progression_sd_grant(&T, 5000);
        static const uint32_t BUY[] = { SD_ITEM_PLANT, SD_ITEM_CLUSTER, SD_ITEM_VOLCANO, SD_ITEM_CRAB, SD_ITEM_CASTLE, SD_ITEM_TREE };
        for (size_t b = 0; b < sizeof BUY / sizeof BUY[0]; b++) if (!(T.sd_unlocks & BUY[b]) && !buy_bit(BUY[b])) WF("buy %08x", BUY[b]);
        if (!progression_shelve(&T, item_of(SD_ITEM_PLANT)) || !progression_shelve(&T, item_of(SD_ITEM_CLUSTER))) WF("shelve the plant, the cluster");
        if (!progression_lock(&T, item_of(SD_ITEM_VOLCANO), true) || !progression_lock(&T, item_of(SD_ITEM_TREE), true)) WF("lock the volcano, the tree");
        tank_set_crit_name(&T, CRIT_NAME_CRAB, "sid");
        for (int j = 0; j < 14; j++) collect(j);
        live(30); progression_save(&T);
        if (shelf_new_kind(SHELF_TYPE_JELLY, 1, clock_port_now_unix()) < 0) WF("a jelly tank");
        if (shelf_new(SHELF_TYPE_PIRANHA, clock_port_now_unix()) < 0) WF("a piranha tank");
        if (shelf_new(SHELF_TYPE_MINNOWS, clock_port_now_unix()) < 0) WF("a minnows tank");
        int j = shelf_of_type(SHELF_TYPE_JELLY);
        if (j < 0 || !swap_to(j)) WF("into the jelly tank");
        live(30);
        if (!on) { int f = shelf_of_type(SHELF_TYPE_FISH); if (f < 0 || !swap_to(f)) WF("back to the fish tank"); live(10); }
        finish();
    }
    printf(fails ? "write-044: %d FAILED\n" : "write-044: ok\n", fails);
    return fails ? 1 : 0;
}
