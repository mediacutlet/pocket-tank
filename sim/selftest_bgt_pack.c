/* --selftest-bgt-pack (0.4.5, THE APP'S ROOM, docs app-space-0.4.5.md move 1): the big screens' background pictures, packed
 * (common/bg_thumbs_big_z.inc) and unpacked once into PSRAM (render_big.c render_bgt_warm), are the tables of
 * bg_thumbs_big.inc byte for byte, all eleven, and the shop draws the same pixels from them; a refused allocation and a
 * damaged stream each leave the pictures out - nothing drawn, no crash, not tried again - and the next good unpack is whole.
 * The P4 and Tab5 worlds only (the pocket boards draw their 32 px icons). */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "render.h"
#if defined(TANK_P4) && (!defined(PT_BGT_PACKED) || PT_BGT_PACKED)   /* (built with -DPT_BGT_PACKED=0: the tables whole, nothing to test) */
#include "bg_thumbs_big.inc"   /* (the reference: the tables as they were) */
bool render_bgt_test_parts(int bg, const uint16_t **pal, const uint8_t **big, const uint16_t **small);
void render_bgt_test_reset(int fault);
void render_bgt_test_fault(int fault);
uint32_t render_bgt_test_draw(const uint16_t *const pal[], const uint8_t *const big[], const uint16_t *const small[]);
#define N ((int)(sizeof BGT / sizeof BGT[0]))
static double now_ms(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6; }
int selftest_bgt_pack(void) {
    int fails = 0;
    const uint16_t *rp[N]; const uint8_t *rb[N]; const uint16_t *rs[N];
    for (int i = 0; i < N; i++) { rp[i] = BGT[i].pal; rb[i] = BGT[i].big; rs[i] = BGT[i].small; }
    /* a blank: every unpack refused, the frame as cleared */
    render_bgt_test_reset(1);
    uint32_t h = 1;
    if (render_bgt_warm(&h) || h) { printf("selftest-bgt-pack: FAIL - a refused allocation reported a picture (0x%08x)\n", (unsigned)h); fails++; }
    const uint32_t blank_after_refuse = render_bgt_test_draw(NULL, NULL, NULL);
    /* the good unpack */
    render_bgt_test_reset(0);
    const double t0 = now_ms(); const bool ok = render_bgt_warm(&h); const double ms = now_ms() - t0;
    if (!ok) { printf("selftest-bgt-pack: FAIL - the stream did not unpack to its hash (0x%08x)\n", (unsigned)h); return 1; }
    for (int bg = 0; bg < N; bg++) {
        const uint16_t *p, *s; const uint8_t *b;
        if (!render_bgt_test_parts(bg, &p, &b, &s)) { printf("selftest-bgt-pack: FAIL - picture %d missing\n", bg); fails++; continue; }
        if (memcmp(p, BGT[bg].pal, 256 * 2) || memcmp(b, BGT[bg].big, BGT_BIG_W * BGT_BIG_H) || memcmp(s, BGT[bg].small, BGT_SMALL_W * BGT_SMALL_H * 2)) {
            printf("selftest-bgt-pack: FAIL - picture %d differs from bg_thumbs_big.inc\n", bg); fails++;
        }
    }
    const uint32_t packed = render_bgt_test_draw(NULL, NULL, NULL), ref = render_bgt_test_draw(rp, rb, rs);
    if (packed != ref) { printf("selftest-bgt-pack: FAIL - the shop's pixels differ (0x%08x against the tables' 0x%08x)\n", (unsigned)packed, (unsigned)ref); fails++; }
    if (packed == blank_after_refuse) { printf("selftest-bgt-pack: FAIL - the pictures drew nothing (the test would prove nothing)\n"); fails++; }
    /* faults: each leaves the pictures out, draws nothing, and is not tried again by a draw */
    for (int f = 1; f <= 2; f++) {
        render_bgt_test_reset(f);
        if (render_bgt_warm(&h)) { printf("selftest-bgt-pack: FAIL - fault %d reported the pictures whole\n", f); fails++; }
        if (render_bgt_test_draw(NULL, NULL, NULL) != blank_after_refuse) { printf("selftest-bgt-pack: FAIL - fault %d drew something\n", f); fails++; }
    }
    /* no retry inside a frame: after a failure, with the fault gone, a draw still draws nothing (the boot's answer stands) */
    render_bgt_test_reset(1); render_bgt_warm(NULL); render_bgt_test_fault(0);
    if (render_bgt_test_draw(NULL, NULL, NULL) != blank_after_refuse) { printf("selftest-bgt-pack: FAIL - a draw unpacked again after a failure (mid-frame)\n"); fails++; }
    render_bgt_test_reset(0); render_bgt_warm(NULL);   /* (whole again for whatever runs next) */
    if (render_bgt_test_draw(NULL, NULL, NULL) != ref) { printf("selftest-bgt-pack: FAIL - the unpack after a failure is not whole\n"); fails++; }
    printf("selftest-bgt-pack: %s (%d pictures, %d bytes unpacked in %.1f ms on this machine, pixels 0x%08x as the tables'; refused PSRAM and a damaged stream: no pictures, no crash, no retry in a frame)\n",
           fails ? "FAIL" : "PASS", N, N * (256 * 2 + BGT_BIG_W * BGT_BIG_H + BGT_SMALL_W * BGT_SMALL_H * 2), ms, (unsigned)ref);
    return fails ? 1 : 0;
}
#else
int selftest_bgt_pack(void) { printf("selftest-bgt-pack: the big screens' worlds with the pictures packed only (P4=1 / TAB5=1, PT_BGT_PACKED not 0)\n"); return 0; }
#endif
