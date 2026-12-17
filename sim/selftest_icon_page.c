/* --selftest-icon-page (0.4.5, THE POCKET BOARDS' PAGE ICONS, off by default: make POCKET_ICONS_PAGED=1, tankcore's
 * PT_POCKET_ICONS_PAGED; common/icons_pz.c): the page icons start packed (drawn as nothing); the first page icon a blit draws
 * unpacks the set before its first pixel, so that very frame is icons.c's frame; every one of the 66 icons is icons.c's
 * pixels; the set is given back ~10 s after the last page icon was drawn and unpacked again whole; a refused buffer draws the
 * page icons as nothing (the tank's own icons as ever), does not crash, is not asked again within a second and is asked again by
 * the page's own draws after it (the tank is not drawn while a page is up). The clock is a monotonic one, not the tank's.
 * PT_ICONPAGE_CONTROL=1 corrupts one byte after the check: the test must FAIL (make check runs it, paged builds only). */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "icons.h"
#ifdef PT_POCKET_ICONS_PAGED
static const icon_t *const *live_all(void) { return icons_all; }   /* (the build's own table, taken before the renames below) */
#include "icons_ref_names.h"
#include "../common/icons.c"                                        /* (the reference: icons.c as it is, under ref_ names) */
uint32_t render_icons_test_draw(const icon_t *const *ics, int n);
void icons_pg_tick(void);
void icons_pg_test_clock(double now);
size_t icons_pg_held(void);
void icons_pg_test(int fault, unsigned *loads, unsigned *frees, unsigned *refusals);
bool icons_pg_is_page(const icon_t *ic);
static double now_ms(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6; }
static int same_pixels(const icon_t *a, const icon_t *b) {
    if (a->w != b->w || a->h != b->h || a->bits != b->bits) return 0;
    for (int k = 0; k < a->w * a->h; k++) {
        uint16_t ca, cb; uint8_t aa, ab; icon_at(a, k, &ca, &aa); icon_at(b, k, &cb, &ab);
        if (aa != ab || (aa && ca != cb)) return 0;
    }
    return 1;
}
static int pages_clear(const icon_t *const *P) {
    for (int n = 0; n < ICONS_N; n++) if (icons_pg_is_page(P[n]))
        for (int k = 0; k < P[n]->w * P[n]->h; k++) { uint16_t c; uint8_t a; icon_at(P[n], k, &c, &a); if (a) return 0; }
    return 1;
}
int selftest_icon_page(void) {
    int fails = 0, pages = 0;
    const bool control = getenv("PT_ICONPAGE_CONTROL") != NULL;
    const icon_t *const *P = live_all(), *const *R = ref_icons_all;
    static const uint16_t zc[64 * 64]; static const uint8_t za[64 * 64];
    static icon_t blank[ICONS_N]; static const icon_t *F[ICONS_N];
    for (int n = 0; n < ICONS_N; n++) {   /* what a refused buffer must draw: the tank's icons as ever, each page icon as nothing */
        if (icons_pg_is_page(P[n])) { blank[n] = (icon_t){ R[n]->w, R[n]->h, 0, zc, za, 0 }; F[n] = &blank[n]; pages++; } else F[n] = R[n];
    }
    double clk = 100.0; unsigned loads, frees, refusals;
    icons_pg_test_clock(clk); icons_pg_tick(); icons_pg_test(control ? 4 : 0, NULL, NULL, NULL);
    const uint32_t ref = render_icons_test_draw(R, ICONS_N), failed = render_icons_test_draw(F, ICONS_N);
    if (ref == failed) { printf("selftest-icon-page: FAIL - the frames cannot tell a page icon missing (the test would prove nothing)\n"); return 1; }
    if (icons_pg_held() || !pages_clear(P)) { printf("selftest-icon-page: FAIL - the page icons were unpacked before any page drew one\n"); fails++; }
    /* a page's first frame: unpacked inside it, before the first page icon's first pixel */
    const double t0 = now_ms(); const uint32_t first = render_icons_test_draw(P, ICONS_N); const double t1 = now_ms();
    const uint32_t again = render_icons_test_draw(P, ICONS_N); const double t2 = now_ms();
    const double unpack_ms = (t1 - t0) - (t2 - t1);
    if (first != ref || again != ref) { printf("selftest-icon-page: FAIL - the first frame 0x%08x / the next 0x%08x, icons.c's 0x%08x\n", (unsigned)first, (unsigned)again, (unsigned)ref); fails++; }
    for (int n = 0; n < ICONS_N; n++) if (!same_pixels(P[n], R[n])) { printf("selftest-icon-page: FAIL - icon %d (%dx%d) differs from icons.c\n", n, R[n]->w, R[n]->h); fails++; }
    const size_t held = icons_pg_held();
    if (control) { printf("selftest-icon-page: %s (the control: one byte wrong after the check)\n", fails ? "FAIL" : "PASS"); return fails ? 1 : 0; }
    /* kept while drawn, given back 10 s after the last draw, unpacked again whole */
    clk += 6; icons_pg_test_clock(clk); icons_pg_tick(); render_icons_test_draw(P, ICONS_N);
    clk += 6; icons_pg_test_clock(clk); icons_pg_tick();
    if (!icons_pg_held()) { printf("selftest-icon-page: FAIL - given back 6 s after a draw\n"); fails++; }
    clk += 10.5; icons_pg_test_clock(clk); icons_pg_tick();
    if (icons_pg_held() || !pages_clear(P)) { printf("selftest-icon-page: FAIL - not given back 10.5 s after the last draw\n"); fails++; }
    if (render_icons_test_draw(F, ICONS_N) != failed) { printf("selftest-icon-page: FAIL - the reference blank frame moved\n"); fails++; }
    if (render_icons_test_draw(P, ICONS_N) != ref) { printf("selftest-icon-page: FAIL - unpacked again, not icons.c's frame\n"); fails++; }
    icons_pg_test(-1, &loads, &frees, NULL);
    if (loads != 2 || frees != 1) { printf("selftest-icon-page: FAIL - %u unpacks and %u give-backs (want 2 and 1)\n", loads, frees); fails++; }
    /* a refused buffer: the page icons as nothing, no crash, not asked again within a second, whole once it is given */
    clk += 11; icons_pg_test_clock(clk); icons_pg_tick(); icons_pg_test(1, NULL, NULL, NULL);
    if (render_icons_test_draw(P, ICONS_N) != failed) { printf("selftest-icon-page: FAIL - a refused buffer drew more than the tank's icons\n"); fails++; }
    icons_pg_test(-1, NULL, NULL, &refusals);
    render_icons_test_draw(P, ICONS_N); render_icons_test_draw(P, ICONS_N);
    unsigned r2; icons_pg_test(0, NULL, NULL, &r2);
    if (refusals != 1 || r2 != 1) { printf("selftest-icon-page: FAIL - refusals %u then %u (asked again inside a second)\n", refusals, r2); fails++; }
    if (render_icons_test_draw(P, ICONS_N) != failed) { printf("selftest-icon-page: FAIL - unpacked inside the second after a refusal\n"); fails++; }
    clk += 1.5; icons_pg_test_clock(clk);   /* (no tick: a page is up and the tank is not drawn - the page's own draws ask again) */
    if (render_icons_test_draw(P, ICONS_N) != ref) { printf("selftest-icon-page: FAIL - not asked again by the page itself a second later\n"); fails++; }
    icons_pg_test(-1, &loads, &frees, &refusals);
    icons_pg_test_clock(-1);
    printf("selftest-icon-page: %s (%d page icons, %zu bytes held while a page is up, unpacked in %.2f ms on this machine inside the page's "
           "first frame, frame 0x%08x as icons.c's; given back after 10 s and unpacked again; a refused buffer draws them as nothing; %u unpacks, %u give-backs, %u refusals)\n",
           fails ? "FAIL" : "PASS", pages, held, unpack_ms, (unsigned)ref, loads, frees, refusals);
    return fails ? 1 : 0;
}
#else
int selftest_icon_page(void) { printf("selftest-icon-page: only in a paged pocket build (make POCKET_ICONS_PAGED=1)\n"); return 0; }
#endif
