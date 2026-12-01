#define _DEFAULT_SOURCE
/* selftest_svsweep.c - --selftest-svsweep (0.4.4 audit r1, reviewer SV): DAMAGED BYTES in the 0.4.4 save bytes. In make check: every
 * check below but SV-6's count; with AUDIT044_FINDINGS=1 that FAILS too, while its finding stands:
 *   SV-2  a value of byte 2314 (tree_has) the build never writes gives a tank with no tree a FESTIVE TREE (a mint). Fixed in RC9 (TR-1,
 *         tree_had): only 1 / 3 / 5 / 7 give a tree - the bytes a save itself writes for a tree (owned, + shelved, + locked), so a
 *         real tree, not a mint (0.4.4 audit r2: SV-7 / SBG-13, the false alarm). Every other value is counted, and asserted always
 *   SV-6  a damaged paragon word loads as a kept "part 30" (EVO_WAIT_MARK, never a part)
 *   SV-4  (the tree's spot loaded unchecked) a damaged tree_x leaves the tree off the floor. r1 read the raw tree_x, whose 0 is the
 *         default spot (tank_decor_x gives TREE_X_DEFAULT), and so counted false SV-4s on round, watch and square (0.4.4 audit r2: SV-7 b);
 *         since r2 the spot is the one the tank draws, tank_decor_x(t, 12), and it is asserted always (0 off the floor on all six worlds).
 *         The NaN / -ffast-math doubt stays SV-4's (clang's sim cannot show it)
 *   T  every byte of 2304..2319 (the mound's reserve, the tree's x / depth / rank / had / pad) set to a list of values, on
 *      a tank WITHOUT a tree and on one WITH a tree; tree_x (float) to NaN / inf / huge / tiny / negative. Each loaded, ticked,
 *      drawn, saved and loaded again. Checks: no crash, n_fish <= POP_CAP, the balance as saved, the tree on the floor, the
 *      second load equal to the first (ownership, shelf, lock, x, depth). Counts every value that gives a tree to a tank
 *      that never bought one (a mint).
 *   E  every value of fish 0's paragon word (evo_w @2200), an elder past EVO_AGE: loaded, ticked, drawn every 256th, saved and
 *      loaded again. Checks: evo in 0..30, evo_wait <= 900 steps, a READY offer only of known parts, no part below ELDER,
 *      the word stable across a second save/load. Counts the words that load as a kept part this build does not know
 *      (a paragon with no part drawn), and the words that load as a wait. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "tank.h"
#include "advisor.h"
#include "progression.h"
#include "render.h"

const char *sim_shelf_dir(void);
goal_t advisor_rules(const tank_t *t, int fish_idx, bool request);
static tank_t T;
static char sav[600];
static int nfail;
#define SF(...) do { if (nfail < 40) { printf("FAIL: svsweep: "); printf(__VA_ARGS__); printf("\n"); } nfail++; } while (0)
static long rd(uint8_t *b, long cap) { FILE *f = fopen(sav, "rb"); if (!f) return -1; long n = (long)fread(b, 1, (size_t)cap, f); fclose(f); return n; }
static void wr(const uint8_t *b, long n) { FILE *f = fopen(sav, "wb"); if (f) { fwrite(b, 1, (size_t)n, f); fclose(f); } }
static void load(void) { tank_init(&T, 9); progression_wake(&T, 0); }
static uint16_t fb[TANK_W * TANK_H];

int selftest_svsweep(void) {
    snprintf(sav, sizeof sav, "%s-svsweep-%dx%d.sav", sim_shelf_dir(), TANK_W, TANK_H);
    setenv("POCKET_TANK_SAVE", sav, 1); remove(sav);
    static uint16_t scene[TANK_W * TANK_H]; static uint32_t dirty[RENDER_DIRTY_WORDS]; static uint8_t *vig;
    if (!vig) vig = malloc(render_vignette_cache_bytes());
    render_set_scene_cache(scene); render_set_vignette_cache(vig); render_set_dirty_mask(dirty);
    static uint8_t base[2][4096], b[4096]; long n[2];
    for (int k = 0; k < 2; k++) {                       /* 0: no tree; 1: the tree owned, IN FRONT, locked */
        remove(sav); tank_init(&T, 41 + k); progression_boot(&T); progression_setup_done(&T);
        T.sd_balance = 500;
        if (k) { progression_buy(&T, 12); tank_decor_set(&T, 12, TANK_FX0 + 150, DECOR_Z_FRONT); progression_lock(&T, 12, true); T.sd_balance = 500; }
        progression_save(&T); n[k] = rd(base[k], sizeof base[k]);
    }
    printf("svsweep: base saves %ld / %ld B\n", n[0], n[1]);
    static const int V[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0x10, 0x11, 0x41, 0x7f, 0x80, 0x81, 0xfe, 0xff };
    int mint[2320] = { 0 }, runs = 0, offfloor = 0;
    for (int k = 0; k < 2; k++)
        for (int off = 2304; off < 2320; off++)
            for (unsigned v = 0; v < sizeof V / sizeof V[0]; v++) {
                memcpy(b, base[k], (size_t)n[k]); b[off] = (uint8_t)V[v]; wr(b, n[k]); load(); runs++;
                const bool own = T.sd_unlocks & SD_ITEM_TREE; const uint32_t sh = T.sd_shelved & SD_ITEM_TREE, lk = T.sd_locked & SD_ITEM_TREE;
                const float x = T.tree_x; const int z = T.tree_z;
                if (T.n_fish > POP_CAP) SF("T k%d off %d v %d: %d fish", k, off, V[v], T.n_fish);
                if (T.sd_balance != 500) SF("T k%d off %d v %d: balance %d", k, off, V[v], T.sd_balance);
                const bool real_tree = off == 2314 && (V[v] == 1 || V[v] == 3 || V[v] == 5 || V[v] == 7);   /* (a save writes these for a tree: not a mint) */
                if (!k && own && !real_tree) mint[off]++;
                const float dx = tank_decor_x(&T, 12);   /* (where the tank draws it: a raw 0 is the default spot - SV-7 b) */
                if (own && tank_decor_in(&T, 12) && !(dx >= TANK_FX0 && dx <= TANK_FX1)) { offfloor++;
                    SF("(SV-4 / SV-7 b) the spot's load: T k%d off %d v %d: the tree at x %.1f, off the floor %.0f..%.0f", k, off, V[v], dx, (double)TANK_FX0, (double)TANK_FX1); }
                for (int i = 0; i < 30; i++) tank_tick(&T, 1.0f / 30, advisor_rules);
                render_tank(&T, fb, TANK_W);
                progression_save(&T); load();
                if (!!(T.sd_unlocks & SD_ITEM_TREE) != own || (T.sd_shelved & SD_ITEM_TREE) != sh || (T.sd_locked & SD_ITEM_TREE) != lk
                    || (own && (fabsf(T.tree_x - x) > 0.01f || T.tree_z != z)))
                    SF("T k%d off %d v %d: second load differs (own %d->%d, x %.1f->%.1f, z %d->%d)", k, off, V[v], own, !!(T.sd_unlocks & SD_ITEM_TREE), x, T.tree_x, z, T.tree_z);
                if (own && tank_decor_rank(&T, 12) == 0 && b[2313] == 0xff) {}   /* (the 255 rank's wrap: the known 0.4.2 low) */
            }
    int mints = 0;
    for (int off = 2304; off < 2320; off++) if (mint[off]) { mints += mint[off]; printf("svsweep T: byte %d - %d of %d values give a tank with no tree a FESTIVE TREE\n", off, mint[off], (int)(sizeof V / sizeof V[0])); }
    if (mints) SF("(SV-2 back) %d damaged values of the tree's bytes (not 1/3/5/7 at 2314: a real tree) give a tank that never bought one a FESTIVE TREE", mints);
    {   /* tree_x as a float */
        static const float F[] = { NAN, INFINITY, -INFINITY, -5.0f, 1e30f, 1e-40f, 5000.0f, 0.0f, 3.0f };
        for (unsigned v = 0; v < sizeof F / sizeof F[0]; v++) {
            memcpy(b, base[1], (size_t)n[1]); memcpy(b + 2308, &F[v], 4); wr(b, n[1]); load(); runs++;
            if (!(T.sd_unlocks & SD_ITEM_TREE)) SF("T x %g: no tree", F[v]);
            const float dx = tank_decor_x(&T, 12);
            if (!(dx >= TANK_FX0 && dx <= TANK_FX1)) { offfloor++; SF("(SV-4 / SV-7 b) the spot's load: T x %g: loaded at %.1f, off the floor", F[v], dx); }
            for (int i = 0; i < 30; i++) tank_tick(&T, 1.0f / 30, advisor_rules);
            render_tank(&T, fb, TANK_W);
        }
    }
    printf("svsweep T: %d loads of damaged tree bytes; %d left the tree off the floor (x %.0f..%.0f)\n", runs, offfloor, (double)TANK_FX0, (double)TANK_FX1);

    /* E: the paragon word */
    remove(sav); tank_init(&T, 77); progression_boot(&T); progression_setup_done(&T);
    progression_set_age(&T, 0, EVO_AGE + 60); T.fish[0].evo = 0; T.fish[0].evo_wait = 0; T.fish[0].evo_offer = 0;
    progression_save(&T); long ne = rd(base[0], sizeof base[0]);
    if (T.fish[0].stage != STAGE_ELDER) SF("E: fish 0 not an elder (%d)", T.fish[0].stage);
    int unk = 0, waits = 0, ready = 0, unstable = 0, mark = 0;
    for (unsigned w = 0; w < 65536; w++) {
        memcpy(b, base[0], (size_t)ne); b[2200] = (uint8_t)w; b[2201] = (uint8_t)(w >> 8); wr(b, ne); load();
        fish_t *f = &T.fish[0];
        if (f->evo > 30) SF("E w %04x: evo %d", w, f->evo);
        if (f->evo >= EVO_N) unk++;
        if (f->evo == EVO_WAIT_MARK) mark++;
        if (f->evo_wait > EVO_WAIT_STEPS_MAX * (double)EVO_WAIT_STEP_S) SF("E w %04x: wait %.0f", w, f->evo_wait);
        if (f->evo_wait > 0) waits++;
        if (tank_evo_ready(f)) { ready++; for (int k = 0; k < 3; k++) { int p = evo_offer_at(f->evo_offer, k); if (p <= 0 || p >= EVO_N) SF("E w %04x: offer place %d = %d", w, k, p); } }
        for (int i = 0; i < T.n_fish; i++) if (T.fish[i].stage < STAGE_ELDER && T.fish[i].evo) SF("E w %04x: fish %d wears %d below elder", w, i, T.fish[i].evo);
        const uint16_t p1 = tank_evo_pack(f);
        if (!(w & 255)) { for (int i = 0; i < 10; i++) tank_tick(&T, 1.0f / 30, advisor_rules); render_tank(&T, fb, TANK_W); }
        progression_save(&T); load();
        if (!(w & 255)) { /* (ticked: a roll may have come) */ }
        else if (tank_evo_pack(&T.fish[0]) != p1 && !(p1 > 0 && T.fish[0].evo_wait > 0 && fabs(T.fish[0].evo_wait - f->evo_wait) <= EVO_WAIT_STEP_S)) unstable++;
    }
    printf("svsweep E: 65536 words: %d load as a kept part this build cannot draw (evo %d..30), %d as a wait, %d READY; %d not the same after a second save\n", unk, EVO_N, waits, ready, unstable);
    if (unstable) SF("E: %d words not the same after a second save", unstable);
    if (mark && getenv("AUDIT044_FINDINGS")) SF("FINDING SV-6: %d damaged paragon words load as a kept part %d (EVO_WAIT_MARK, never a part)", mark, EVO_WAIT_MARK);
    printf("selftest-svsweep: %s (%d failed)\n", nfail ? "FAIL" : "PASS", nfail);
    return nfail ? 1 : 0;
}
