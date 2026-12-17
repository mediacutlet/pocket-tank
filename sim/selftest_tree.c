#define _DEFAULT_SOURCE
/* selftest_tree.c - --selftest-tree (0.4.4, docs/festive-tree.md): THE FESTIVE TREE bought, placed, shelved, locked, sold,
 * saved, and its lights. Every frame is rendered as the boards render it (the scene cache, the vignette cache, the dirty mask).
 *   A  THE SHOP: offered while SD_TREE_IN_SHOP; SD_PRICE_TREE from the wallet, refused short of it and once owned; it arrives at
 *      its default spot BEHIND, on top of its depth; its row is in the decorations area
 *   B  THE SHELF, THE LOCK, THE SALE: shelved it is not in the water (nothing of it drawn), put back where it was; LOCKED a held
 *      finger passes it by; sold (from the shelf) for SD_SELL_PCT of its price, every bit of it gone, its spot the default again
 *   C  THE SAVE: 2320 bytes; the octopus's reserved mound 2304..2307 zero; tree_x 2308, depth + 1 2312, rank 2313, what is had 2314
 *      (owned 1, shelved 2, locked 4); back after a load as it was; after a ROLLBACK (bit 23 masked off sd_unlocks, sd_shelved and
 *      sd_locked by an older build) still owned, shelved and locked; a 0.4.3 save (2304 bytes) loads with no tree and saves back
 *      2320 with 2304..2319 zero. PT_TREE_SAVE_FIXTURE=<path> writes the golden save (sim/testdata/saves)
 *   D  THE TWINKLE, pinned: by day each frame redraws 720 px (the six lights and the star), with the light off 1292 (and their
 *      glow on the boughs); a light's brightness from its dimmest to its brightest changes by more than a third (a brightness
 *      change: it reads without the hue), on its own every one of the six cells of its ball the same shape (21 cells, 84 px);
 *      over 12 s each light swells and dims, and they are out of step (their brightest moments apart)
 *   E  EVERY LIGHT (0.4.4, THE NIGHT LIGHTS): the tree alone, both (each its own light on its own sand; the per-frame cost pinned: the
 *      tree's 1292 px, a touch per mover), close together never blown out, the pumpkin shelved, none by day
 *   F  EVERY REBAKE: after the light off and on, moves, a depth, shelving, a sale, a buy and the castle, the frame is the one a scene
 *      baked from nothing gives
 *   J  THE NIGHT LIGHTS AFTER A BOOT SHOW: a start at night on HIGH, MEDIUM and LOW, the show, and the sand beside the pumpkin and the tree keeps
 *      their light in the scene (NL-1: the show's re-bake ran with every light off and the signature still lit)
 *   K  THE TOPPER A REGULAR SIGHT: the tree at its default spot in grown grass, hours of the tank's time: 20..45% of the seahorse's
 *      holds on the star (SH-1: a blade always outscored a post - none in ~4,100), the blades still most
 *   G  THE GRASS LOOP's lights: at LOW and MEDIUM the loop's fronds beside the tree take its light with a pumpkin lit too
 *   H  THE TOPPER: one seahorse post round the base of the star (not with the tree shelved), its card THE TREE, never painted over by
 *      the lights at either depth, day or night (a control: the lights drawn again after it must show)
 *   I  THE GLOW RINGS SWELL SMOOTHLY ON EVERY BACKGROUND (the light off, both depths): a 0.02 step of every light moves no pixel more
 *      than 2 steps a channel (Lagoon's boughs over the red light's green wrapped px565_mix's unsigned difference: a random top byte)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "tank.h"
#include "advisor.h"
#include "progression.h"
#include "render.h"
#include "backgrounds.h"
#include "boot_show.h"

const char *sim_shelf_dir(void);
goal_t advisor_rules(const tank_t *t, int fish_idx, bool request);
static tank_t T;
static uint16_t fa[TANK_W * TANK_H], fb2[TANK_W * TANK_H];
static int nfail;
#ifdef TANK_P4
#define TR_SAVE_B 3336                     /* a big screen's save: the fish tail at 2560 (progression.c) */
#else
#define TR_SAVE_B 2320
#endif
#define TRF(...) do { printf("FAIL: tree: "); printf(__VA_ARGS__); printf("\n"); nfail++; } while (0)
enum { I_PUMPKIN = 8, I_TREE = 12 };
static char sav[600];
static long file_bytes(const char *path, uint8_t *out, long cap) {
    FILE *f = fopen(path, "rb"); if (!f) return -1;
    long n = (long)fread(out, 1, (size_t)cap, f); fclose(f); return n;
}
static void file_put(const char *path, const uint8_t *b, long n) { FILE *f = fopen(path, "wb"); if (f) { fwrite(b, 1, (size_t)n, f); fclose(f); } }
static void fresh2(uint32_t seed, bool cut) {
    remove(sav); tank_init(&T, seed); progression_boot(&T); progression_setup_done(&T);
    for (int i = 0; i < MAX_FOOD; i++) T.food[i].alive = false;
    memset(T.algae, 0, sizeof T.algae);
    if (cut) for (int b = 0; b < tank_veg_beds(&T); b++) tank_veg_set(&T, b, 0.02f);   /* the grass cut down: nothing over the tree */
}
static void fresh(uint32_t seed) { fresh2(seed, true); }
static void frame(uint16_t *fb, bool night) {
    for (int i = 0; i < T.n_fish; i++) { T.fish[i].x = TANK_FX0 + 30 + 40 * i; T.fish[i].y = 60; }   /* (the fish kept up and away: the pictures are of the tree) */
    T.night = night; T.light_override = true; T.light_on = !night; render_tank(&T, fb, TANK_W);
}
static long sand_lum(int sy, int x0) {   /* the scene's sand brightness over 7 px from x0 - 3 (x100 / 7) */
    const uint16_t *sc = render_scene_buf(NULL); long a = 0;
    if (!sc) return -1;
    for (int dx = -3; dx <= 3; dx++) { const uint16_t v = FB_SWAP16(sc[sy * TANK_W + x0 + dx]); a += ((v >> 11) << 3) * 30 + (((v >> 5) & 63) << 2) * 59 + ((v & 31) << 3) * 11; }
    return a / 700;
}
const char *render_shop_shelf_line(const tank_t *t, int item, char *out, size_t n);   /* (render.c, PT_SIM_SWITCHES) */
static void own_pumpkin(void) { T.sd_unlocks |= SD_ITEM_PUMPKIN; tank_pumpkin_place(&T); tank_decor_raise(&T, I_PUMPKIN); }   /* (out of season: as an owner from October has it) */
static int lum(uint16_t q) { q = FB_SWAP16(q); return ((q >> 11) << 3) * 30 + (((q >> 5) & 63) << 2) * 59 + ((q & 31) << 3) * 11; }   /* x100 */
static void *tr_alloc64(size_t n) { void *p = NULL; return posix_memalign(&p, 64, n) ? NULL : p; }
static void put_u32(uint8_t *b, int off, uint32_t v) { memcpy(b + off, &v, 4); }
static uint32_t get_u32(const uint8_t *b, int off) { uint32_t v; memcpy(&v, b + off, 4); return v; }
/* a light's ball centre in the frame: its cell's centre (render.c tr_light_cx / _cy), the sprite 72 x 90 standing on its depth's line */
static void light_px(int b, int *x, int *y) {
    static const float AX = 18.0f, TX[6] = { 0.5f, -5.8f, 6.0f, -10.0f, 0.2f, 9.8f }, TY[6] = { 30.4f, 22.8f, 22.4f, 14.6f, 13.0f, 14.8f };   /* (render.c TR_LIGHTS) */
    const int cx = (int)tank_decor_x(&T, I_TREE), fy = DECOR_FY(tank_decor_z(&T, I_TREE));
    const int i = (int)floorf(AX + TX[b]), j = 44 - (int)floorf(TY[b]);
    *x = cx - 36 + i * 2 + 1; *y = fy - 90 + j * 2 + 1;
}

/* H's measure: the seahorse's pixels (with the tree on the shelf, the frame with it against the frame without - so a pixel the lights
   cover whole still counts as its), how many lie on a cell the lights redraw, and how many of those show the light's own value with the
   seahorse there (painted over), every light at its dimmest and at its brightest */
static void topper_px(bool night, int *foot_, int *lit_, int *bad_) {
    T.clock = 2.0;                                                              /* (no glint: it shows ~0.4 s in every 6.3) */
    const float sx = T.sh_x;
    static uint16_t h0[TANK_W * TANK_H], h1[TANK_W * TANK_H], n0[TANK_W * TANK_H], n1[TANK_W * TANK_H], fa_[TANK_W * TANK_H], fb_[TANK_W * TANK_H];
    render_debug_tree_level(0.0f); frame(h0, night); frame(h0, night);
    render_debug_tree_level(1.0f); frame(h1, night);
    T.sh_x = -1;                                                                /* (the seahorse away: the frames without it) */
    render_debug_tree_level(0.0f); frame(n0, night); frame(n0, night);
    render_debug_tree_level(1.0f); frame(n1, night);
    render_debug_tree_level(-1);
    progression_shelve(&T, I_TREE);                                             /* its footprint: no tree under it */
    frame(fb_, night); frame(fb_, night); T.sh_x = sx; frame(fa_, night); frame(fa_, night);
    progression_unshelve(&T, I_TREE); T.sh_x = sx;
    int foot = 0, lit = 0, bad = 0;
    for (int i = 0; i < TANK_W * TANK_H; i++) {
        if (fa_[i] == fb_[i]) continue;                                         /* (not the seahorse's) */
        foot++;
        if (n0[i] == n1[i]) continue;
        lit++;                                                                  /* on a cell the lights redraw */
        if (h0[i] == n0[i] || h1[i] == n1[i]) bad++;                            /* the light's own value where the seahorse is: painted over (its body
                                                                                   is drawn a touch see-through, so a ball under it tints it by a step -
                                                                                   that is the seahorse over the light, not under) */
    }
    *foot_ = foot; *lit_ = lit; *bad_ = bad;
}

int selftest_tree(void) {
    snprintf(sav, sizeof sav, "%s-tree-%dx%d.sav", sim_shelf_dir(), TANK_W, TANK_H);
    setenv("POCKET_TANK_SAVE", sav, 1); remove(sav);
    static uint16_t scene[TANK_W * TANK_H]; static uint32_t dirty[RENDER_DIRTY_WORDS]; static uint8_t *vig;   /* THE BOARD'S CACHES */
    if (!vig) vig = malloc(render_vignette_cache_bytes());
    render_set_scene_cache(scene); render_set_vignette_cache(vig); render_set_dirty_mask(dirty);
    static uint8_t b0[4096], b1[4096];

    {   /* A: THE SHOP */
        fresh(41);
        if (SD_TREE_IN_SHOP != 1 || !progression_tree_offered(&T)) TRF("A: not offered (SD_TREE_IN_SHOP %d)", SD_TREE_IN_SHOP);
        if (SD_ITEMS[I_TREE].bit != SD_ITEM_TREE || SD_ITEM_TREE != (1u << 23) || SD_ITEMS[I_TREE].price != SD_PRICE_TREE || SD_PRICE_TREE != 75) TRF("A: row 12 is not the tree at 75 (bit %08x price %d)", (unsigned)SD_ITEMS[I_TREE].bit, SD_ITEMS[I_TREE].price);
        T.sd_balance = SD_PRICE_TREE - 1;
        if (progression_buy(&T, I_TREE) || (T.sd_unlocks & SD_ITEM_TREE)) TRF("A: bought %d short", SD_PRICE_TREE - 1);
        T.sd_balance = 500; progression_buy(&T, 2); progression_buy(&T, 3);   /* (two pieces before it) */
        const int bal = T.sd_balance;
        if (!progression_buy(&T, I_TREE) || T.sd_balance != bal - SD_PRICE_TREE) TRF("A: the buy (balance %d, want %d)", T.sd_balance, bal - SD_PRICE_TREE);
        if (progression_buy(&T, I_TREE) || T.sd_balance != bal - SD_PRICE_TREE) TRF("A: bought twice");
        if (!tank_decor_in(&T, I_TREE) || tank_decor_z(&T, I_TREE) != DECOR_Z_BACK || fabsf(tank_decor_x(&T, I_TREE) - TREE_X_DEFAULT) > 0.01f) TRF("A: not at its default spot BEHIND (%.0f, depth %d)", tank_decor_x(&T, I_TREE), tank_decor_z(&T, I_TREE));
        int items[DECOR_SLOTS], n = tank_decor_order(&T, items), at = -1;
        for (int i = 0; i < n; i++) if (items[i] == I_TREE) at = i;
        if (tank_decor_neighbor(&T, I_TREE, +1) >= 0) TRF("A: not on top of its depth (at %d of %d)", at, n);
        int area, page, row;
        render_shop_leave();
        if (!render_shop_find(&T, I_TREE, &area, &page, &row) || area != 0) TRF("A: no row in the decorations area");
        frame(fa, false);
        int px = 0; for (int y = 0; y < TANK_H; y++) for (int x = 0; x < TANK_W; x++) px += render_decor_covers(I_TREE, x, y);
        if (px < 2500) TRF("A: the tree is not drawn (%d px)", px);
        printf("tree A: offered, %d sand dollars, refused short and twice; at x %.0f BEHIND on top; row %d of page %d; %d px drawn\n", SD_PRICE_TREE, tank_decor_x(&T, I_TREE), row, page, px);
    }
    {   /* B: THE SHELF, THE LOCK, THE SALE */
        tank_decor_set(&T, I_TREE, TANK_FX0 + TANK_FW * 0.5f, DECOR_Z_FRONT);
        const float x0 = tank_decor_x(&T, I_TREE);
        const float hy = DECOR_FY(DECOR_Z_FRONT) - 40;
        if (tank_decor_hit(&T, x0, hy) != I_TREE) TRF("B: a held finger on it does not find it (%d)", tank_decor_hit(&T, x0, hy));
        if (!progression_lock(&T, I_TREE, true) || tank_decor_hit(&T, x0, hy) == I_TREE) TRF("B: LOCKED, a held finger still finds it");
        if (!progression_lock(&T, I_TREE, false) || tank_decor_hit(&T, x0, hy) != I_TREE) TRF("B: unlocked, a held finger does not find it");
        if (!progression_shelve(&T, I_TREE) || tank_decor_in(&T, I_TREE)) TRF("B: shelve");
        frame(fa, false);
        int px = 0; for (int y = 0; y < TANK_H; y++) for (int x = 0; x < TANK_W; x++) px += render_decor_covers(I_TREE, x, y);
        if (px) TRF("B: shelved, %d px of it drawn", px);
        if (tank_decor_hit(&T, x0, hy) == I_TREE) TRF("B: shelved, a held finger finds it");
        if (!progression_unshelve(&T, I_TREE) || !tank_decor_in(&T, I_TREE) || fabsf(tank_decor_x(&T, I_TREE) - x0) > 0.01f || tank_decor_z(&T, I_TREE) != DECOR_Z_FRONT) TRF("B: put back elsewhere (%.0f, depth %d)", tank_decor_x(&T, I_TREE), tank_decor_z(&T, I_TREE));
        progression_lock(&T, I_TREE, true); progression_shelve(&T, I_TREE);
        const int bal = T.sd_balance;
        if (!progression_sell(&T, I_TREE) || T.sd_balance != bal + SD_PRICE_TREE * SD_SELL_PCT / 100) TRF("B: sold from the shelf for %d (want %d)", T.sd_balance - bal, SD_PRICE_TREE * SD_SELL_PCT / 100);
        if ((T.sd_unlocks | T.sd_shelved | T.sd_locked) & SD_ITEM_TREE) TRF("B: sold, a bit of it is left (%08x %08x %08x)", (unsigned)T.sd_unlocks, (unsigned)T.sd_shelved, (unsigned)T.sd_locked);
        if (T.tree_x != 0 || T.tree_z != DECOR_Z_BACK || tank_decor_rank(&T, I_TREE) != 0) TRF("B: sold, its spot not the default");
        printf("tree B: LOCKED passed by, unlocked found; shelved nothing drawn, put back where it was; sold from the shelf for %d, nothing of it kept\n", SD_PRICE_TREE * SD_SELL_PCT / 100);
    }
    {   /* C: THE SAVE */
        fresh2(43, false); T.sd_balance = 500;                         /* (the grass as grown: the golden save is a tank's) */
        for (int i = T.n_fish; i < 4; i++) {                           /* (four fish, as a kept tank has: the save suite sells one) - each its own */
            tank_make_fish(&T, i, 2 + i, 0.21f + 0.17f * i, 0.73f - 0.13f * i, STAGE_ADULT);
            snprintf(T.fish[i].name, sizeof T.fish[i].name, "%s", i == 2 ? "sol" : "bolt");
        }
        T.n_fish = 4; tank_ensure_ids(&T);
        own_pumpkin(); progression_buy(&T, I_TREE);
        tank_decor_set(&T, I_TREE, TANK_FX0 + 200, DECOR_Z_FRONT); progression_lock(&T, I_TREE, true);
        const float want_x = tank_decor_x(&T, I_TREE); const int want_rank = tank_decor_rank(&T, I_TREE);
        progression_save(&T);
        long n = file_bytes(sav, b0, sizeof b0); float fx; memcpy(&fx, b0 + 2308, 4);
        if (n != TR_SAVE_B) TRF("C: the save is %ld B (want %d)", n, TR_SAVE_B);
        if (b0[2304] | b0[2305] | b0[2306] | b0[2307]) TRF("C: the octopus's reserved bytes 2304..2307 are not zero");
        if (fabsf(fx - want_x) > 0.01f || b0[2312] != DECOR_Z_FRONT + 1 || b0[2313] != want_rank || b0[2314] != 5 || (b0[2315] | b0[2316] | b0[2317] | b0[2318] | b0[2319]))
            TRF("C: its bytes: x %.1f (want %.1f), depth+1 %d, rank %d (want %d), had %d (want 5), pad not zero", fx, want_x, b0[2312], b0[2313], want_rank, b0[2314]);
        const char *fix = getenv("PT_TREE_SAVE_FIXTURE"); if (fix) { file_put(fix, b0, n); printf("tree C: the golden save written to %s (%ld B)\n", fix, n); }
        tank_init(&T, 9); progression_wake(&T, 0);
        if (!tank_decor_in(&T, I_TREE) || !tank_decor_locked(&T, I_TREE) || fabsf(tank_decor_x(&T, I_TREE) - want_x) > 0.01f || tank_decor_z(&T, I_TREE) != DECOR_Z_FRONT || tank_decor_rank(&T, I_TREE) != want_rank)
            TRF("C: loaded at %.0f depth %d rank %d, locked %d", tank_decor_x(&T, I_TREE), tank_decor_z(&T, I_TREE), tank_decor_rank(&T, I_TREE), tank_decor_locked(&T, I_TREE));
        progression_shelve(&T, I_TREE); progression_save(&T);
        n = file_bytes(sav, b0, sizeof b0);
        if (b0[2314] != 7) TRF("C: shelved and locked, it had %d (want 7)", b0[2314]);
        put_u32(b0, 1488, get_u32(b0, 1488) & ~(uint32_t)SD_ITEM_TREE); put_u32(b0, 1908, get_u32(b0, 1908) & ~(uint32_t)SD_ITEM_TREE);
        put_u32(b0, 1920, get_u32(b0, 1920) & ~(uint32_t)SD_ITEM_TREE); file_put(sav, b0, n);   /* a rollback's save */
        if (!(progression_blob_unlocks(b0, (size_t)n) & SD_ITEM_TREE))                     /* the shelf's sale of a whole tank reads what it owns from the blob (the review of tree-044) */
            TRF("C: a rollback's save read as a blob (a tank on the shelf, sold whole): no tree in its unlocks - left out of the refund and the pieces");
        tank_init(&T, 9); progression_wake(&T, 0);
        if (!(T.sd_unlocks & SD_ITEM_TREE) || !(T.sd_shelved & SD_ITEM_TREE) || !tank_decor_locked(&T, I_TREE) || fabsf(tank_decor_x(&T, I_TREE) - want_x) > 0.01f)
            TRF("C: after a rollback's save: owned %d shelved %d locked %d at %.0f", !!(T.sd_unlocks & SD_ITEM_TREE), !!(T.sd_shelved & SD_ITEM_TREE), tank_decor_locked(&T, I_TREE), tank_decor_x(&T, I_TREE));
        {   /* the owned byte EXACTLY (0.4.4 audit TR-1): a save writes TREE_OWNED with the shelf's and the lock's bits - 1, 3, 5 or 7 - and
               nothing else is a tree; any other byte (damage: the odd ones read as owned until the audit) gives no tree, as the octopus's
               byte must be exactly 1. Every value of byte 2314, through the load and the shelf's blob */
            int wrong = 0, first = -1;
            for (int v = 0; v < 256; v++) {
                b0[2314] = (uint8_t)v; file_put(sav, b0, n);
                const bool want = v == 1 || v == 3 || v == 5 || v == 7;
                tank_init(&T, 9); progression_wake(&T, 0);
                const bool got = (T.sd_unlocks & SD_ITEM_TREE) != 0, gotb = (progression_blob_unlocks(b0, (size_t)n) & SD_ITEM_TREE) != 0;
                if (got != want || gotb != want) { wrong++; if (first < 0) first = v; }
            }
            if (wrong) TRF("C: the owned byte: %d of 256 values read wrong (the first %d) - only 1, 3, 5 and 7 are a tree", wrong, first);
#ifndef TANK_P4
            {   /* ... and the golden save of 11-25 (byte 2314 = 5: owned and locked) is a tree, locked */
                static uint8_t g[4096]; long gn = file_bytes("testdata/saves/2026-11-25-2320-v0.4.4-tree.sav", g, sizeof g);
                if (gn < 0) gn = file_bytes("sim/testdata/saves/2026-11-25-2320-v0.4.4-tree.sav", g, sizeof g);
                if (gn != 2320 || g[2314] != 5) TRF("C: the golden tree save: %ld B, byte 2314 %d (want 2320 B, 5)", gn, gn > 2314 ? g[2314] : -1);
                else { file_put(sav, g, gn); tank_init(&T, 9); progression_wake(&T, 0);
                       if (!(T.sd_unlocks & SD_ITEM_TREE) || !tank_decor_locked(&T, I_TREE)) TRF("C: the golden tree save: not a locked tree after a load"); }
            }
#endif
            printf("tree C: the owned byte 2314: a tree only at 1, 3, 5 and 7 (%d of 256 read wrong)\n", wrong);
        }
        fresh(44); progression_save(&T);                                 /* a 0.4.3 save: 2304 bytes, no tree (a big screen's: 3336, 2304..2559 its room) */
        n = file_bytes(sav, b1, sizeof b1);
#ifdef TANK_P4
        memset(b1 + 2304, 0, 2560 - 2304); file_put(sav, b1, n);
#else
        file_put(sav, b1, 2304);
#endif
        tank_init(&T, 9); progression_wake(&T, 0);
        if ((T.sd_unlocks & SD_ITEM_TREE) || tank_decor_in(&T, I_TREE)) TRF("C: a 0.4.3 save loaded with a tree");
        progression_save(&T); n = file_bytes(sav, b1, sizeof b1); int nz = 0; for (int i = 2304; i < 2320 && i < n; i++) nz += b1[i] != 0;
        if (n != TR_SAVE_B || nz) TRF("C: a 0.4.3 save saved back %ld B with %d of 2304..2319 not zero", n, nz);
        printf("tree C: %d B", TR_SAVE_B); printf(" (2304..2307 reserved, zero); x, depth, rank, had at 2308..2314, back after a load; owned, shelved and locked through a rollback's save; a 2304-byte save loads with none, saves back whole with its bytes zero\n");
    }
    {   /* D: THE TWINKLE */
        fresh(45); T.sd_balance = 500; progression_buy(&T, I_TREE);
        tank_decor_set(&T, I_TREE, TANK_FX0 + TANK_FW * 0.5f, DECOR_Z_FRONT); T.clock = 1.0f;   /* (no glint at 1.0) */
        int day_px = -1, night_px = -1, frame_px;
        frame(fa, false); frame(fa, false); render_tree_px(&frame_px, &day_px);
        frame(fa, true); frame(fa, true); render_tree_px(NULL, &night_px);
        if (day_px != 720 || night_px != 1292 || frame_px != 1292) TRF("D: the lights redraw %d px by day, %d with the light off (want 720 / 1292; at most %d)", day_px, night_px, frame_px);
        render_debug_tree_level(1.0f); frame(fa, false); frame(fa, false);
        render_debug_tree_level(0.55f); frame(fb2, false); frame(fb2, false);
        int changed = 0; long lhi = 0, llo = 0;
        for (int i = 0; i < TANK_W * TANK_H; i++) if (fa[i] != fb2[i]) { changed++; lhi += lum(fa[i]); llo += lum(fb2[i]); }
        if (changed != 6 * 21 * 4) TRF("D: by day %d px change with the lights' level (want the six balls' %d: 21 cells each)", changed, 6 * 21 * 4);
        if (!changed || llo * 100 > lhi * 66) TRF("D: the dimmest is %ld%% of the brightest (want under 66%%)", changed ? llo * 100 / lhi : 0);
        printf("tree D: %d px a frame by day, %d with the light off; %d px of the six balls change with the level, the dimmest %ld%% as bright\n", day_px, night_px, changed, changed ? llo * 100 / lhi : 0);
        render_debug_tree_level(-1);
        int lo[6], hi[6], when_hi[6], cnt = 0;
        for (int b = 0; b < 6; b++) { lo[b] = 1 << 30; hi[b] = -1; when_hi[b] = 0; }
        for (int k = 0; k < 48; k++) {                               /* 12 s, a quarter second apart */
            T.clock = 2.0f + k * 0.25f; frame(fa, false);
            for (int b = 0; b < 6; b++) { int x, y; light_px(b, &x, &y); int l = lum(fa[y * TANK_W + x]); if (l < lo[b]) lo[b] = l; if (l > hi[b]) { hi[b] = l; when_hi[b] = k; } }
        }
        for (int b = 0; b < 6; b++) { if (hi[b] <= 0 || lo[b] * 100 > hi[b] * 75) TRF("D: light %d does not swell and dim (%d .. %d)", b, lo[b], hi[b]); }
        for (int a = 0; a < 6; a++) for (int b = a + 1; b < 6; b++) cnt += abs(when_hi[a] - when_hi[b]) >= 2;
        if (cnt < 12) TRF("D: the lights are in step (%d of 15 pairs apart)", cnt);
        printf("tree D: over 12 s each light swells and dims; %d of 15 pairs brightest at different moments\n", cnt);
    }
    {   /* E: EVERY LIGHT (0.4.4, THE NIGHT LIGHTS): the tree alone, the pumpkin with it (both lit, each its own), the pumpkin shelved,
           by day; each light on the sand beside its piece; the per-frame cost of both pinned */
        fresh(46); T.sd_balance = 500; progression_buy(&T, I_TREE); T.clock = 1.0f;   /* (no glint at 1.0) */
        tank_decor_set(&T, I_TREE, TANK_FX0 + TANK_FW * 0.72f, DECOR_Z_BACK);
        int it[2], n;
        frame(fa, true); frame(fa, true);
        n = render_night_lights(it);
        if (n != 1 || it[0] != I_TREE) TRF("E: the tree alone: %d lights (%d)", n, it[0]);
        own_pumpkin(); tank_decor_set(&T, I_PUMPKIN, TANK_FX0 + TANK_FW * 0.26f, DECOR_Z_BACK);
        frame(fa, true); frame(fa, true);
        n = render_night_lights(it); int tree_px, span_px, movers; render_tree_px(NULL, &tree_px); render_night_light_counts(&span_px, &movers);
        if (n != 2 || it[0] != I_PUMPKIN || it[1] != I_TREE) TRF("E: both: %d lights (%d, %d) - want the pumpkin's and the tree's", n, it[0], it[1]);
        if (tree_px != 1292) TRF("E: both: the tree's lights redrew %d px (want 1292)", tree_px);
        if (movers > T.n_fish + 1) TRF("E: both: %d movers touched for %d fish", movers, T.n_fish);
        /* each light on its own sand: the sand beside each piece, both lit, against the same tank with no light at all */
        render_debug_lights_off(true); frame(fb2, true); frame(fb2, true); render_debug_lights_off(false); frame(fa, true); frame(fa, true);
        const int sy = TANK_BOT - 10;
        for (int k = 0; k < 2; k++) {
            const int item = k ? I_TREE : I_PUMPKIN, x = (int)tank_decor_x(&T, item) + (k ? -TREE_HALF_W - 8 : PUMPKIN_HALF_W + 8);
            long lit = 0, dark = 0; for (int dx = -3; dx <= 3; dx++) { lit += lum(fa[sy * TANK_W + x + dx]); dark += lum(fb2[sy * TANK_W + x + dx]); }
            if (lit * 100 < dark * 115) TRF("E: the %s's light on the sand beside it: %ld against %ld with none (want 15%% more at least)", k ? "tree" : "pumpkin", lit / 7, dark / 7);
        }
        /* both close together: the overlap screened - never pure white, never brighter than either alone by more than the other's own */
        tank_decor_set(&T, I_TREE, tank_decor_x(&T, I_PUMPKIN) + 96, DECOR_Z_BACK); frame(fa, true); frame(fa, true);
        { int sat = 0; const int mx = (int)tank_decor_x(&T, I_PUMPKIN) + 48;
          for (int y = TANK_BOT - 120; y < TANK_BOT - 20; y++) for (int x = mx - 20; x <= mx + 20; x++) {
              if (render_decor_covers(I_PUMPKIN, x, y) || render_decor_covers(I_TREE, x, y)) continue;
              const uint16_t q = FB_SWAP16(fa[y * TANK_W + x]); sat += (q >> 11) == 31 && ((q >> 5) & 63) == 63; }
          if (sat) TRF("E: two lights overlapping: %d px blown out (white-yellow)", sat); }
        progression_shelve(&T, I_PUMPKIN); frame(fa, true); frame(fa, true);
        n = render_night_lights(it);
        if (n != 1 || it[0] != I_TREE) TRF("E: the pumpkin shelved: %d lights (%d)", n, it[0]);
        frame(fa, false); frame(fa, false);
        if (render_night_lights(it) != 0) TRF("E: by day a night light");
        printf("tree E: the tree alone, both (the pumpkin's and the tree's, each on its own sand; the tree's lights %d px, %d movers touched), close together not blown out, the pumpkin shelved, none by day\n", tree_px, movers);
    }
    {   /* F: EVERY REBAKE (0.4.4): after each change - the light off and on, a move, a buy, a sale, a shelving, a putting back, a depth - the
           frame is the frame a scene baked from nothing gives (no stale light left in the scene, none missing) */
        static uint16_t scene2[TANK_W * TANK_H]; uint16_t *sc[2] = { scene, scene2 }; int cur = 0;
        fresh(47); T.sd_balance = 2000; progression_buy(&T, I_TREE); own_pumpkin(); progression_buy(&T, 2); T.clock = 1.0f;
        tank_decor_set(&T, I_PUMPKIN, TANK_FX0 + TANK_FW * 0.3f, DECOR_Z_BACK); tank_decor_set(&T, I_TREE, TANK_FX0 + TANK_FW * 0.7f, DECOR_Z_BACK);
        render_set_scene_cache(sc[cur]); frame(fa, true); frame(fa, true);
        static const char *EV[] = { "the light on", "the light off again", "the tree moved", "the pumpkin moved", "the tree IN FRONT", "the pumpkin shelved",
                                    "the pumpkin put back", "the tree sold", "the tree bought", "the castle upgraded", "the castle moved over the pumpkin",
                                    "the light on again", "a new background by day" };
        bool night = true;
        for (int e = 0; e < (int)(sizeof EV / sizeof EV[0]); e++) {
            switch (e) {
            case 0: night = false; break;
            case 1: night = true; break;
            case 2: tank_decor_set(&T, I_TREE, TANK_FX0 + TANK_FW * 0.6f, DECOR_Z_BACK); break;
            case 3: tank_decor_set(&T, I_PUMPKIN, TANK_FX0 + TANK_FW * 0.2f, DECOR_Z_BACK); break;
            case 4: tank_decor_set(&T, I_TREE, tank_decor_x(&T, I_TREE), DECOR_Z_FRONT); tank_decor_raise(&T, I_TREE); break;
            case 5: progression_shelve(&T, I_PUMPKIN); break;
            case 6: progression_unshelve(&T, I_PUMPKIN); break;
            case 7: progression_sell(&T, I_TREE); break;
            case 8: progression_buy(&T, I_TREE); break;
            case 9: progression_buy(&T, 2); break;
            case 10: tank_decor_set(&T, 2, tank_decor_x(&T, I_PUMPKIN) + 40, DECOR_Z_FRONT); tank_decor_raise(&T, 2); break;
            case 11: night = false; break;
            case 12: T.sd_unlocks |= SD_ITEM_BG(BG_TWILIGHT); T.bg_now = BG_TWILIGHT; break;   /* (the review of tree-044: the tree kept the old water's tones) */
            }
            frame(fa, night); frame(fa, night);                                     /* the scene as it goes */
            static void *ds_ = NULL; if (!ds_) ds_ = malloc(render_decor_scratch_size());   /* (one scratch, made fresh each time: no leak per event) */
            cur ^= 1; render_set_decor_scratch(ds_); render_set_scene_cache(sc[cur]); frame(fb2, night); frame(fb2, night);   /* one baked from nothing: every
                                                                                                         piece's tones made again too (the decor scratch forgotten) */
            int d = 0; for (int i = 0; i < TANK_W * TANK_H; i++) d += fa[i] != fb2[i];
            if (d) TRF("F: %s: %d px differ from a scene baked from nothing", EV[e], d);
        }
        render_set_scene_cache(scene);
        printf("tree F: %d changes (the light, moves, a depth, shelving, a sale, a buy, the castle, a background) each rebake to the scene baked from nothing, the pieces' tones made again\n", (int)(sizeof EV / sizeof EV[0]));
    }
#ifdef TANK_P4
    printf("tree G: the big screens have no grass loop (their grass is drawn live, lit per span as E sees): not run\n");
#else
    {   /* G: THE GRASS LOOP's lights (0.4.4): at LOW and MEDIUM the night's fronds come from the loop's bake (between frames); the second lit
           piece's light reaches them as the first's does - the fronds beside the tree, with a pumpkin lit too, brighter than with the tree on
           the shelf (until 0.4.4 the loop's bake kept the first light only) */
        static const int LV[2] = { RENDER_GFX_LOW, RENDER_GFX_MEDIUM };
        render_debug_loop_one_light(getenv("PT_LOOP_ONE_LIGHT") != NULL);         /* (the control: the loop's bake with the first light only - it must FAIL) */
        for (int q = 0; q < 2; q++) {
            long fr[2] = { 0, 0 }; int fn[2] = { 0, 0 };
            for (int with = 0; with < 2; with++) {
                fresh2(48, false); T.sd_balance = 500; own_pumpkin(); progression_buy(&T, I_TREE); T.clock = 1.0f;
                tank_decor_set(&T, I_PUMPKIN, TANK_FX0 + TANK_FW * 0.15f, DECOR_Z_BACK);
                float x0, x1; tank_veg_bed(&T, 2, &x0, &x1, NULL, NULL);
                tank_decor_set(&T, I_TREE, (x0 + x1) * 0.5f, DECOR_Z_BACK);           /* the tree among bed 2's fronds */
                if (!with) progression_shelve(&T, I_TREE);
                render_set_gfx_level(LV[q]); render_grass_loop_on(false); render_set_grass_loop(tr_alloc64, free, 3u << 20); render_grass_loop_lock(0); render_set_grass_loop_task(true); render_grass_loop_on(true);   /* (the board's way: baked between frames) */
                for (int f = 0; f < 400; f++) { tank_tick(&T, 0.04f, advisor_rules); T.clock = 1.0f; frame(fa, true); render_grass_loop_bake_more(&T, 4); }
                frame(fa, true);
                const int cx = (int)((x0 + x1) * 0.5f);
                for (int y = TANK_BOT - 110; y < TANK_BOT - 30; y++) for (int x = cx - 60; x <= cx + 60; x++) {
                    if (abs(x - cx) < TREE_HALF_W + 4) continue;                       /* (beside the tree, not on it) */
                    const uint16_t v = FB_SWAP16(fa[y * TANK_W + x]); const int r = (v >> 11) << 3, g = ((v >> 5) & 63) << 2, b = (v & 31) << 3;
                    if (g > r + 8 && g > b + 8) { fr[with] += r + g + b; fn[with]++; }      /* a frond's pixel */
                }
                render_grass_loop_on(false); render_set_grass_loop_task(false); render_set_gfx_level(RENDER_GFX_HIGH);
            }
            const long m0 = fn[0] ? fr[0] / fn[0] : 0, m1 = fn[1] ? fr[1] / fn[1] : 0;
            if (fn[0] < 50 || fn[1] < 50 || m1 * 100 < m0 * 105) TRF("G: %s: the fronds beside the tree %ld (%d px) lit, %ld (%d px) with it shelved (want 5%% brighter)", q ? "MEDIUM" : "LOW", m1, fn[1], m0, fn[0]);
            printf("tree G: %s: the loop's fronds beside the tree, a pumpkin lit too: %ld with the tree's light, %ld without (%d / %d px)\n", q ? "MEDIUM" : "LOW", m1, m0, fn[1], fn[0]);
        }
        render_debug_loop_one_light(false);
    }
#endif
    {   /* I: THE GLOW RINGS SWELL SMOOTHLY ON EVERY BACKGROUND (0.4.4, Strato 11-29: "an odd flicker ... around the bottom left bauble and
           top center bauble", the light off, LAGOON - REEF WALLS slightly): a ring cell is its bough's tone mixed toward the light's colour,
           and where a channel of the bough was ABOVE the light's (Lagoon's water lifts the boughs' green past the red light's 106) the mix
           took the difference unsigned - a wrapped ~4e9 times the swell - and the cell's top bits came out at random, frame to frame. Every
           background, the tree BEHIND and IN FRONT at two spots, the light off: every light stepped 0.40 .. 1.00 by 0.02, and no pixel of
           the tree's box moves a channel more than 2 steps for that */
        static const float SPOT[2] = { 0.25f, 0.70f };
        static uint16_t a[TANK_W * TANK_H], b2[TANK_W * TANK_H];
        char bad[256] = ""; int nbad = 0;
        for (int bg = 0; bg < BG_N; bg++) {
            int worst = 0;
            for (int zi = 0; zi < 2; zi++) for (int si = 0; si < 2; si++) {
                fresh(51); T.sd_balance = 500; progression_buy(&T, I_TREE); T.clock = 2.0;
                if (bg) T.sd_unlocks |= SD_ITEM_BG(bg);
                T.bg_now = bg;
                tank_decor_set(&T, I_TREE, TANK_FX0 + TANK_FW * SPOT[si], zi ? DECOR_Z_FRONT : DECOR_Z_BACK);
                const int cx = (int)tank_decor_x(&T, I_TREE), fy = (int)tank_decor_fy(&T, I_TREE);
                render_debug_tree_level(0.40f); frame(a, true); frame(a, true);
                for (int l = 1; l <= 30; l++) {
                    render_debug_tree_level(0.40f + 0.02f * l); frame(b2, true);
                    for (int y = fy - 96; y < fy + 4; y++) for (int x = cx - 40; x < cx + 40; x++) {
                        if ((unsigned)x >= TANK_W || (unsigned)y >= TANK_H) continue;
                        const uint16_t p0 = FB_SWAP16(a[y * TANK_W + x]), p1 = FB_SWAP16(b2[y * TANK_W + x]);
                        const int dr = abs((p0 >> 11) - (p1 >> 11)), dg = abs(((p0 >> 5) & 63) - ((p1 >> 5) & 63)) / 2, db = abs((p0 & 31) - (p1 & 31));
                        const int d = dr > dg ? (dr > db ? dr : db) : (dg > db ? dg : db);
                        if (d > worst) worst = d;
                    }
                    memcpy(a, b2, sizeof a);
                }
            }
            render_debug_tree_level(-1);
            if (worst > 2) { nbad++; snprintf(bad + strlen(bad), sizeof bad - strlen(bad), "%s%s (%d)", nbad > 1 ? ", " : "", bg_name(bg), worst); }
            printf("tree I: %s: the light off, the swell's biggest step on the tree %d (of 31 levels, BEHIND and IN FRONT, two spots)\n", bg_name(bg), worst);
        }
        if (nbad) TRF("I: the glow rings jump as the lights swell on %s", bad);
    }
    {   /* H: THE TOPPER (0.4.4, Strato 11-29): one seahorse post on the tree, round the base of the star - there with the tree in the
           tank (BEHIND or IN FRONT, locked too), gone with it shelved; its card says THE TREE; and the lights never paint over it: at
           either depth, by day and by night, no pixel of the seahorse shows a light's own value, every light at its dimmest and its
           brightest (some of its pixels lie on lit cells, so the check means something; and a control proves it can see a paint-over) */
        fresh(49); T.sd_balance = 2000; progression_buy(&T, I_TREE); progression_buy(&T, 7);
        if (!tank_crit_in(&T, SD_ITEM_SEAHORSE)) tank_seahorse_place(&T);
        if (!tank_seahorse_post(&T, I_TREE, 0)) TRF("H: no post on the tree");
        else {
            if (strcmp(tank_seahorse_holding(&T), "THE TREE")) TRF("H: its card says %s", tank_seahorse_holding(&T));
            const float tx = tank_decor_x(&T, I_TREE), ty = tank_decor_fy(&T, I_TREE) - TREE_POST_DY;
            if (fabsf(T.sh_x - tx) > 0.5f || fabsf(T.sh_y - ty) > 0.5f) TRF("H: on the post at %.0f,%.0f, not the star's base %.0f,%.0f", T.sh_x, T.sh_y, tx, ty);
            if (tank_seahorse_post(&T, I_TREE, 1)) TRF("H: more than one post on the tree");
        }
        progression_lock(&T, I_TREE, true);
        if (!tank_seahorse_post(&T, I_TREE, 0)) TRF("H: no post on a LOCKED tree");
        progression_lock(&T, I_TREE, false);
        static const int Z[2] = { DECOR_Z_BACK, DECOR_Z_FRONT };
        int over_lit = 0;
        for (int zi = 0; zi < 2; zi++) for (int night = 0; night < 2; night++) {
            tank_decor_set(&T, I_TREE, TANK_FX0 + TANK_FW * 0.5f, Z[zi]);
            if (!tank_seahorse_post(&T, I_TREE, 0)) { TRF("H: no post with the tree %s", zi ? "IN FRONT" : "BEHIND"); continue; }
            if (T.sh_front != (zi == 1)) TRF("H: the tree %s, the seahorse in the %s lane", zi ? "IN FRONT" : "BEHIND", T.sh_front ? "front" : "back");
            int foot, lit, bad; topper_px(night, &foot, &lit, &bad);
            over_lit += lit;
            if (foot < 100) TRF("H: %s, %s: the seahorse drew %d px", zi ? "IN FRONT" : "BEHIND", night ? "night" : "day", foot);
            if (bad) TRF("H: %s, %s: the lights painted over %d of the seahorse's %d px", zi ? "IN FRONT" : "BEHIND", night ? "night" : "day", bad, foot);
            printf("tree H: %s, %s: the seahorse on the star, %d px, %d of them over lit cells, %d painted over\n", zi ? "IN FRONT" : "BEHIND", night ? "night" : "day", foot, lit, bad);
        }
        if (!over_lit) TRF("H: the seahorse covers no lit cell: the paint-over check proves nothing");
        {   /* the control: the lights drawn AGAIN after the seahorse (render_debug_tree_late) - over it, and the check must say so */
            tank_decor_set(&T, I_TREE, TANK_FX0 + TANK_FW * 0.5f, DECOR_Z_BACK); tank_seahorse_post(&T, I_TREE, 0);
            render_debug_tree_late(true);
            int foot, lit, bad; topper_px(true, &foot, &lit, &bad);
            render_debug_tree_late(false);
            if (!bad) TRF("H: the control (the lights drawn over the seahorse) shows nothing painted over: the check is blind");
            printf("tree H: the control, the lights drawn again over the seahorse: %d of its %d px on lit cells painted over, as it must\n", bad, lit);
        }
        {   /* EVERY POST AT ONCE (the review of 7e5e8973): the castle at its third stage (4 posts), the coral grown (2), the cluster (3) and
               the volcano (3) are twelve before the tree's - a list cut at twelve dropped it. With all of them in, the tree still has its post,
               the card says THE TREE, and a seahorse on it stays put while the coral grows its second post under it */
            fresh(53); T.sd_balance = 9000;
            static const int IT[6] = { 2, 3, 4, 9, I_TREE, 7 };
            for (int k = 0; k < 6; k++) progression_buy(&T, IT[k]);
            T.castle_stage = 3; T.cluster_growth = CLUSTER_FULL; T.coral_growth = 0.3f;    /* (the coral one post short: it grows under the seahorse below) */
            if (!tank_crit_in(&T, SD_ITEM_SEAHORSE)) tank_seahorse_place(&T);
            if (!tank_seahorse_post(&T, I_TREE, 0)) TRF("H: every piece in, the coral young: no post on the tree");
            T.coral_growth = CORAL_FULL;
            if (!tank_seahorse_post(&T, I_TREE, 0)) TRF("H: every piece at its fullest: the tree's post is dropped");
            else if (strcmp(tank_seahorse_holding(&T), "THE TREE")) TRF("H: every piece at its fullest: its card says %s", tank_seahorse_holding(&T));
            {   static const int PI[5] = { 2, 3, 4, 9, I_TREE }, PN[5] = { 4, 2, 3, 3, 1 };   /* (each piece's posts at its fullest: tank.c SH_POSTS_WORST) */
                for (int k = 0; k < 5; k++) for (int q = 0; q <= PN[k]; q++) {
                    const bool got = tank_seahorse_post(&T, PI[k], q);
                    if (got != (q < PN[k])) TRF("H: every piece at its fullest: item %d's post %d %s", PI[k], q, got ? "is one too many" : "is missing");
                }
            }
            T.coral_growth = 0.3f; tank_seahorse_post(&T, I_TREE, 0); T.sh_stay = 600;   /* (on the tree, staying) */
            T.coral_growth = CORAL_FULL;
            for (int f = 0; f < 50; f++) tank_tick(&T, 0.04f, advisor_rules);
            if (T.sh_mode != SH_PERCH || T.sh_akind != SH_ANCHOR_POST || T.sh_aitem != I_TREE) TRF("H: the coral grew its second post: the seahorse let go of the tree (mode %d item %d)", T.sh_mode, T.sh_aitem);
            printf("tree H: every post-bearing piece at its fullest: the tree's post %s, the seahorse %s\n", tank_seahorse_post(&T, I_TREE, 0) ? "there" : "MISSING", T.sh_aitem == I_TREE ? "on it" : "gone");
        }
        progression_shelve(&T, I_TREE);
        if (tank_seahorse_post(&T, I_TREE, 0)) TRF("H: a post on a SHELVED tree");
    }
#ifndef TANK_P4
    for (int li = 0; li < 3; li++) {   /* J: THE NIGHT LIGHTS AFTER A BOOT SHOW (0.4.4 audit r1 NL-1, STR-1; r2 STR2-1): a start
           with the light off (a power-on, a wake, a MY TANKS swap) plays the boot show, and render_boot_scene_done baked the scene again
           between frames - when every light is off (the frame's end) - while the signature still said lit: the glow on the sand and the
           pieces gone till morning. On HIGH (the default) the loop sits the night out and kept no lights at all (r2: the fix held on
           MEDIUM and LOW only). Each level, in main.c's own order: tank_init's night false, the light off by MANUAL (night found by the
           first tank_tick), the stats card's one-shot frame, then the gate tested after the tick as the firmware does; the scene's sand
           beside the pumpkin and the tree 30 frames after the show against the first loading frame */
        static uint16_t fb[TANK_W * TANK_H];
        static const int LV[3] = { RENDER_GFX_HIGH, RENDER_GFX_MEDIUM, RENDER_GFX_LOW }; static const char *LVN[3] = { "HIGH", "MEDIUM", "LOW" };
        const int lv = LV[li];
        fresh2(55, false); T.sd_balance = 500; own_pumpkin(); progression_buy(&T, I_TREE);
        tank_decor_set(&T, I_PUMPKIN, TANK_FX0 + TANK_FW * 0.25f, DECOR_Z_BACK); tank_decor_set(&T, I_TREE, TANK_FX0 + TANK_FW * 0.70f, DECOR_Z_BACK);
        for (int b = 0; b < tank_veg_beds(&T); b++) tank_veg_set(&T, b, 0.3f);
        render_set_gfx_level(lv); render_grass_loop_on(false); render_set_grass_loop(tr_alloc64, free, 3u << 20); render_grass_loop_lock(88); render_grass_loop_on(true);
        T.light_override = false; T.light_auto = false; T.light_manual_off = true; T.night = false;   /* (as the save and tank_init leave it) */
        if (T.n_fish > 0) render_tank(&T, fb, TANK_W);                  /* (main.c: the stats card's one-shot frame, night not found yet) */
        const int sy = TANK_BOT - 10, px = (int)tank_decor_x(&T, I_PUMPKIN) + PUMPKIN_HALF_W + 10, tx = (int)tank_decor_x(&T, I_TREE) - TREE_HALF_W - 10;
        long load[2] = { -1, -1 }, after[2] = { -1, -1 }; bool tried = false, began = false, loaded = false; int held = 0, t0 = -1; float ts = 0; const float dt = 1.0f / 11;
        for (int fr = 0; fr < 2000 && held < 30; fr++) {
            tank_tick(&T, dt, advisor_rules);
            bool loading = false;
            if (!loaded) {                                              /* (main.c: the gate, after the tick) */
                if (render_grass_loop_warming() || boot_show_on() || (!tried && !T.night)) { if (t0 < 0) t0 = fr; loading = fr - t0 < 165; if (!loading) loaded = true; }
                else if (t0 >= 0) loaded = true;
            }
            if (!loading && boot_show_on()) boot_show_end();
            if (loading) {
                const int baked = render_grass_loop_bake_more(&T, 2);
                if (baked == 0 && (!boot_show_on() || render_grass_loop_warming())) { render_tank(&T, fb, TANK_W); if (load[0] < 0) { load[0] = sand_lum(sy, px); load[1] = sand_lum(sy, tx); } }
                if (!tried && boot_show_ready()) { tried = true; began = boot_show_begin(&T, false, tr_alloc64, free); }
                if (boot_show_on()) {
                    const int n = render_grass_loop_n();
                    if (!boot_show_frame(&T, fb, ts, !render_grass_loop_warming(), n ? (float)render_grass_loop_ready() / n : 0)) { boot_show_end(); loaded = true; }
                    ts += dt;
                }
            } else { render_tank(&T, fb, TANK_W); if (load[0] < 0) { load[0] = sand_lum(sy, px); load[1] = sand_lum(sy, tx); } if (loaded) held++; }
        }
        after[0] = sand_lum(sy, px); after[1] = sand_lum(sy, tx);
        render_grass_loop_on(false); render_set_gfx_level(RENDER_GFX_HIGH);
        if (!T.night || !began || held < 30 || load[0] < 0) TRF("J %s: (the test) no show at night (night %d, began %d, frames after it %d)", LVN[li], T.night, began, held);
        else if (after[0] * 10 < load[0] * 9 || after[1] * 10 < load[1] * 9)
            TRF("J %s: after a boot show at night the pieces' light is gone from the sand: the pumpkin %ld -> %ld, the tree %ld -> %ld", LVN[li], load[0], after[0], load[1], after[1]);
        printf("tree J: a boot show at night on %s: the sand beside the pumpkin %ld -> %ld, beside the tree %ld -> %ld (the loading frame -> 30 frames after the show)\n", LVN[li], load[0], after[0], load[1], after[1]);
    }
#endif
    {   /* K: THE TOPPER A REGULAR SIGHT (0.4.4 audit r1 SH-1): with any seagrass grown a blade always outscored a post, and the tree's
           default spot sits in bed 0 - 0 holds on the tree in ~4,100. The tree at its default spot, the seahorse, the grass held at a
           middling and a tall height; hours of the tank's time: of its holds, between one in five and a little under one in two on the
           tree's star (aimed at about 0.29), and it still leaves it for blades */
        static const float GH[2] = { 0.35f, 0.55f };
        const int hours = getenv("PT_TREE_K_HOURS") ? atoi(getenv("PT_TREE_K_HOURS")) : 6;
        for (int g = 0; g < 2; g++) {
            fresh2(57 + g, false); T.sd_balance = 2000; progression_buy(&T, I_TREE); progression_buy(&T, 7);
            if (!tank_crit_in(&T, SD_ITEM_SEAHORSE)) tank_seahorse_place(&T);
            for (int b = 0; b < tank_veg_beds(&T); b++) tank_veg_set(&T, b, GH[g]);
            int holds = 0, on_tree = 0, blades = 0, twice = 0; int last_kind = -1, last_item = -2; float last_x = -1, last_y = -1; bool was_perch = false;
            const long d0 = tank_debug_sh_tree_draws();
            for (long k = 0; k < (long)hours * 3600 * 10; k++) {
                tank_tick(&T, 0.1f, advisor_rules); T.night = false; T.light_override = true; T.light_on = true;
                if (k % 600 == 0) for (int b = 0; b < tank_veg_beds(&T); b++) tank_veg_set(&T, b, GH[g]);   /* (held at that height) */
                const bool perch = T.sh_mode == SH_PERCH && !T.sh_hitched;
                if (perch && (!was_perch || T.sh_akind != last_kind || T.sh_aitem != last_item || T.sh_ax != last_x || T.sh_ay != last_y)) {
                    const bool tree_now = T.sh_akind == SH_ANCHOR_POST && T.sh_aitem == I_TREE;
                    if (tree_now && last_kind == SH_ANCHOR_POST && last_item == I_TREE) twice++;   /* (the star again, straight after it) */
                    holds++; if (tree_now) on_tree++; if (T.sh_akind == SH_ANCHOR_BLADE) blades++;
                    last_kind = T.sh_akind; last_item = T.sh_aitem; last_x = T.sh_ax; last_y = T.sh_ay;
                }
                was_perch = perch;
            }
            const float share = holds ? (float)on_tree / holds : 0;
            if (twice) TRF("K: grass %.2f: the star taken %d times straight after itself (never twice running)", GH[g], twice);
            if (tank_debug_sh_tree_draws() == d0) TRF("K: grass %.2f: the topper's draw never ran", GH[g]);
            if (holds < 40 || share < 0.20f || share > 0.45f || blades < holds / 3)
                TRF("K: grass %.2f: %d of %d holds on the tree (%.0f%%), %d on blades - want 20..45%% on the tree and the blades still most", GH[g], on_tree, holds, share * 100, blades);
            printf("tree K: grass %.2f, %d h: %d holds, %d on the tree's star (%.0f%%), %d on blades\n", GH[g], hours, holds, on_tree, share * 100, blades);
        }
        {   /* ... and a tank with NO tree never draws for the star (0.4.5: the castle here has its own draw, THE PIECES' SHARE -
               --selftest-sh-share C pins a tank with no piece picking exactly as before), with the castle's posts and the grass there, for
               hours; nor does a placement (a load, the shelf) with one */
            fresh2(61, false); T.sd_balance = 2000; progression_buy(&T, 2); progression_buy(&T, 7);
            if (!tank_crit_in(&T, SD_ITEM_SEAHORSE)) tank_seahorse_place(&T);
            for (int b = 0; b < tank_veg_beds(&T); b++) tank_veg_set(&T, b, 0.35f);
            const long d0 = tank_debug_sh_tree_draws(); int moves = 0; float lx = T.sh_ax, ly = T.sh_ay;
            for (long k = 0; k < 3L * 3600 * 10; k++) {
                tank_tick(&T, 0.1f, advisor_rules); T.night = false; T.light_override = true; T.light_on = true;
                if (T.sh_ax != lx || T.sh_ay != ly) { moves++; lx = T.sh_ax; ly = T.sh_ay; }
            }
            if (tank_debug_sh_tree_draws() != d0 || moves < 50) TRF("K: no tree: the topper's draw ran %ld times in %d picks (want 0 in 50+)", tank_debug_sh_tree_draws() - d0, moves);
            progression_buy(&T, I_TREE); const long d1 = tank_debug_sh_tree_draws();
            for (int r = 0; r < 20; r++) tank_seahorse_place(&T);
            if (tank_debug_sh_tree_draws() != d1) TRF("K: a placement with a tree in drew for the star (the old rule there)");
            printf("tree K: no tree: %d picks over 3 h, the topper's draw %ld times; 20 placements with a tree in: %ld\n", moves, tank_debug_sh_tree_draws() - d0, tank_debug_sh_tree_draws() - d1);
        }
    }
    {   /* M (0.4.5 audit, the pages fix 3): THE SHOP MODAL'S LINE under IN THE TANK / ON THE SHELF. A season's piece in the tank and
           LOCKED says LOCKED IN PLACE first (a hold on it opens nothing: what the keeper needs there) - the pumpkin out of season
           today, the tree from January. The season's line stays on the shelf and unlocked; a locked castle and a growing plant
           on the shelf as before */
        fresh(4242); own_pumpkin(); char sub[28];
        #define LINE(i_) render_shop_shelf_line(&T, (i_), sub, sizeof sub)
        #define SAYS(i_, w_, what_) do { const char *l_ = LINE(i_); if (!l_ ? (w_) != NULL : !(w_) || strcmp(l_, (w_))) TRF("M: %s says '%s' (want '%s')", (what_), l_ ? l_ : "nothing", (w_) ? (w_) : "nothing"); } while (0)
        const char *season = SD_PUMPKIN_IN_SHOP ? NULL : "NOT IN THE SHOP NOW";
        SAYS(I_PUMPKIN, season, "the pumpkin in the tank, unlocked");
        if (!progression_lock(&T, I_PUMPKIN, true)) TRF("M: the pumpkin would not lock");
        SAYS(I_PUMPKIN, "LOCKED IN PLACE", "the pumpkin in the tank, LOCKED");
        T.sd_shelved |= SD_ITEM_PUMPKIN;
        SAYS(I_PUMPKIN, season, "the pumpkin on the shelf (its lock kept)");
        T.sd_shelved &= ~SD_ITEM_PUMPKIN; progression_lock(&T, I_PUMPKIN, false);
        if (!progression_buy(&T, I_TREE) && !(T.sd_unlocks & SD_ITEM_TREE)) { T.sd_balance += SD_PRICE_TREE; if (!progression_buy(&T, I_TREE)) TRF("M: no tree"); }
        const char *tseason = SD_TREE_IN_SHOP ? NULL : "NOT IN THE SHOP NOW";
        SAYS(I_TREE, tseason, "the tree in the tank, unlocked");
        progression_lock(&T, I_TREE, true);
        SAYS(I_TREE, "LOCKED IN PLACE", "the tree in the tank, LOCKED");
        T.sd_shelved |= SD_ITEM_TREE;
        SAYS(I_TREE, tseason, "the tree on the shelf");
        T.sd_unlocks |= SD_ITEMS[2].bit; progression_lock(&T, 2, true);
        SAYS(2, "LOCKED IN PLACE", "the castle in the tank, LOCKED");
        T.sd_unlocks |= SD_ITEMS[0].bit; T.sd_shelved |= SD_ITEMS[0].bit;
        SAYS(0, "GROWING", "the plant on the shelf");
        #undef SAYS
        #undef LINE
        printf("tree M: the shop modal's line - a season's piece LOCKED in the tank says LOCKED IN PLACE; on the shelf and unlocked its season's line (%s); the castle, the plant as before\n",
               season ? season : "none: in season");
    }
    render_set_scene_cache(NULL); render_set_vignette_cache(NULL); render_set_dirty_mask(NULL);
    remove(sav);
    printf("selftest-tree: %s\n", nfail ? "FAIL" : "PASS");
    return nfail ? 1 : 0;
}
