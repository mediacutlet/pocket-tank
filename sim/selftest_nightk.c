#define _DEFAULT_SOURCE
/* selftest_nightk.c - --selftest-nightk (0.4.5, 12-01, Bananna's 8 inch): THE LIGHT OFF ON THE BIG SCREENS.
 * The backlight's floor keeps it from taking off all that light off should, so the picture takes off the rest
 * (firmware/main/backlight_map.h bl_night_k256, render.h render_set_night_k). Every frame rendered as the boards render
 * it (the scene cache, the vignette cache, the dirty mask).
 *   A  EVERY PIXEL: a night tank with every glow there is - the lava and its bubbles, the tree's lights and star, the lantern's
 *      flame and face, the castle's windows, torches and den lamp, the lights' halos on the water and the sand, a fish's glow
 *      (EVO_LURE, EVO_NEON), a background's own lit pixels and its embers (the Volcanic Vent), Twilight's drift - drawn at the
 *      picture share of the 8 inch at slider 5 (k from bl_night_k256, the measured floor) against k = 256: every channel of
 *      every pixel is k times what it was (to the 565 rounding and the dither: 2 steps of 31, 3 of 63), and the frame's light
 *      never over the share. A glow left out of the share fails here (12-01: the tests' uncached background did). A channel
 *      at the top of its range in the full-share frame may be clipped there (the lava under the tree's light: 31 before the
 *      vignette) and comes back unclipped at a lower k: it is held between k x its value and k x the full range.
 *   B  BACK AGAIN: k = 256 after it gives the first frame to the bit (nothing kept from the dim frame)
 *   C  THE DAY: with the light on, any k draws the day's frame to the bit
 *   D  THE SLIDER: the brightest glow pixel (the lava's) drops by the share at slider 5, 30 and 100 on the 8 inch
 *   E  THE LIGHT GOING OFF (review finding 1, 12-02): main.c's frame in its order - brightness_apply's k (backlight_map.h
 *      bl_light_off_k256, the function it calls), then tank_tick (the double-tap's light_manual_off: the night flips here),
 *      then the render. ONE scene bake at the light-off, none after. Its control, 88a02e47's order (k = 256 until the
 *      frame after the flip), must bake twice - the check sees the fault it is for. And a drag of the slider with the light
 *      off (a step every 2 frames, 5 -> 60): no bake while the finger moves, one when it has held still (bl_k_settle,
 *      note 8); the control, k at every step, bakes at each
 *   G  THE GLOWS ARE THERE (review finding 4, 12-02): before A, each glowing piece (the castle, the lantern, the volcano,
 *      the tree) is placed and lights pixels of the night frame that are not there with it shelved, and the glowing fish
 *      (EVO_LURE, EVO_NEON) light pixels a plain fish does not: A then judges them, not an empty tank
 *   F  THE DRAWN FRAME HOLDS THE SHARE, FROM BOTH SIDES (review finding 3, 12-02): on every big screen (its floor: the 10.1,
 *      the 8 and 7 inch, the Tab5) at slider 5, 30 and 100, on every background, the frame's mean light at light off over the
 *      full-share night frame's, and the glows' (the full-share frame's brightest 1%), within NK_BAND of k. 88a02e47's frames
 *      (render_debug_share_trunc: every conversion truncating) are the control: they must fall out of the band at slider 5.
 *      Prints the table: k, the drawn share before and after, and the eye's light off over light on (duty x drawn share). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "tank.h"
#include "progression.h"
#include "render.h"
#include "backgrounds.h"
#include "advisor.h"
#include "../firmware/main/backlight_map.h"

const char *sim_shelf_dir(void);
#ifndef TANK_P4
int selftest_nightk(void) { printf("selftest-nightk: big screens only (TANK_P4) - SKIP\n"); return 0; }
#else
static tank_t T;
static uint16_t fa[TANK_W * TANK_H], fb[TANK_W * TANK_H];
static int nfail;
#define NKF(...) do { printf("FAIL: nightk: "); printf(__VA_ARGS__); printf("\n"); nfail++; } while (0)

static void setup(uint32_t seed, int bg) {
    tank_init(&T, seed); progression_boot(&T); progression_setup_done(&T);
    for (int i = 0; i < MAX_FOOD; i++) T.food[i].alive = false;
    memset(T.algae, 0, sizeof T.algae);
    T.sd_unlocks |= SD_ITEM_CASTLE | SD_ITEM_PUMPKIN | SD_ITEM_VOLCANO | SD_ITEM_TREE;
    tank_castle_place(&T); tank_pumpkin_place(&T); tank_volcano_place(&T); tank_tree_place(&T);
    T.castle_stage = 0;                                                          /* the full castle: the den's lamp, the torches */
    if (T.n_fish > 0) T.fish[0].evo = EVO_LURE;
    if (T.n_fish > 1) T.fish[1].evo = EVO_NEON;
    for (int i = 0; i < T.n_fish; i++) { T.fish[i].x = TANK_FX0 + 40 + 60 * i; T.fish[i].y = 70 + 20 * (i & 1); }
    render_debug_force_bg(bg);
}
static void frame(uint16_t *out, bool night, int k256) {
    render_set_night_k(k256);
    T.night = night; T.light_override = true; T.light_on = !night;
    render_tank(&T, out, TANK_W); render_tank(&T, out, TANK_W);                 /* (twice: the second is the steady frame after a new bake) */
}
static int ch(uint16_t q, int c) { q = FB_SWAP16(q); return c == 0 ? q >> 11 : c == 1 ? (q >> 5) & 63 : q & 31; }
static int lum(uint16_t q) { return (ch(q, 0) << 3) * 30 + (ch(q, 1) << 2) * 59 + (ch(q, 2) << 3) * 11; }

/* THE TOLERANCE (12-02, review finding 4: 88a02e47's 2 steps of 31 and 3 of 63 either way let an undimmed dark element by -
   the night's darkest tones ARE 2 or 3 steps). Two checks: every channel of every pixel within 2 steps of k x its value either
   way (a blend over the water still truncates twice; the volcano's light is dithered over the rock and the water, a pixel a
   step either side of its cell), and every 4 x 4 cell (the dither's) at most ONE step over k x the full-share frame's (the
   rounding's own: the full-share frame truncates, up to a step under its light, so k + (1 - k)/2 over it - 0.69 at slider 5;
   measured 12-02: 0.75 at worst, the dither),
   channel by channel: an element drawn outside the share - any size, 2 steps or brighter at slider 5 (3 at k 1/2) - moves
   its cells by (1 - k) x its value. A channel at the top of its range in the full-share frame may be clipped (the lava under the tree's light): held
   under 1.5 x k x its value + 1, and left out of its cell */
#define NK_TOL_PX   2
#ifndef NK_TOL_CELL
#define NK_TOL_CELL 1.0
#endif
/* every pixel of b against a scaled by k: |b - a*k| within the 565 rounding and the dither (2 steps of 31, 3 of 63) */
static void scaled(const char *what, const uint16_t *a, const uint16_t *b, int k256) {
    long bad = 0, la = 0, lb = 0, badc = 0; int worst = 0, wx = 0, wy = 0, cx_ = 0, cy_ = 0; double cworst = 0;
    for (int y = 0; y < TANK_H; y++) for (int x = 0; x < TANK_W; x++) {
        const uint16_t pa = a[y * TANK_W + x], pb = b[y * TANK_W + x];
        la += lum(pa); lb += lum(pb);
        for (int c = 0; c < 3; c++) {
            /* a channel at the top of its range in the full-share frame may be CLIPPED there (the lava under the tree's light:
               31 before the vignette, 27 after) and come back unclipped at a lower k: judged against the full range, not its value */
            const int top = c == 1 ? 63 : 31, va = ch(pa, c), vb = ch(pb, c);
            const bool clip = va * 7 >= top * 6;                    /* (at the top of its range: perhaps clipped, its true light unknown) */
            const int lo = ((va * k256 + 128) >> 8) - NK_TOL_PX, hi = clip ? (va * k256 * 3 / 512) + 1 : ((va * k256 + 128) >> 8) + NK_TOL_PX;
            const int d = vb < lo ? lo - vb + NK_TOL_PX : vb > hi ? vb - hi + NK_TOL_PX : 0;
            if (d) { bad++; if (d > worst) { worst = d; wx = x; wy = y; } }
        }
    }
    for (int y = 0; y + 4 <= TANK_H; y += 4) for (int x = 0; x + 4 <= TANK_W; x += 4) for (int c = 0; c < 3; c++) {
        const int top = c == 1 ? 63 : 31; double sa = 0, sb = 0; bool clip = false;
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
            const int va = ch(a[(y + j) * TANK_W + x + i], c);
            clip |= va * 7 >= top * 6; sa += va; sb += ch(b[(y + j) * TANK_W + x + i], c);
        }
        if (clip) continue;                                          /* (a clipped glow's cell: its pixels' own bound above) */
        const double over = (sb - sa * k256 / 256.0) / 16;
        if (over > cworst) { cworst = over; cx_ = x; cy_ = y; }
        if (over > NK_TOL_CELL) badc++;
    }
    if (badc) NKF("%s: %ld 4x4 cells' channels over the share (worst %.2f steps at %d,%d)", what, badc, cworst, cx_, cy_);
    const double r = la ? (double)lb / la : 0;
    printf("  %-22s k %3d/256 (%.3f): frame light %.3f of k = 256's, %ld channels off the share (worst %d steps at %d,%d), the worst cell %.2f steps over at %d,%d\n",
           what, k256, k256 / 256.0, r, bad, worst, wx, wy, cworst, cx_, cy_);
    if (bad) NKF("%s: %ld channels not drawn at the share (worst %d steps at %d,%d: %04x vs %04x)", what, bad, worst, wx, wy,
                 FB_SWAP16(a[wy * TANK_W + wx]), FB_SWAP16(b[wy * TANK_W + wx]));
    /* the frame as a whole: never brighter than the share (a little darker is the 565 steps: the night's darkest tones are a
       few steps a channel, and every conversion rounds down) */
    if (r > k256 / 256.0 + 0.02) NKF("%s: the frame's light %.3f of the lit frame's, over the share %.3f", what, r, k256 / 256.0);
}
static int k_8inch(int pct) { return (int)bl_light_off_k256(pct, BL_FLOOR_P4_BETA); }   /* (brightness_apply's own function) */

/* main.c's frame: brightness_apply (its k from the night BEFORE the tick; held still while the slider moves: bl_k_settle,
   a frame 40 ms), tank_tick, the render */
static bl_k_settle_t g_ks; static int64_t g_now;
static void fw_frame(int pct, bool old_order) {
    g_now += 40000;
    render_set_night_k(old_order ? (T.night ? (int)bl_light_off_k256(pct, BL_FLOOR_P4_BETA) : 256) : bl_k_settle(&g_ks, (int)bl_light_off_k256(pct, BL_FLOOR_P4_BETA), g_now, T.night));
    tank_tick(&T, 0.04f, advisor_rules);
    render_tank(&T, fa, TANK_W);
}
static int light_off_bakes(int pct, bool old_order) {
    setup(0x5eed1205u, BG_OPEN); memset(&g_ks, 0, sizeof g_ks);
    T.light_override = false; T.light_auto = false; T.light_manual_off = false; T.hold_light = false;
    for (int i = 0; i < 10; i++) fw_frame(pct, old_order);
    if (T.night) { NKF("E: the light is not on before the double-tap"); return -1; }
    const unsigned b0 = render_debug_scene_bakes();
    T.light_manual_off = true;                                                   /* (the double-tap: touch_tick's toggle) */
    fw_frame(pct, old_order);
    if (!T.night) { NKF("E: the night did not come with the light off"); return -1; }
    for (int i = 0; i < 10; i++) fw_frame(pct, old_order);
    return (int)(render_debug_scene_bakes() - b0);
}

/* G: pixels of a over b by a clear step of light (lum, 0..25500: 2000 = 20 of 255) */
static int lit_by(const uint16_t *a, const uint16_t *b) {
    int n = 0; for (int i = 0; i < TANK_W * TANK_H; i++) n += lum(a[i]) > lum(b[i]) + 2000; return n;
}
static void glows_there(void) {
    static const struct { int item; const char *n; } PC[4] = { { 2, "castle" }, { 8, "lantern" }, { 9, "volcano" }, { 12, "tree" } };
    setup(0x5eed1205u, BG_OPEN);
    frame(fa, true, 256);
    for (int p = 0; p < 4; p++) {
        if (!tank_decor_in(&T, PC[p].item)) { NKF("G: the %s is not in the tank", PC[p].n); continue; }
        progression_shelve(&T, PC[p].item); frame(fb, true, 256); progression_unshelve(&T, PC[p].item);
        const int n = lit_by(fa, fb);
        printf("  G the %-8s lights %6d px of the night frame\n", PC[p].n, n);
        if (n < 200) NKF("G: the %s lights %d px: not in the frame", PC[p].n, n);
        setup(0x5eed1205u, BG_OPEN); frame(fa, true, 256);                       /* (its place again, as A has it) */
    }
    if (T.n_fish < 2) { NKF("G: %d fish, not the two glowing ones", T.n_fish); return; }
    const int e0 = T.fish[0].evo, e1 = T.fish[1].evo;
    T.fish[0].evo = EVO_NONE; T.fish[1].evo = EVO_NONE; frame(fb, true, 256); T.fish[0].evo = e0; T.fish[1].evo = e1;
    const int n = lit_by(fa, fb);
    printf("  G the glowing fish light %d px of the night frame\n", n);
    if (n < 20) NKF("G: the glowing fish light %d px: not in the frame", n);
}
/* the frame's light, and the light of the pixels at mask (the glows), b over a */
static void light_of(const uint16_t *a, const uint16_t *b, const uint8_t *mask, double *frame_r, double *glow_r) {
    double la = 0, lb = 0, ga = 0, gb = 0;
    for (int i = 0; i < TANK_W * TANK_H; i++) { const int x = lum(a[i]), y = lum(b[i]); la += x; lb += y; if (mask[i]) { ga += x; gb += y; } }
    *frame_r = la ? lb / la : 0; *glow_r = ga ? gb / ga : 0;
}
static uint8_t glow_mask[TANK_W * TANK_H];
static int glow_px(const uint16_t *a) {            /* the brightest 1% of the frame */
    static int hist[25600 / 64 + 1]; memset(hist, 0, sizeof hist);
    for (int i = 0; i < TANK_W * TANK_H; i++) hist[lum(a[i]) / 64]++;
    int need = TANK_W * TANK_H / 100, cut = 25600 / 64;
    while (cut > 0 && need > 0) need -= hist[cut--];
    int n = 0; for (int i = 0; i < TANK_W * TANK_H; i++) n += glow_mask[i] = lum(a[i]) / 64 > cut;
    return n;
}
#define NK_BAND_LO 0.03                            /* the frame and the glows: k - 0.03 .. k + 0.01 (measured 12-02: -0.021 .. -0.002) */
#define NK_BAND_HI 0.01

int selftest_nightk(void) {
    static char sav[512]; snprintf(sav, sizeof sav, "%s-nightk-%dx%d.sav", sim_shelf_dir(), TANK_W, TANK_H);
    setenv("POCKET_TANK_SAVE", sav, 1); remove(sav);
    /* THE BOARD'S CACHES (review finding 4, 12-02: 88a02e47's test set none, so every frame went the uncached path, not the
       board's - the scene bake, the vignette cache, the dirty mask) */
    static uint16_t scene[TANK_W * TANK_H]; static uint32_t dirty[RENDER_DIRTY_WORDS]; static uint8_t *vig;
    if (!vig) vig = malloc(render_vignette_cache_bytes());
    render_set_scene_cache(scene); render_set_vignette_cache(vig); render_set_dirty_mask(dirty);
    static const struct { int bg; const char *n; } BGS[3] = { { BG_OPEN, "open water" }, { BG_VENT, "volcanic vent" }, { BG_TWILIGHT, "twilight deep" } };
    const int k5 = k_8inch(5);
    printf("selftest-nightk: 8 inch floor %u, slider 5: picture share %d/256\n", BL_FLOOR_P4_BETA, k5);
    glows_there();
    for (int b = 0; b < 3; b++) {
        setup(0x5eed1205u, BGS[b].bg);
        printf(" %s\n", BGS[b].n);
        /* A */
        frame(fa, true, 256); frame(fb, true, k5);
        scaled("A light off, slider 5", fa, fb, k5);
        frame(fb, true, 128); scaled("A light off, k 1/2", fa, fb, 128);
        /* B */
        frame(fb, true, 256);
        if (memcmp(fa, fb, sizeof fa)) NKF("B %s: k back to 256 is not the first frame", BGS[b].n);
        /* C */
        frame(fa, false, 256); frame(fb, false, k5);
        if (memcmp(fa, fb, sizeof fa)) NKF("C %s: the day's frame moved with the night's share", BGS[b].n);
    }
    /* D: the lava's brightest pixel, the 8 inch at three slider settings */
    setup(0x5eed1205u, BG_OPEN);
    frame(fa, true, 256);
    int bi = 0; for (int i = 0; i < TANK_W * TANK_H; i++) if (lum(fa[i]) > lum(fa[bi])) bi = i;
    for (int s = 0; s < 3; s++) {
        static const int P[3] = { 5, 30, 100 };
        const int k = k_8inch(P[s]);
        frame(fb, true, k);
        const double r = lum(fa[bi]) ? (double)lum(fb[bi]) / lum(fa[bi]) : 0;
        printf("  D slider %3d: k %3d/256, the brightest glow pixel (%d,%d) %d -> %d (%.3f)\n", P[s], k, bi % TANK_W, bi / TANK_W, lum(fa[bi]), lum(fb[bi]), r);
        if (fabs(r - k / 256.0) > 0.06) NKF("D slider %d: the brightest glow fell to %.3f, the share %.3f", P[s], r, k / 256.0);
    }
    /* E */
    for (int s = 0; s < 3; s++) {
        static const int P[3] = { 5, 30, 100 };
        const int n = light_off_bakes(P[s], false), nc = light_off_bakes(P[s], true);
        printf("  E slider %3d: the light off bakes the scene %d time(s) (control, 88a02e47's order: %d)\n", P[s], n, nc);
        if (n != 1) NKF("E slider %d: the light-off baked the scene %d times, not once", P[s], n);
        if (nc != 2) NKF("E slider %d: the control baked %d times, not twice - the check cannot see the fault", P[s], nc);
    }
    /* F */
    {
        static const struct { const char *n; uint32_t floor; } BD[3] = { { "10.1", BL_FLOOR_P4_101 }, { "8/7 inch", BL_FLOOR_P4_BETA }, { "Tab5", BL_FLOOR_TAB5 } };
        static const int P[3] = { 5, 30, 100 };
        printf("  F the drawn frame at light off (every background: the worst, frame / glows), 88a02e47 -> now:\n");
        for (int d = 0; d < 3; d++) for (int s = 0; s < 3; s++) {
            const int k = (int)bl_light_off_k256(P[s], BD[d].floor);
            const double kk = k / 256.0, duty = (double)bl_duty((uint8_t)bl_level(P[s], 1), BD[d].floor, BL_DUTY_MAX) / bl_duty((uint8_t)bl_level(P[s], 0), BD[d].floor, BL_DUTY_MAX);
            double lo[2] = { 9, 9 }, hi[2] = { 0, 0 }, glo[2] = { 9, 9 }, ghi[2] = { 0, 0 }, sum[2] = { 0, 0 };
            for (int bg = 0; bg < BG_N; bg++) {
                setup(0x5eed1205u, bg);
                for (int c = 0; c < 2; c++) {                                   /* c 0: the control (88a02e47), 1: now */
                    render_debug_share_trunc(c == 0);
                    frame(fa, true, 256);
                    if (c == 0 && glow_px(fa) < 200) NKF("F: background %d has no glows to measure", bg);
                    frame(fb, true, k);
                    double fr, gr; light_of(fa, fb, glow_mask, &fr, &gr);
                    if (fr < lo[c]) lo[c] = fr; if (fr > hi[c]) hi[c] = fr; if (gr < glo[c]) glo[c] = gr; if (gr > ghi[c]) ghi[c] = gr; sum[c] += fr;
                    if (c == 1 && (fr < kk - NK_BAND_LO || fr > kk + NK_BAND_HI)) NKF("F %s slider %d background %d: the frame's light %.3f, k %.3f", BD[d].n, P[s], bg, fr, kk);
                    if (c == 1 && (gr < kk - NK_BAND_LO || gr > kk + NK_BAND_HI)) NKF("F %s slider %d background %d: the glows' light %.3f, k %.3f", BD[d].n, P[s], bg, gr, kk);
                }
            }
            render_debug_share_trunc(false);
            printf("    %-8s slider %3d: k %.3f | frame %.3f..%.3f -> %.3f..%.3f | glows %.3f..%.3f -> %.3f..%.3f | the eye (light off / on, mean) %.3f -> %.3f\n",
                   BD[d].n, P[s], kk, lo[0], hi[0], lo[1], hi[1], glo[0], ghi[0], glo[1], ghi[1], duty * sum[0] / BG_N, duty * sum[1] / BG_N);
            if (P[s] == 5 && lo[0] >= kk - NK_BAND_LO) NKF("F %s: the control (88a02e47's truncation) stayed in the band (%.3f): the check cannot see the fault", BD[d].n, lo[0]);
        }
    }
    /* E: the drag */
    for (int c = 0; c < 2; c++) {
        setup(0x5eed1205u, BG_OPEN); memset(&g_ks, 0, sizeof g_ks);
        T.light_override = false; T.light_auto = false; T.light_manual_off = true; T.hold_light = false;
        for (int i = 0; i < 10; i++) fw_frame(5, false);
        const unsigned b0 = render_debug_scene_bakes();
        for (int pct = 10; pct <= 60; pct += 5) for (int f = 0; f < 2; f++) { if (c) { memset(&g_ks, 0, sizeof g_ks); } fw_frame(pct, false); }
        const unsigned b1 = render_debug_scene_bakes();
        for (int i = 0; i < 10; i++) fw_frame(60, false);
        const unsigned b2 = render_debug_scene_bakes();
        printf("  E the slider dragged 5 -> 60 with the light off%s: %u bake(s) while it moves, %u when it holds still\n", c ? " (control: k at every step)" : "", b1 - b0, b2 - b1);
        if (!c && (b1 - b0 != 0 || b2 - b1 != 1)) NKF("E drag: %u bakes while the slider moved, %u after - not 0 and 1", b1 - b0, b2 - b1);
        if (c && b1 - b0 < 10) NKF("E drag: the control baked %u times in 11 steps - the check cannot see the fault", b1 - b0);
    }
    /* E: the slider moved by day, then the light off at once (the second review, 12-02): one bake, at the new level's k */
    {
        setup(0x5eed1205u, BG_OPEN); memset(&g_ks, 0, sizeof g_ks);
        T.light_override = false; T.light_auto = false; T.light_manual_off = false; T.hold_light = false;
        for (int i = 0; i < 10; i++) fw_frame(5, false);
        for (int pct = 10; pct <= 60; pct += 5) for (int f = 0; f < 2; f++) fw_frame(pct, false);
        const unsigned b0 = render_debug_scene_bakes();
        T.light_manual_off = true; for (int i = 0; i < 20; i++) fw_frame(60, false);
        const unsigned nb = render_debug_scene_bakes() - b0;
        printf("  E the slider dragged 5 -> 60 by day, the light off 40 ms later: %u bake(s), k %d/256 (the level's %d)\n", nb, render_night_k(), k_8inch(60));
        if (nb != 1 || render_night_k() != k_8inch(60)) NKF("E day drag then light off: %u bakes, k %d - not 1 at %d", nb, render_night_k(), k_8inch(60));
    }
    /* H: a page is not a share frame (the second review, 12-02): the settings page drawn after a light-off tank frame is the
       page drawn after an undimmed one, to the bit - with the light still off, and with the light come on under the page
       (no tank frame since: the morning's auto light). The tank under the page is drawn first, as on the board */
    {
        static uint16_t pr[TANK_W * TANK_H], pn[TANK_W * TANK_H];
        setup(0x5eed1205u, BG_OPEN);
        for (int day = 0; day < 2; day++) {
            frame(fa, true, 256); if (day) T.night = false, T.light_on = true;
            memset(pr, 0, sizeof pr); render_settings(&T, pr, TANK_W, 5, 50);
            frame(fa, true, k5); if (day) T.night = false, T.light_on = true;
            memset(pn, 0, sizeof pn); render_settings(&T, pn, TANK_W, 5, 50);
            int diff = 0; for (int i = 0; i < TANK_W * TANK_H; i++) diff += pr[i] != pn[i];
            printf("  H the settings page after a light-off frame (k %d/256)%s: %d pixel(s) differ from the page after an undimmed one\n", k5, day ? ", the light come on under it" : "", diff);
            if (diff) NKF("H page%s: %d pixels took the share frame's rounding", day ? " (light on under it)" : "", diff);
        }
    }
    render_set_night_k(256); render_debug_force_bg(-1);
    render_set_scene_cache(NULL); render_set_vignette_cache(NULL); render_set_dirty_mask(NULL); remove(sav);
    printf("selftest-nightk: %s\n", nfail ? "FAIL" : "PASS");
    return nfail ? 1 : 0;
}
#endif
