#define _DEFAULT_SOURCE   /* setenv under -std=c11 (glibc) */
/* selftest_upgrade044.c - --selftest-upgrade-044 (0.4.5 release prep, 2026-12-16): THE 0.4.4 SAVE UPGRADE.
 * Whole boards written by the 0.4.4 build itself (rel-0.4.4 17bef0e7, sim/testdata/upgrade-044: write044.c made them, in
 * the rectangle's world) boot on this build with nothing lost. selftest_upgrade042.c's way: each board is everything a
 * sim board keeps - the tank's save and its blobs (.visitors), the shelf's storage (every tank on it and its save), the
 * frame records - and 0.4.4's own read of it (want.txt, upgrade044_dump.inc: every tank in turn, SWAP IN, back).
 *   plain    a new tank, two named fish
 *   full     five fish: a PARAGON, one READY TO EVOLVE (shown), one that DECLINED its three (the wait), one NEXT DOOR, a
 *            FISH LAB fry (body and fins stretched); every item 0.4.4 sold: the castle in three stages and LOCKED, the coral
 *            and the seahorse SHELVED, the OCTOPUS named, the FESTIVE TREE; the critters named, two backgrounds, SELECTIVE
 *            BREEDING with a pair set, a day lived
 *   jelly    a crew board: the fish tank on the glass (plant and cluster shelved, volcano and tree locked, the castle at
 *            its starter, 14 visitors collected: a page and the book), a SUNSET jelly tank, a PIRANHA tank and a MINNOWS
 *            tank on the shelf
 *   jellyon  the same board with the jelly tank on the glass
 * For every board, on every world:
 *   A  the keeper's read is 0.4.4's, tank by tank: the shelf (ids, types, themes, places, names), the wallet, unlocks,
 *      shelved and locked pieces, the background, the five critter names (the octopus's too), the breeding pair, THE FISH
 *      LAB, the castle's stage, the octopus's growth and finds, every fish (name, IDs, parents, look, stage, next door,
 *      meals, badges, its paragon part, its three, a declined three and their wait, its body and fin values, a lab fish,
 *      trust, FROM, its story's age), the collection (pieces' spots: the rectangle only - another world lays a
 *      rectangle's save out in proportion, as every older fixture)
 *   B  the rectangle only: each tank's save as this build writes it is as long as 0.4.4's (2320 B: SAVE_MAIN_END) and
 *      the same byte for byte but for the build's release stamp (1664), the signature mixed from it (owed_check, 2176)
 *      and the SWAP IN's fresh carry marker (shelf_mark[2], 1968)
 *   (no C: 0.4.5 adds no field to the tank's save - save_t and SAVE_MAIN_END are 0.4.4's - so there is nothing new to
 *   start empty; B's same length says so. 0.4.5's new keeping is the board's NVS on real flash only - the update hint
 *   (wifi/hint) and the network's year (netyr) - which the sim's board does not keep.)
 * Not covered: two linked boards (the link's live state is never saved; a fish next door is, and is checked), a sand
 * dollar gift in flight, the board's NVS on real flash. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stddef.h>
#define UP_SAVE_044 2320                              /* 0.4.4's save: SAVE_MAIN_END (the festive tree's pad, 2315..2319) */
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
static int fails;
#define UF(...) do { printf("FAIL: upgrade-044: "); printf(__VA_ARGS__); printf("\n"); fails++; } while (0)

static void boot(void) {                              /* main.c's order, as selftest_move.c */
    render_give_modal_close(); render_reset_close(); render_tap_press_end();
    if (setup_active()) setup_cancel(&T);
    progression_debug_bowl_type(-1);
    shelf_boot(clock_port_now_unix());
    tank_init(&T, 5 + 7919u * shelf_now()->id);     /* (a tank's seed its own: the writer read each tank on the same one) */
    memset(&G, 0, sizeof G); G.persist = true; gift_attach(&T, &G);
    progression_set_jelly(shelf_now()->type == SHELF_TYPE_JELLY);
    progression_boot(&T);
    progression_swap_carry(&T);
    notice_sync(&T);
}
static bool swap_to(int i) {
    static uint16_t thumb[200 * 200]; int w, h; render_shelf_thumb_size(&w, &h);
    for (int k = 0; k < w * h; k++) thumb[k] = (uint16_t)(k * 7);
    if (!progression_save(&T)) return false;
    progression_carry_t c; progression_carry_take(&T, &c);
    if (!shelf_swap(i, thumb, w, h, &c, sizeof c, clock_port_now_unix())) return false;
    boot();
    return true;
}
#include "upgrade044_dump.inc"

#if !defined(TANK_ROUND) && !defined(TANK_WATCH) && !defined(TANK_SQUARE) && !defined(TANK_P4)   /* (the big screens: a world of their own, their save laid out past 2560 behind its fish tail) */
#define UP_RECT 1                                     /* the fixtures' own world */
#else
#define UP_RECT 0
#endif

/* A: two reads, line by line; a fish's trust and its story's age may move by what a boot lives (a few seconds) */
static bool num_after(const char *line, const char *key, double *v) {
    const char *p = strstr(line, key); if (!p) return false; *v = atof(p + strlen(key)); return true;
}
static void cut_at(char *s, const char *key) { char *p = strstr(s, key); if (p) *p = 0; }
static void compare_reads(const char *board, const char *want, const char *got) {
    FILE *a = fopen(want, "r"), *b = fopen(got, "r");
    if (!a || !b) { UF("%s: no %s", board, a ? got : want); if (a) fclose(a); if (b) fclose(b); return; }
    char la[1024], lb[1024]; int n = 0;
    if (!fgets(la, sizeof la, a) || !fgets(lb, sizeof lb, b)) la[0] = 0;   /* (each read's "now" line) */
    for (;;) {
        char *ra = fgets(la, sizeof la, a), *rb = fgets(lb, sizeof lb, b); n++;
        if (!ra && !rb) break;
        if (!ra || !rb) { UF("%s: line %d: %s", board, n, ra ? "missing on 0.4.5" : "more on 0.4.5 than 0.4.4 read"); break; }
        if (!UP_RECT && !strncmp(la, "pieces ", 7) && !strncmp(lb, "pieces ", 7)) continue;
        double ta, tb, aa, ab;
        bool fish = !strncmp(la, "fish ", 5) && num_after(la, " trust ", &ta) && num_after(lb, " trust ", &tb)
                    && num_after(la, " lived ", &aa) && num_after(lb, " lived ", &ab);
        if (fish) {
            if (fabs(ta - tb) > 0.05) UF("%s: line %d: trust %.3f, 0.4.4 read %.3f", board, n, tb, ta);
            if (fabs(aa - ab) > 300) UF("%s: line %d: its age %.0f s, 0.4.4 read %.0f s", board, n, ab, aa);
            cut_at(la, " trust "); cut_at(lb, " trust ");
        }
        if (strcmp(la, lb)) { la[strcspn(la, "\n")] = 0; lb[strcspn(lb, "\n")] = 0; UF("%s: line %d:\n   0.4.4: %s\n   0.4.5: %s", board, n, la, lb); }
    }
    fclose(a); fclose(b);
}

#if UP_RECT
/* B: the save's stamps that are the clock's (a boot here is later than the writer's) and the build's own */
static bool stamp_byte(size_t off) {
    if (off >= 1664 && off < 1668) return true;       /* saved_release: PT_RELEASE_NUM of the build that wrote it */
    if (off >= 1968 && off < 1972) return true;       /* shelf_mark[SHELF_MARK_CARRY]: a fresh marker at every SWAP IN's carry */
    if (off >= 2176 && off < 2180) return true;       /* owed_check: owed_sig, the head's release and clock mixed (OWED CARDS) */
    return false;
}
static long file_read(const char *p, uint8_t *buf, size_t max) {
    FILE *f = fopen(p, "rb"); if (!f) return -1; long n = (long)fread(buf, 1, max, f); fclose(f); return n;
}
static void compare_saves(const char *board, const char *dir, uint32_t id) {
    static uint8_t a[8192], b[8192]; char pa[900], pb[900];
    snprintf(pa, sizeof pa, "%s/sav-%u.bin", dir, id); snprintf(pb, sizeof pb, "%s/got-%u.bin", dir, id);
    long na = file_read(pa, a, sizeof a), nb = file_read(pb, b, sizeof b);
    if (na != UP_SAVE_044) { UF("%s: tank %u: 0.4.4's save is %ld B (want %d)", board, id, na, UP_SAVE_044); return; }
    if (nb != na) { UF("%s: tank %u: 0.4.5 saved %ld B, 0.4.4 %ld B (0.4.5 adds no save field)", board, id, nb, na); if (nb < na) return; }
    int shown = 0, diff = 0;
    for (size_t k = 0; k < (size_t)na; k++) if (a[k] != b[k] && !stamp_byte(k)) {
        diff++; if (shown++ < 8) printf("   %s tank %u: byte %zu was %02x now %02x\n", board, id, k, a[k], b[k]);
    }
    if (diff) UF("%s: tank %u: %d of 0.4.4's %ld bytes changed", board, id, diff, na);
}
#endif

int selftest_upgrade044(void) {
    static const char *const BOARDS[] = { "plain", "full", "jelly", "jellyon" };
    const char *src = "testdata/upgrade-044"; FILE *t = fopen("testdata/upgrade-044/full/want.txt", "r");
    if (!t) src = "sim/testdata/upgrade-044", t = fopen("sim/testdata/upgrade-044/full/want.txt", "r");
    if (!t) { printf("FAIL: upgrade-044: no testdata/upgrade-044 (run from sim/ or the repo root)\n"); return 1; }
    fclose(t);
    int64_t shifted = 0;
    sim_clock_freeze(1);                              /* (one second, as the writer read each board: a second ticking between a tank's
                                                         shelving and its SWAP IN is lived, and moves its clock and its fish) */
    for (size_t bi = 0; bi < sizeof BOARDS / sizeof BOARDS[0]; bi++) {
        const char *board = BOARDS[bi];
        char dir[600], p[900], cmd[2400];
        snprintf(dir, sizeof dir, "%s-upgrade044-%s-%dx%d", sim_shelf_dir(), board, TANK_W, TANK_H);
        snprintf(cmd, sizeof cmd, "rm -rf '%s' && cp -R '%s/%s' '%s' && gunzip -f '%s/storage.bin.gz'", dir, src, board, dir, dir);
        if (system(cmd) != 0) { UF("%s: the fixture's copy", board); continue; }
        snprintf(p, sizeof p, "%s/tank.sav", dir); setenv("POCKET_TANK_SAVE", p, 1);
        if (getenv("PT_UPG044_CONTROL") && !strcmp(board, "full")) {   /* THE CONTROL (make check: it must FAIL): one byte of the
                                                         copy's save flipped - otto's first letter (save_t.names, 1308) - A and B must see it */
            FILE *c = fopen(p, "r+b"); int ch = -1;
            if (c && fseek(c, 1308, SEEK_SET) == 0 && (ch = fgetc(c)) != EOF && fseek(c, 1308, SEEK_SET) == 0) fputc(ch ^ 0x01, c);
            if (c) fclose(c);
            printf("upgrade-044: THE CONTROL: full's tank.sav byte 1308 %02x -> %02x\n", ch & 0xff, (ch ^ 0x01) & 0xff);
        }
        snprintf(p, sizeof p, "%s/storage.bin", dir); setenv("POCKET_TANK_STORAGE", p, 1);
        snprintf(p, sizeof p, "%s/frame", dir); setenv("POCKET_TANK_FRAME", p, 1);
        snprintf(p, sizeof p, "%s/wifi.txt", dir); setenv("POCKET_TANK_WIFI", p, 1);
        snprintf(p, sizeof p, "%s/code.txt", dir); setenv("POCKET_TANK_BOARD_CODE_FILE", p, 1);
        unsetenv("POCKET_TANK_BOARD_CODE"); setenv("POCKET_TANK_CREW", "1", 1);
        /* the clock where 0.4.4 left the board: no tank lives the days since the fixture was made */
        long long then = 0; snprintf(p, sizeof p, "%s/want.txt", dir);
        FILE *w = fopen(p, "r"); if (!w || fscanf(w, "now %lld", &then) != 1) { UF("%s: no now in want.txt", board); if (w) fclose(w); continue; }
        fclose(w);
        int64_t d = (int64_t)then - clock_port_now_unix(); sim_clock_shift(d); shifted += d;
        boot();
        const uint32_t glass = shelf_now()->id;
        snprintf(p, sizeof p, "%s/got.txt", dir);
        FILE *o = fopen(p, "w"); if (!o) { UF("%s: no %s", board, p); continue; }
        fprintf(o, "now %lld\n", then);
        uint32_t ids[17]; int n = 0; ids[n++] = glass;
        for (int i = 0; i < shelf_count() && n < 17; i++) ids[n++] = shelf_get(i)->id;
        up_board_as(o, dir, swap_to, "got");
        fclose(o);
        char want[900]; snprintf(want, sizeof want, "%s/want.txt", dir);
        compare_reads(board, want, p);
#if UP_RECT
        for (int k = 0; k < n; k++) compare_saves(board, dir, ids[k]);
#endif
        if (!strcmp(board, "jelly") || !strcmp(board, "jellyon")) {   /* the jelly tank: its theme and its 0.4.4 name kept */
            int jt = -1; for (int i = 0; i < shelf_count(); i++) if (shelf_get(i)->type == SHELF_TYPE_JELLY) jt = i;
            const shelf_tank_t *j = jt >= 0 ? shelf_get(jt) : shelf_now()->type == SHELF_TYPE_JELLY ? shelf_now() : NULL;
            if (!j || j->variant != 1 || strcmp(j->name, "JELLIES")) UF("%s: the jelly tank %s", board, j ? j->name : "is gone");
        }
        printf("upgrade-044: %s: %d tank%s read as 0.4.4 read %s\n", board, n, n == 1 ? "" : "s", n == 1 ? "it" : "them");
    }
    sim_clock_shift(-shifted); sim_clock_freeze(0);
    if (fails) { printf("selftest-upgrade-044: %d FAILED\n", fails); return 1; }
    printf("selftest-upgrade-044 ok (%s: %s)\n", UP_RECT ? "the fixtures' world" : "another world", UP_RECT ? "reads, saves byte for byte" : "reads");
    return 0;
}
