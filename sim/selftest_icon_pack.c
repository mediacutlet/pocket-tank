/* --selftest-icon-pack (0.4.5, THE APP'S ROOM, docs app-space-0.4.5.md move 8): the big screens' icons, packed
 * (common/icons_z.c, tools/icons_z.py) and unpacked once into their PSRAM pool (icons_unpack), are icons.c's pixels exactly:
 * all 66, every pixel's colour and alpha, and the renderer's own blit draws the same frame from them. A damaged stream and a
 * wrong byte each leave every packed icon transparent (drawn as nothing, no crash; the plain ones as ever) and are not tried again; a good unpack after
 * that is whole. PT_ICONPACK_CONTROL=1 corrupts one byte AFTER the hash check: the test must FAIL (make check runs it).
 * The big screens' worlds only (P4=1, TAB5=1: they are built with icons_z.c; the pocket worlds keep icons.c). */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "icons.h"
#if defined(TANK_P4)
static const icon_t *const *packed_all(void) { return icons_all; }   /* (the packed table, taken before the renames below) */
#include "icons_ref_names.h"
#include "../common/icons.c"                                          /* (the reference: icons.c as it is, under ref_ names) */
bool icons_unpack(void);
void icons_test_reset(int fault);
bool icons_test_packed(const icon_t *ic);
uint32_t render_icons_test_draw(const icon_t *const *ics, int n);
static double now_ms(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6; }
static int same_pixels(const icon_t *a, const icon_t *b) {
    if (a->w != b->w || a->h != b->h || a->bits != b->bits) return 0;
    for (int k = 0; k < a->w * a->h; k++) {
        uint16_t ca, cb; uint8_t aa, ab; icon_at(a, k, &ca, &aa); icon_at(b, k, &cb, &ab);
        if (aa != ab || (aa && ca != cb)) return 0;
    }
    return 1;
}
static int packed_clear(const icon_t *const *ics) {   /* every packed icon transparent (the plain ones are not the pool's) */
    for (int n = 0; n < ICONS_N; n++) if (icons_test_packed(ics[n]))
        for (int k = 0; k < ics[n]->w * ics[n]->h; k++) { uint16_t c; uint8_t a; icon_at(ics[n], k, &c, &a); if (a) return 0; }
    return 1;
}
/* what a failed unpack must draw: the plain icons as icons.c's, each packed one as nothing (a blank of its size) */
static uint32_t failed_frame(const icon_t *const *P, const icon_t *const *R, int *packed) {
    static const uint16_t zc[64 * 64]; static const uint8_t za[64 * 64];
    static icon_t blank[ICONS_N]; static const icon_t *L[ICONS_N];
    *packed = 0;
    for (int n = 0; n < ICONS_N; n++) {
        if (icons_test_packed(P[n])) { blank[n] = (icon_t){ R[n]->w, R[n]->h, 0, zc, za, 0 }; L[n] = &blank[n]; (*packed)++; }
        else L[n] = R[n];
    }
    return render_icons_test_draw(L, ICONS_N);
}
int selftest_icon_pack(void) {
    int fails = 0, px = 0;
    const bool control = getenv("PT_ICONPACK_CONTROL") != NULL;
    const icon_t *const *P = packed_all(), *const *R = ref_icons_all;
    const uint32_t blank = render_icons_test_draw(NULL, 0);
    int packed = 0; const uint32_t failed = failed_frame(P, R, &packed);
    icons_test_reset(control ? 4 : 0);
    const double t0 = now_ms(); const bool ok = icons_unpack(); const double ms = now_ms() - t0;
    if (!ok) { printf("selftest-icon-pack: FAIL - the stream did not unpack to its hash\n"); return 1; }
    for (int n = 0; n < ICONS_N; n++) {
        px += R[n]->w * R[n]->h;
        if (!same_pixels(P[n], R[n])) { printf("selftest-icon-pack: FAIL - icon %d (%dx%d) differs from icons.c\n", n, R[n]->w, R[n]->h); fails++; }
    }
    const uint32_t drawn = render_icons_test_draw(P, ICONS_N), ref = render_icons_test_draw(R, ICONS_N);
    if (drawn != ref) { printf("selftest-icon-pack: FAIL - the blit draws 0x%08x, icons.c's tables 0x%08x\n", (unsigned)drawn, (unsigned)ref); fails++; }
    if (ref == blank || failed == ref) { printf("selftest-icon-pack: FAIL - the frames cannot tell a failure apart (the test would prove nothing)\n"); fails++; }
    if (control) { printf("selftest-icon-pack: %s (the control: one byte wrong after the check)\n", fails ? "FAIL" : "PASS"); return fails ? 1 : 0; }
    for (int f = 2; f <= 3; f++) {   /* a damaged stream; a wrong byte the hash catches */
        icons_test_reset(f);
        if (icons_unpack()) { printf("selftest-icon-pack: FAIL - fault %d reported the icons whole\n", f); fails++; }
        if (!packed_clear(P)) { printf("selftest-icon-pack: FAIL - fault %d left a packed icon visible\n", f); fails++; }
        if (render_icons_test_draw(P, ICONS_N) != failed) { printf("selftest-icon-pack: FAIL - fault %d drew more than the plain icons\n", f); fails++; }
        if (icons_unpack()) { printf("selftest-icon-pack: FAIL - fault %d was tried again\n", f); fails++; }   /* (state kept: no retry) */
    }
    icons_test_reset(0);
    if (!icons_unpack() || render_icons_test_draw(P, ICONS_N) != ref) { printf("selftest-icon-pack: FAIL - the unpack after a failure is not whole\n"); fails++; }
    printf("selftest-icon-pack: %s (%d icons, %d packed, %d pixels as icons.c's, unpacked in %.1f ms on this machine, frame 0x%08x; a damaged stream and a wrong byte: the packed icons drawn as nothing, no crash, no retry)\n",
           fails ? "FAIL" : "PASS", ICONS_N, packed, px, ms, (unsigned)ref);
    return fails ? 1 : 0;
}
#else
int selftest_icon_pack(void) { printf("selftest-icon-pack: the big screens' worlds only (P4=1, TAB5=1)\n"); return 0; }
#endif
