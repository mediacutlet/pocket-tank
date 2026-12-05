/* vicon_bench.c - the fish card's code-drawn icons (common/vicons.c, 0.4.4 item 8) in the sim:
 *   --vicon-bench            what the card costs a frame - the numbers the firmware's one-shot boot log gives ("stats
 *                            card: redraw / blit") plus the whole frame and, on the big screens, the tiles the card marks
 *                            for the display port - with the 2x card off (PT_CARD2X=0, the control) and on. Host time:
 *                            the ratios carry to a board, not the milliseconds.
 *   --selftest-vicons        each icon's pixels at 1x and 2x against the hashes below, and the warm-up's hash against
 *                            render.h's RENDER_VICONS_HASH (what a board's boot log checks itself against), so a later
 *                            change to the shapes or the rasterizer cannot alter them unseen (on purpose: run with
 *                            PT_VICON_HASHES=1 and paste what it prints).
 *   --selftest-card2x-taps   (the big screens; elsewhere it passes at once) every tap target of the bigger card (1.5x on
 *                            the Waveshare screens, 2x on the Tab5) - each
 *                            tool's tile, GIVE's, NEXT, MORE - answers at its 2x place and nothing past it; a critter's
 *                            card, and a card asked for whose critter is gone, leave the taps 1x (review 11-27).
 *   --selftest-card-golden   the whole fish card, toolbox and NEXT as drawn on a fixed tank, hashed: the 1.8's world and
 *                            the 10.1's and the Tab5's (other worlds pass at once). PT_VICON_HASHES=1 prints the hash. */
#include "../common/tank.h"
#include "../common/render.h"
#include "../common/advisor.h"
#include "../common/vicons.h"
#include "../common/gift.h"
#include "../common/link.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_ms(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6; }

static const struct { const char *name; const vicon_t *ic; uint32_t h1, h2; } VI[] = {
    { "hunger",   &vicon_hunger,   0xa1121a0du, 0x1cfd0469u }, { "energy",  &vicon_energy,  0xca01283du, 0xfca41cd1u },
    { "stress",   &vicon_stress,   0x18577295u, 0xc39f1612u }, { "trust",   &vicon_trust,   0x90cd7ffau, 0x81604a81u },
    { "shy",      &vicon_shy,      0xd383b8e4u, 0x7d4030ebu }, { "bold",    &vicon_bold,    0x82b124dau, 0xd32e3a87u },
    { "solo",     &vicon_solo,     0x54cca85bu, 0xd8983351u }, { "social",  &vicon_social,  0xb5f975fcu, 0xb608dd29u },
    { "cautious", &vicon_cautious, 0x924ad1d7u, 0x31604735u }, { "curious", &vicon_curious, 0x5891d02au, 0xa17afc6bu },
    { "unknown",  &vicon_unknown,  0xaffbc8cau, 0x41d66252u },   /* (11-27: the approved look, after the pellet, heart and fins) */
};
#define NVI ((int)(sizeof VI / sizeof VI[0]))

static uint32_t vi_hash(const vicon_t *ic, int s) {      /* FNV-1a over the pixels as drawn: rgb low, rgb high, alpha */
    const int n = vicon_side(ic, (float)s);
    uint16_t *rgb = malloc(sizeof *rgb * n * n); uint8_t *a = malloc((size_t)n * n);
    vicon_render(ic, (float)s, rgb, a);
    uint32_t h = 0x811c9dc5u;
    for (int i = 0; i < n * n; i++) {
        const uint16_t v = a[i] ? rgb[i] : 0;
        const uint8_t b[3] = { (uint8_t)(v & 255), (uint8_t)(v >> 8), a[i] };
        for (int k = 0; k < 3; k++) h = (h ^ b[k]) * 0x01000193u;
    }
    free(rgb); free(a);
    return h;
}

int vicon_selftest(void) {
    int fails = 0;
    const bool print = getenv("PT_VICON_HASHES") != NULL;
    for (int k = 0; k < NVI; k++) {
        const uint32_t h1 = vi_hash(VI[k].ic, 1), h2 = vi_hash(VI[k].ic, 2);
        if (print) printf("    { \"%s\", &vicon_%s, 0x%08xu, 0x%08xu },\n", VI[k].name, VI[k].name, h1, h2);
        else if (h1 != VI[k].h1 || h2 != VI[k].h2) {
            printf("FAIL: selftest-vicons: %s drew 0x%08x at 1x, 0x%08x at 2x (pinned 0x%08x, 0x%08x)\n", VI[k].name, h1, h2, VI[k].h1, VI[k].h2);
            fails++;
        }
        if (vicon_side(VI[k].ic, 1) != VI[k].ic->size || vicon_side(VI[k].ic, 2) != 2 * VI[k].ic->size) {
            printf("FAIL: selftest-vicons: %s is not %d px at 1x and twice that at 2x\n", VI[k].name, VI[k].ic->size); fails++; }
    }
    uint32_t wh; const int made = render_vicons_warm(&wh);
    if (print) { printf("    warm-up: %d bitmaps, RENDER_VICONS_HASH 0x%08xu\n", made, wh); return 0; }
    if (wh != RENDER_VICONS_HASH) { printf("FAIL: selftest-vicons: the warm-up's %d bitmaps hash 0x%08x, render.h pins 0x%08x\n", made, wh, (unsigned)RENDER_VICONS_HASH); fails++; }
    printf(fails ? "selftest-vicons: %d FAILED\n" : "selftest-vicons: PASS (%d icons, 1x and 2x; the warm-up as pinned)\n", fails ? fails : NVI);
    return fails ? 1 : 0;
}

int vicon_bench(void) {
    static tank_t t;
    uint16_t *fb = malloc(sizeof(uint16_t) * TANK_W * TANK_H), *scene = malloc(sizeof(uint16_t) * TANK_W * TANK_H);
    uint8_t *vig = malloc((size_t)TANK_W * TANK_H);
    uint16_t *card = malloc(sizeof(uint16_t) * RENDER_CARD_W * RENDER_CARD_H);
    uint32_t *dirty = malloc(sizeof(uint32_t) * RENDER_DIRTY_WORDS);
    if (!fb || !scene || !vig || !card || !dirty) return 1;
    tank_init(&t, 2026); tank_new_population(&t);
    while (t.n_fish < 4) { tank_make_fish(&t, t.n_fish, t.n_fish % 3, 0.5f, 0.5f, STAGE_ADULT); t.n_fish++; }
    tank_ensure_ids(&t);
    for (int i = 0; i < 120; i++) tank_tick(&t, 1.0f / 60.0f, advisor_rules);
    render_set_scene_cache(scene); render_set_vignette_cache(vig); render_set_card_cache(card); render_set_dirty_mask(dirty);
    const int modes = TANK_W >= 1280 ? 2 : 1, N = 120;
    printf("vicon-bench: %d x %d, %d frames a mode after a warm-up (host ms; the ratios carry to a board)\n", TANK_W, TANK_H, N);
    for (int m = 0; m < modes; m++) {
        render_card2x(m);
        render_tank(&t, fb, TANK_W); render_tank(&t, fb, TANK_W);
        double t0 = now_ms(); render_stats_card(&t, 0, fb, TANK_W); double first = now_ms() - t0;   /* the cache made (and the icons, once) */
        render_card2x(m); render_tank(&t, fb, TANK_W);
        t0 = now_ms(); render_stats_card(&t, 0, fb, TANK_W); double redraw = now_ms() - t0;         /* ... a later redraw (4x a second) */
        double blit = 0, frame = 0;
#ifdef TANK_P4
        double tiles = 0, turned = 0;
        static uint32_t prev[RENDER_TILES_Y][RENDER_TILES_X]; static uint8_t had[RENDER_TILES_Y][RENDER_TILES_X];
        memset(prev, 0, sizeof prev); memset(had, 0, sizeof had);
#endif
        for (int i = 0; i < 60; i++) { tank_tick(&t, 1.0f / 60.0f, advisor_rules); render_tank(&t, fb, TANK_W); render_stats_card(&t, 0, fb, TANK_W); }   /* (warm) */
        for (int i = 0; i < N; i++) {
            tank_tick(&t, 1.0f / 60.0f, advisor_rules);
            double f0 = now_ms(); render_tank(&t, fb, TANK_W);
#ifdef TANK_P4
            const render_overlay_t *o0 = render_overlay(); int before = 0;
            for (int y = 0; y < RENDER_TILES_Y; y++) for (int x = 0; x < RENDER_TILES_X; x++) before += o0->drawn[y][x];
#endif
            double b0 = now_ms(); render_stats_card(&t, 0, fb, TANK_W); double b1 = now_ms();
            blit += b1 - b0; frame += b1 - f0;
#ifdef TANK_P4
            const render_overlay_t *o = render_overlay(); int after = 0;
            for (int y = 0; y < RENDER_TILES_Y; y++) for (int x = 0; x < RENDER_TILES_X; x++) after += o->drawn[y][x];
            tiles += after - before;
            for (int y = 0; y < RENDER_TILES_Y; y++) for (int x = 0; x < RENDER_TILES_X; x++) {     /* the card's tiles whose drawing moved */
                if (o->drawn[y][x] && i && (!had[y][x] || prev[y][x] != o->sig[y][x])) turned++;
                had[y][x] = o->drawn[y][x]; prev[y][x] = o->sig[y][x];
            }
#endif
        }
        printf("  %s: card first %.3f ms, redraw %.3f ms, card per frame %.3f ms, whole frame %.3f ms", m ? "2x card" : "1x card",
               first, redraw, blit / N, frame / N);
#ifdef TANK_P4
        printf(", tiles marked %.0f of %d, of them changed from the frame before %.1f", tiles / N, RENDER_TILES_X * RENDER_TILES_Y, turned / (N - 1));
#endif
        printf("\n");
    }
    return 0;
}

static tank_t g_t; static gift_book_t g_gb;
static uint16_t *g_fb;
static void fixed_tank(void) {                      /* a fixed tank, its buffers as the boards' (no ticks: the same on every host) */
    static uint16_t *scene, *card; static uint8_t *vig; static uint32_t *dirty;
    if (!g_fb) {
        g_fb = malloc(sizeof(uint16_t) * TANK_W * TANK_H); scene = malloc(sizeof(uint16_t) * TANK_W * TANK_H);
        vig = malloc((size_t)TANK_W * TANK_H); card = malloc(sizeof(uint16_t) * RENDER_CARD_W * RENDER_CARD_H);
        dirty = malloc(sizeof(uint32_t) * RENDER_DIRTY_WORDS);
    }
    memset(&g_t, 0, sizeof g_t);
    tank_init(&g_t, 2026); tank_new_population(&g_t);
    while (g_t.n_fish < 4) { tank_make_fish(&g_t, g_t.n_fish, g_t.n_fish % 3, 0.5f, 0.5f, STAGE_ADULT); g_t.n_fish++; }
    tank_ensure_ids(&g_t);
    render_set_scene_cache(scene); render_set_vignette_cache(vig); render_set_card_cache(card); render_set_dirty_mask(dirty);
    memset(&g_gb, 0, sizeof g_gb); gift_attach(&g_t, &g_gb);
}

int vicon_selftest_taps(void) {
#ifndef TANK_P4
    printf("selftest-card2x-taps: PASS (a pocket world: the card is 1x)\n");
    return 0;
#else
    int fails = 0;
    const int HS = RENDER_CARD_HS;                                    /* (the card's scale in halves: 4 the Tab5's 2x, 3 the Waveshare 1.5x) */
#define SCX(v) (RENDER_CARD_X + (HS * ((v) - RENDER_CARD_X)) / 2)
#define SCY(v) (RENDER_CARD_Y + (HS * ((v) - RENDER_CARD_Y)) / 2)
    fixed_tank();
    g_t.sd_unlocks |= SD_ITEM_BREED;                                  /* (the BREEDING tool's tile too) */
    g_t.door_open[LINK_LEFT] = true; g_gb.door_peer[LINK_LEFT] = 0x49439648u; g_gb.door_badge[LINK_LEFT] = 1;   /* linked: GIVE's tile */
    render_card2x(1); render_tank(&g_t, g_fb, TANK_W); render_tank(&g_t, g_fb, TANK_W); render_stats_card(&g_t, 0, g_fb, TANK_W);
    const int tools[3] = { TOOL_SPONGE, TOOL_SCISSORS, TOOL_BREED };
    for (int k = 0; k < 3; k++) {
        int x, y, w, h;
        if (!render_tool_tile(&g_t, 0, tools[k], &x, &y, &w, &h)) { printf("FAIL: selftest-card2x-taps: tool %d has no tile\n", tools[k]); fails++; continue; }
        if (render_tools_hit(&g_t, 0, x + w / 2.0f, y + h / 2.0f) != tools[k]) { printf("FAIL: selftest-card2x-taps: tool %d's 2x tile does not answer\n", tools[k]); fails++; }
        if (w < HS * 51 / 2) { printf("FAIL: selftest-card2x-taps: tool %d's tile is %d px wide, not the card's scale\n", tools[k], w); fails++; }
    }
    { int x, y, w, h;
      if (!render_tool_tile(&g_t, 0, RENDER_TOOLS_GIVE, &x, &y, &w, &h)) { printf("FAIL: selftest-card2x-taps: a linked tank shows no GIVE tile\n"); fails++; }
      else if (!render_give_hit(&g_t, 0, x + w / 2.0f, y + h / 2.0f) || render_tools_hit(&g_t, 0, x + w / 2.0f, y + h / 2.0f) >= 0) {
          printf("FAIL: selftest-card2x-taps: GIVE's 2x tile does not answer as GIVE\n"); fails++; } }
    const float nx = SCX(RENDER_NEXT_X) + HS * RENDER_NEXT_W / 4, ny = SCY(RENDER_NEXT_Y) + HS * RENDER_NEXT_H / 4;   /* (NEXT's middle as drawn) */
    if (!render_next_hit(nx, ny)) { printf("FAIL: selftest-card2x-taps: NEXT does not answer at its 2x middle\n"); fails++; }
    if (!RENDER_CARD_HIT(RENDER_CARD_X + HS * RENDER_CARD_W / 4, SCY(RENDER_CARD_Y + RENDER_CARD_H) - 10)) { printf("FAIL: selftest-card2x-taps: the bigger card's MORE does not answer\n"); fails++; }
    if (RENDER_CARD_HIT(SCX(RENDER_CARD_X + RENDER_CARD_W + RENDER_CARD_HIT_SIDE) + 4, RENDER_CARD_Y + RENDER_CARD_H) || render_next_hit(nx + HS * RENDER_NEXT_W / 2, ny)) {
        printf("FAIL: selftest-card2x-taps: a tap past the 2x card answered\n"); fails++; }
    /* a critter's card asked for when its critter is not in the tank (render_stats_card returns early): taps are 1x again */
    render_stats_card(&g_t, RENDER_CARD_SNAIL, g_fb, TANK_W);
    if (RENDER_CARD_HIT(RENDER_CARD_X + RENDER_CARD_W + 20, SCY(RENDER_CARD_Y + RENDER_CARD_H) - 10)) { printf("FAIL: selftest-card2x-taps: after a card whose critter is gone the taps still map to the bigger card\n"); fails++; }
    g_t.sd_unlocks |= SD_ITEM_SNAIL; tank_snail_place(&g_t);          /* ... and a critter's card that is drawn: 1x */
    render_stats_card(&g_t, 0, g_fb, TANK_W); render_stats_card(&g_t, RENDER_CARD_SNAIL, g_fb, TANK_W);
    if (RENDER_CARD_HIT(RENDER_CARD_X + RENDER_CARD_W + 20, SCY(RENDER_CARD_Y + RENDER_CARD_H) - 10)) { printf("FAIL: selftest-card2x-taps: after the snail's card the taps still map to the bigger card\n"); fails++; }
    /* the 2x choice changes and nothing else (the same fish, the same moment): the cache is redrawn for the new scale -
       its icons queued for 2x (re-check 11-28: without the scale in the redraw test this stayed a 1x cache under a 2x card) */
    render_card2x(0); render_tank(&g_t, g_fb, TANK_W); render_stats_card(&g_t, 0, g_fb, TANK_W);
    const int q1 = render_card2x_queued(), d1 = render_card_drawn_scale();
    render_card2x_keep(1); render_stats_card(&g_t, 0, g_fb, TANK_W);
    const int q2 = render_card2x_queued(), d2 = render_card_drawn_scale();
    if (d1 != 1 || d2 != (HS == 4 ? 2 : 3)) { printf("FAIL: selftest-card2x-taps: the bigger card turned on for the same card: the cache drawn for %d then %d (want 1, then %d)\n", d1, d2, HS == 4 ? 2 : 3); fails++; }
    if (HS == 4 && (q1 != 0 || q2 < 11)) { printf("FAIL: selftest-card2x-taps: the 2x choice changed on the same card: %d icons queued at 1x, %d at 2x (want 0, 11 or more)\n", q1, q2); fails++; }
    render_card2x_keep(0); render_stats_card(&g_t, 0, g_fb, TANK_W);
    if (render_card2x_queued() != 0 || render_card_drawn_scale() != 1) { printf("FAIL: selftest-card2x-taps: back to 1x on the same card, the cache was not redrawn at 1x\n"); fails++; }
    render_card2x(0); render_tank(&g_t, g_fb, TANK_W); render_stats_card(&g_t, 0, g_fb, TANK_W);   /* the control: the 1x card */
    if (!RENDER_CARD_HIT(RENDER_CARD_X + RENDER_CARD_W / 2, RENDER_CARD_Y + RENDER_CARD_H / 2) || render_next_hit(nx, ny + 2 * RENDER_NEXT_H)) {
        printf("FAIL: selftest-card2x-taps: with the 2x card off the taps are not the 1x card's\n"); fails++; }
    render_card2x(1);
    gift_attach(&g_t, NULL);
#undef SCX
#undef SCY
    printf(fails ? "selftest-card2x-taps: %d FAILED\n" : "selftest-card2x-taps: PASS (%d failures: tools, GIVE, NEXT, MORE, past the card, critter cards, the scale changed on one card, the 1x control)\n", fails);
    return fails ? 1 : 0;
#endif
}

/* THE CARD'S GOLDEN PICTURE: the card, NEXT and the toolbox on the fixed tank, hashed over their box (the 2x box on the
   big screens) - the 1.8's world (448 x 368) and the 10.1's (1280 x 800); other worlds pass at once */
#if TANK_W == 448 && TANK_H == 368 && !defined(TANK_P4)
#define CARD_GOLDEN 0xc5bd6960u   /* (11-27: the wired card, every trait lit, the fixed tank) */
#elif defined(TANK_P4) && TANK_W == 1280 && TANK_H == 800
#define CARD_GOLDEN 0x8d3e9badu   /* (11-29: the 1.5x card, its toolbox two a row under it - Strato's yes) */
#elif defined(TANK_P4_LCD7)
#define CARD_GOLDEN 0x0b9ce47eu   /* (the 7 inch: the Tab5's 720-tall world with the Waveshare 1.5x card - built only as fishsim-lcd7) */
#elif defined(TANK_P4) && TANK_W == 1280 && TANK_H == 720
#define CARD_GOLDEN 0x8fb63307u   /* (the Tab5: the tighter glass, the 2x toolbox ends at y 692 of 720) */
#endif
int vicon_selftest_golden(void) {
#ifndef CARD_GOLDEN
    printf("selftest-card-golden: PASS (no golden for this world: the 1.8's, the 10.1's and the Tab5's hold one)\n");
    return 0;
#else
    fixed_tank();
    const char *shot = getenv("PT_VICON_SHOT");                       /* (a picture, not the golden: a fish behind each toolbox place) */
    render_card2x(shot && getenv("PT_CARD2X") && *getenv("PT_CARD2X") == '0' ? 0 : 1);
    g_t.fish[0].ms_bits |= MS_FIRST_DART | MS_FIRST_FOLLOW | MS_FIRST_BUBBLES;   /* every trait's poles lit */
    if (shot) {
        int bx, by, bw, bh; render_tool_tile(&g_t, 0, -1, &bx, &by, &bw, &bh);   /* (no card drawn yet: the 1x box) */
        g_t.fish[1].x = bx + bw / 2; g_t.fish[1].y = by + bh / 2;                                           /* under the 1x toolbox */
        g_t.fish[2].x = RENDER_CARD_X + 2 * (bx - RENDER_CARD_X) + bw; g_t.fish[2].y = RENDER_CARD_Y + 2 * (by - RENDER_CARD_Y) + bh;   /* under the 2x one */
        g_t.fish[3].x = RENDER_CARD_X + 2 * (RENDER_CARD_X + RENDER_CARD_W + 10) - RENDER_CARD_X; g_t.fish[3].y = RENDER_CARD_Y + 30;   /* under NEXT (2x) */
    }
    render_tank(&g_t, g_fb, TANK_W); render_tank(&g_t, g_fb, TANK_W); render_stats_card(&g_t, 0, g_fb, TANK_W);
    int x, y, w, h; render_tool_tile(&g_t, 0, -1, &x, &y, &w, &h);
    const int hs = RENDER_CARD_HS;                                    /* (the card's scale in halves) */
    const int nr = RENDER_CARD_X + (hs * (RENDER_NEXT_X + RENDER_NEXT_W - RENDER_CARD_X)) / 2, cb = RENDER_CARD_Y + (hs * RENDER_CARD_H) / 2;
    const int x1 = x + w > nr ? x + w : nr, y1 = y + h > cb ? y + h : cb;   /* the card, NEXT and the toolbox */
    uint32_t hsh = 0x811c9dc5u;
    for (int j = RENDER_CARD_Y; j < y1 && j < TANK_H; j++)
        for (int i = RENDER_CARD_X; i < x1 && i < TANK_W; i++) { const uint16_t v = g_fb[j * TANK_W + i]; hsh = (hsh ^ (v & 255)) * 0x01000193u; hsh = (hsh ^ (v >> 8)) * 0x01000193u; }
    gift_attach(&g_t, NULL);
    if (shot) {
        FILE *f = fopen(shot, "wb"); if (!f) return 1;
        fprintf(f, "P6\n%d %d\n255\n", TANK_W, TANK_H);
        for (int i = 0; i < TANK_W * TANK_H; i++) { const uint16_t v = g_fb[i]; fputc((v >> 11) << 3, f); fputc(((v >> 5) & 63) << 2, f); fputc((v & 31) << 3, f); }
        fclose(f); printf("selftest-card-golden: wrote %s\n", shot); return 0;
    }
    if (getenv("PT_VICON_HASHES")) { printf("    CARD_GOLDEN 0x%08xu (%d x %d from %d, %d)\n", hsh, x1 - RENDER_CARD_X, y1 - RENDER_CARD_Y, RENDER_CARD_X, RENDER_CARD_Y); return 0; }
    if (hsh != CARD_GOLDEN) { printf("FAIL: selftest-card-golden: the card drew 0x%08x, the golden is 0x%08x (a change on purpose: PT_VICON_HASHES=1, look at it, paste)\n", hsh, CARD_GOLDEN); return 1; }
    printf("selftest-card-golden: PASS (the whole card as pinned)\n");
    return 0;
#endif
}

/* --selftest-card-cover (0.4.4 audit r1, TP): every glass pixel of the bigger card's drawn pieces - which hit answers there, in the
   touch port's order (GIVE, a tool, NEXT, the card): a piece answering as another, or nothing where it is drawn, FAILS. Where the
   toolbox's slop ends is printed; with AUDIT044_FINDINGS=1 it FAILS while TP-1 stands (the bottom tool answers far below its box on
   the big screens: the pocket boards' bezel rule) - TP-1's fix: no tool more than 12 px below the drawn box on TANK_P4 */
int tp_card_cover(void) {
#ifndef TANK_P4
    printf("selftest-card-cover: the big screens' card only - nothing to do in a pocket world\n"); return 0;
#else
    int bad = 0;
    fixed_tank();
    g_t.sd_unlocks |= SD_ITEM_BREED;
    for (int linked = 0; linked < 2; linked++) {
        g_t.door_open[LINK_LEFT] = linked; g_gb.door_peer[LINK_LEFT] = linked ? 0x49439648u : 0; g_gb.door_badge[LINK_LEFT] = linked;
        render_card2x(1); render_tank(&g_t, g_fb, TANK_W); render_tank(&g_t, g_fb, TANK_W); render_stats_card(&g_t, 0, g_fb, TANK_W);
        const int HS = RENDER_CARD_HS;
        const int tools[4] = { TOOL_SPONGE, TOOL_SCISSORS, TOOL_BREED, RENDER_TOOLS_GIVE };
        int miss[5] = {0}, wrong[5] = {0}, tot[5] = {0};
        for (int k = 0; k < 4; k++) {
            int x, y, w, h; if (!render_tool_tile(&g_t, 0, tools[k], &x, &y, &w, &h)) continue;
            for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) {
                tot[k]++;
                const bool gh = render_give_hit(&g_t, 0, i, j); const int th = render_tools_hit(&g_t, 0, i, j);
                const int got = gh ? RENDER_TOOLS_GIVE : th;
                if (got < 0 && !gh) miss[k]++; else if (got != tools[k]) wrong[k]++;
            }
        }
        /* NEXT drawn box (as the golden computes it) */
        const int nx0 = RENDER_CARD_X + (HS * (RENDER_NEXT_X - RENDER_CARD_X)) / 2, ny0 = RENDER_CARD_Y + (HS * (RENDER_NEXT_Y - RENDER_CARD_Y)) / 2;
        const int nx1 = RENDER_CARD_X + (HS * (RENDER_NEXT_X + RENDER_NEXT_W - RENDER_CARD_X)) / 2, ny1 = RENDER_CARD_Y + (HS * (RENDER_NEXT_Y + RENDER_NEXT_H - RENDER_CARD_Y)) / 2;
        for (int j = ny0; j < ny1; j++) for (int i = nx0; i < nx1; i++) { tot[4]++;
            if (render_give_hit(&g_t, 0, i, j) || render_tools_hit(&g_t, 0, i, j) >= 0) wrong[4]++; else if (!render_next_hit(i, j)) miss[4]++; }
        /* the card's drawn box: no tool / GIVE / NEXT inside it */
        int cw = 0, cm = 0;
        const int cx1 = RENDER_CARD_X + (HS * RENDER_CARD_W) / 2, cy1 = RENDER_CARD_Y + (HS * RENDER_CARD_H) / 2;
        for (int j = RENDER_CARD_Y; j < cy1; j++) for (int i = RENDER_CARD_X; i < cx1; i++) {
            if (render_give_hit(&g_t, 0, i, j) || render_tools_hit(&g_t, 0, i, j) >= 0 || render_next_hit(i, j)) cw++;
            else if (!RENDER_CARD_HIT(i, j)) cm++; }
        printf("tp-card-cover (HS %d, %s): tiles s/sc/br/give miss %d/%d/%d/%d wrong %d/%d/%d/%d of %d/%d/%d/%d; NEXT miss %d wrong %d of %d; card taken by another %d, miss %d\n",
               HS, linked ? "linked" : "alone", miss[0], miss[1], miss[2], miss[3], wrong[0], wrong[1], wrong[2], wrong[3], tot[0], tot[1], tot[2], tot[3], miss[4], wrong[4], tot[4], cw, cm);
        for (int k = 0; k < 5; k++) bad += miss[k] + wrong[k];
        bad += cw + cm;
        /* where the slop ends: the lowest glass row that still answers as the bottom tool, and the right-most column */
        int lowy = -1, farx = -1;
        for (int j = 0; j < TANK_H; j++) for (int i = 0; i < TANK_W; i += 2) if (render_tools_hit(&g_t, 0, i, j) >= 0 || render_give_hit(&g_t, 0, i, j)) { if (j > lowy) lowy = j; if (i > farx) farx = i; }
        printf("tp-card-cover: the toolbox answers down to glass y %d (of %d) and out to x %d\n", lowy, TANK_H, farx);
    }
    g_t.door_open[LINK_LEFT] = false; g_gb.door_peer[LINK_LEFT] = 0; g_gb.door_badge[LINK_LEFT] = 0;
    g_t.sd_unlocks &= ~SD_ITEM_BREED;                                 /* the plain tank: two tools */
    for (int sc = 0; sc < 2; sc++) {
        render_card2x(sc); render_tank(&g_t, g_fb, TANK_W); render_stats_card(&g_t, 0, g_fb, TANK_W);
        int x, y, w, h; render_tool_tile(&g_t, 0, -1, &x, &y, &w, &h);
        int lowy = -1, x0 = TANK_W, x1 = -1; long area = 0, below = 0;
        for (int j = 0; j < TANK_H; j++) for (int i = 0; i < TANK_W; i++) if (render_tools_hit(&g_t, 0, i, j) >= 0) { area++; if (j >= y + h) below++; if (j > lowy) lowy = j; if (i < x0) x0 = i; if (i > x1) x1 = i; }
        printf("tp-card-cover: two tools, card %s: the box drawn %d,%d %dx%d (to y %d); taps answer as a tool over x %d..%d down to y %d - %ld px, %ld of them below the drawn box\n",
               sc ? "bigger" : "1x (0.4.3's)", x, y, w, h, y + h, x0, x1, lowy, area, below);
        if (sc && lowy > y + h + 12 && getenv("AUDIT044_FINDINGS")) { printf("FAIL: card-cover: FINDING TP-1: the bigger card's toolbox answers down to y %d, %d px below its drawn box (want 12 at most)\n", lowy, lowy - (y + h)); bad++; }
    }
    render_card2x(1);
    gift_attach(&g_t, NULL);
    printf("selftest-card-cover: %s\n", bad ? "FAIL" : "PASS");
    return bad ? 1 : 0;
#endif
}
