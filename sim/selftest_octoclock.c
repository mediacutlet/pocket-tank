#define _DEFAULT_SOURCE
/* selftest_octoclock.c - --selftest-octo-clock (0.4.5, octoplace-045). THE OCTOPUS'S OWN CLOCK after days in the water.
 *
 * Keepers on the Home Tank and the Tab5 (0.4.4, #help "Octopus different places on Tab5"): the octopus drawn in one place, a tap there
 * not opening its card, its card's ring somewhere else; a restart cured it. The body's clock O.t was a float that only grew, by a
 * hundredth of a second a step (octopus_tick's four steps a frame). Past 2^18 s (3.03 days since it was placed) a float's step is
 * 1/32 s, so O.t + 0.01 is O.t: its clock stopped. octopus_grid lays a picture out only when O.t has moved on from the last one, so
 * the picture stood where it was last laid out while the body went on walking, tapping, finding.
 *   K1  its clock set to so long since it was placed (a fresh animal, 1 day, 3.1 days, 12 days, 30 days), it walks across the
 *       tank: every frame the picture drawn is where the body is (the tap, the card's ring and the coin all read the body)
 *   K2  ... and a tap on the middle of what is drawn is a tap on the octopus (its card)
 *       ... and its clock keeps time (before the fix: 22% slow from 2^16 s, 56% fast from 2^17 s, stopped from 2^18 s)
 *   K3  (the fix) the clock is kept short by a whole number of 20 pi s turns: every sway and breath it drives (multiples of
 *       0.1 rad/s) is where it was, so the wrap shows nothing
 *   K4  (the fix) the clock turns back as it lives, mid-walk: the picture follows through the turn and the time is all there
 *   K5  (the fix) the same turn with the board's second core (render_debug_octo_async), 16 times, each on the tick after core 1
 *       finished a picture (the worst case): pictures are laid out and taken after it (core 1's stamp turned with the clock;
 *       left behind, the picture stood for a whole turn), and then walking, the picture stays with the body
 *   K6  its clock set to 3.1 days, it jets away (startled) and then finds a sand dollar: the coin is held up by the octopus AS DRAWN.
 *       Before the fix the coin was laid from the pose its last jet's landing left (arms_pose, the live arms) while the picture
 *       stood where it was last laid out: a coin on the sand across the tank from the octopus the keeper saw (#help, 0.4.4)
 * K3's rates are the ones octopus.c (sinf(O.t * 1.9f), O.t * 13.0f, O.t * 1.7f, O.t * 2.3f) and octo.c (p->t * 2.4f) use: a new
 * rate driven by O.t must be a multiple of 0.1 rad/s and added here.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "tank.h"
#include "advisor.h"
#include "progression.h"
#include "octopus.h"
#include "render.h"
#ifdef OCTO_T_WRAP
#define K_WRAP OCTO_T_WRAP
#else
#define K_WRAP 0.0f
#endif
float octopus_debug_clock_now(void);
/* THIS WORLD'S ROOM (every floor below is a share of it, never a number of pixels: the round, the watch and the square have less
   sand than the rectangle, the big screens more - G5, 12-14): its walk is asked to cover most of the way it was sent */
static float room(void) { return OCTO_XHI - OCTO_XLO; }
static int walk_short(float walked, float x0, float far_x) { const float way = fabsf(far_x - x0); return way < 0.25f * room() || walked < 0.6f * way; }
static float ran_add(float *prev) {                  /* its clock's step since the last read, a turn back counted as time run */
    const float now = octopus_debug_clock_now(); float d = now - *prev; *prev = now;
    if (d < -1.0f && K_WRAP > 0) d += roundf(-d / K_WRAP) * K_WRAP;
    return d;
}

const char *sim_shelf_dir(void);
goal_t advisor_rules(const tank_t *t, int fish_idx, bool request);
void octopus_debug_clock(float t);
float octopus_debug_clock_now(void);
bool render_debug_octo_drawn(int *x0, int *y0, int *x1, int *y1);
void render_debug_octo_async(bool on);
int octopus_debug_async_takes(void);
int octopus_debug_async_ready(void);
void octopus_debug_clock_on(float to);
static tank_t T;
static uint16_t fb[TANK_W * TANK_H];
static int fails;
#define OK_FAIL(...) do { printf("FAIL: octo-clock: "); printf(__VA_ARGS__); printf("\n"); fails++; } while (0)

int selftest_octo_clock(void) {
    char sav[700]; snprintf(sav, sizeof sav, "%s-octoclock-%dx%d.sav", sim_shelf_dir(), TANK_W, TANK_H);
    setenv("POCKET_TANK_SAVE", sav, 1); remove(sav);
    static const float AGE_DAYS[5] = { 0.0f, 1.0f, 3.1f, 12.0f, 30.0f };
    for (int ai = 0; ai < 5; ai++) {
        tank_init(&T, 9100u + (uint32_t)ai); progression_boot(&T); progression_setup_done(&T); T.sd_balance = 100000;
        progression_buy(&T, 11);                                     /* the octopus: no castle, no volcano - no den to go to */
        T.light_override = true; T.light_on = true; T.oc_growth = 30000;
        for (int i = 0; i < 25; i++) { tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W); }
        if (!tank_octopus_live(&T)) { OK_FAIL("K1 (%.1f days): no octopus in the water", (double)AGE_DAYS[ai]); continue; }
        if (AGE_DAYS[ai] > 0) octopus_debug_clock(AGE_DAYS[ai] * 86400.0f);
        float prev = octopus_debug_clock_now(), ran = 0; int ticks = 0;
        octopus_think(0);                                            /* (its own wandering off: the walk below is the one it takes) */
        const float x0 = octopus_x(), far_x = x0 < (OCTO_XLO + OCTO_XHI) * 0.5f ? OCTO_XHI - 20 : OCTO_XLO + 20;
        int bad = 0, frames = 0, b0 = octopus_builds(), shown = 0; float worst = 0;
        for (int i = 0; i < 2500 && fabsf(octopus_x() - far_x) > 4.0f; i++) {
            if (octopus_idle()) octopus_goto(far_x);
            tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W);
            ran += ran_add(&prev); ticks++;
            int a, b, c, d;
            if (!render_debug_octo_drawn(&a, &b, &c, &d)) continue;
            frames++;
            const float off = fabsf(0.5f * (a + c) - octopus_x());
            if (off > worst) worst = off;
            if (off > 50.0f * octopus_size() + 15.0f) { if (!shown++) printf("octo-clock: %.1f days: drawn x %d..%d, the body at x %.0f\n", (double)AGE_DAYS[ai], a, c, (double)octopus_x()); bad++; }
        }
        const float walked = fabsf(octopus_x() - x0), lived = ticks * 0.04f;
        printf("octo-clock: K1 %4.1f days: walked %.0f px in %d frames; %d frames drawn away from the body (worst %.0f px); %d pictures; its clock ran %.2f s in %.2f s\n",
               (double)AGE_DAYS[ai], (double)walked, frames, bad, (double)worst, octopus_builds() - b0, (double)ran, (double)lived);
        if (ticks < 50 || frames < ticks * 9 / 10) OK_FAIL("K1 (%.1f days): the octopus was drawn on only %d of %d frames - the test sees nothing", (double)AGE_DAYS[ai], frames, ticks);
        if (walk_short(walked, x0, far_x)) OK_FAIL("K1 (%.1f days): it walked only %.0f px of the %.0f it was sent (the sand: %.0f px) - the test sees nothing", (double)AGE_DAYS[ai], (double)walked, (double)fabsf(far_x - x0), (double)room());
        if (fabsf(ran - lived) > 0.02f * lived) OK_FAIL("K1 (%.1f days): its clock ran %.2f s in %.2f s", (double)AGE_DAYS[ai], (double)ran, (double)lived);
        if (bad) OK_FAIL("K1 (%.1f days): the picture stood away from the body on %d of %d frames (worst %.0f px)", (double)AGE_DAYS[ai], bad, frames, (double)worst);
        /* K2: the keeper's tap, on the middle of what is drawn */
        for (int i = 0; i < 50; i++) { tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W); }
        int a, b, c, d;
        if (render_debug_octo_drawn(&a, &b, &c, &d)) {
            const float tx = 0.5f * (a + c), ty = 0.5f * (b + d);
            if (!tank_octopus_hit(&T, tx, ty)) OK_FAIL("K2 (%.1f days): a tap on the middle of the octopus as drawn (%.0f, %.0f) is not on it (the body at %.0f, %.0f)",
                                                    (double)AGE_DAYS[ai], (double)tx, (double)ty, (double)octopus_x(), (double)octopus_y());
        } else OK_FAIL("K2 (%.1f days): nothing drawn", (double)AGE_DAYS[ai]);
    }
    {   /* K6: a jet, then a find, at 3.1 days */
        tank_init(&T, 9600u); progression_boot(&T); progression_setup_done(&T); T.sd_balance = 100000;
        progression_buy(&T, 11); T.light_override = true; T.light_on = true; T.oc_growth = 30000;
        for (int i = 0; i < 25; i++) { tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W); }
        octopus_think(0); octopus_debug_clock(3.1f * 86400.0f);
        for (int i = 0; i < 10; i++) { tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W); }
        const float x0 = octopus_x();
        octopus_cmd(2, x0 < (OCTO_XLO + OCTO_XHI) * 0.5f ? 1 : -1);  /* startled: a jet */
        for (int i = 0; i < 200; i++) { tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W); }
        const float jetted = fabsf(octopus_x() - x0);
        octopus_cmd(6, 0);                                           /* a find now */
        float cx = -1, cy = -1; int a = 0, b = 0, c = -1, d = -1, up = 0;
        for (int i = 0; i < 250 && !up; i++) {
            tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W);
            if (octopus_coin(&cx, &cy) && render_debug_octo_drawn(&a, &b, &c, &d)) up = 1;
        }
        const float off = up ? (cx < a ? a - cx : cx > c ? cx - c : 0) : -1;
        printf("octo-clock: K6 3.1 days: jetted %.0f px; the coin %s at x %.0f, the octopus drawn x %d..%d, its body at x %.0f: the coin %.0f px off what is drawn\n",
               (double)jetted, up ? "up" : "NOT up", (double)cx, a, c, (double)octopus_x(), (double)off);
        if (jetted < 0.08f * room()) OK_FAIL("K6: the jet went only %.0f px of %.0f px of sand - the test sees nothing", (double)jetted, (double)room());
        if (!up) OK_FAIL("K6: no coin came up");
        else if (off > 12.0f) OK_FAIL("K6: the coin is %.0f px from the octopus as drawn (x %d..%d; the coin at %.0f, the body at %.0f)", (double)off, a, c, (double)cx, (double)octopus_x());
    }
#ifdef OCTO_T_WRAP
    {   /* K3: every frequency its clock drives (rad/s: the breath 2.4, the sway 1.7 and 2.3, the bob 1.9, the arms' wave 13) is a
           multiple of 0.1 - a turn of OCTO_T_WRAP brings each back where it was */
        static const float W[5] = { 2.4f, 1.7f, 2.3f, 1.9f, 13.0f };
        float worst = 0;
        for (int k = 0; k < 5; k++) for (float t = 0.0f; t < 40.0f; t += 0.37f) {
            const float d = fabsf(sinf(W[k] * (t + OCTO_T_WRAP)) - sinf(W[k] * t));
            if (d > worst) worst = d;
        }
        printf("octo-clock: K3 a turn of %.2f s moves its sways and breath by at most %.4f (of 1)\n", (double)OCTO_T_WRAP, (double)worst);
        if (worst > 0.01f) OK_FAIL("K3: the clock's wrap moves a sway by %.3f", (double)worst);
    }
    {   /* K4: the turn as it lives - its clock 3 s short of OCTO_T_WRAP, walking: the picture with the body every frame, through it */
        tank_init(&T, 9200u); progression_boot(&T); progression_setup_done(&T); T.sd_balance = 100000;
        progression_buy(&T, 11); T.light_override = true; T.light_on = true; T.oc_growth = 30000;
        for (int i = 0; i < 25; i++) { tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W); }
        octopus_think(0); octopus_debug_clock(OCTO_T_WRAP - 3.0f);
        const float far_x = octopus_x() < (OCTO_XLO + OCTO_XHI) * 0.5f ? OCTO_XHI - 20 : OCTO_XLO + 20;
        float prev = octopus_debug_clock_now(), ran = 0; int bad = 0, turned = 0, n = 0, drawn = 0;
        for (int i = 0; i < 250; i++) {
            if (octopus_idle()) octopus_goto(far_x);
            tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W);
            const float before = prev; ran += ran_add(&prev); if (prev < before) turned++; n++;
            int a, b, c, d;
            if (render_debug_octo_drawn(&a, &b, &c, &d)) { drawn++; if (fabsf(0.5f * (a + c) - octopus_x()) > 50.0f * octopus_size() + 15.0f) bad++; }
        }
        printf("octo-clock: K4 its clock turned %d time(s) mid-walk; it ran %.2f s in %.2f s; drawn on %d frames, %d away from the body\n", turned, (double)ran, (double)(n * 0.04f), drawn, bad);
        if (drawn < n * 24 / 25) OK_FAIL("K4: the octopus was drawn on only %d of %d frames", drawn, n);
        if (turned != 1) OK_FAIL("K4: its clock turned %d times in 10 s from 3 s short of a turn", turned);
        if (fabsf(ran - n * 0.04f) > 0.05f) OK_FAIL("K4: its clock ran %.2f s in %.2f s", (double)ran, (double)(n * 0.04f));
        if (bad) OK_FAIL("K4: the picture stood away from the body on %d frames", bad);
    }
    {   /* K5: the second core's way (the board's): at rest across the turn, then a walk */
        tank_init(&T, 9500u); progression_boot(&T); progression_setup_done(&T); T.sd_balance = 100000;
        progression_buy(&T, 11); T.light_override = true; T.light_on = true; T.oc_growth = 30000;
        render_debug_octo_async(true);
        for (int i = 0; i < 25; i++) { tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W); }
        octopus_think(0); octopus_cmd(0, 0);
        for (int i = 0; i < 50; i++) { tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W); }   /* (settled at rest) */
        int turned = 0, takes_after = 0, drawn = 0, bad = 0, built_after = 0, frozen = 0, frames = 0;
        for (int j = 0; j < 16; j++) {                               /* the turn on every phase of core 1's 6 a second (a picture in flight or not) */
            int w = 0;                                               /* (the board's worst case: a picture of core 1's ready, the turn the next tick) */
            while (w++ < 3000 && !(octopus_debug_async_ready() && octopus_mode() == 0)) { tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W); }
            if (!octopus_debug_async_ready()) { OK_FAIL("K5: no picture of core 1's ready in 120 s at rest"); break; }
            octopus_debug_clock_on(OCTO_T_WRAP - 0.001f - 0.003f * j);
            float prev = octopus_debug_clock_now(); int b0 = -1, t0 = 0;
            for (int i = 0; i < 100; i++) {                          /* 4 s at rest: the turn on the first tick */
                tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W); frames++;
                const float before = prev; prev = octopus_debug_clock_now();
                if (prev < before) { turned++; (void)octopus_debug_async_takes(); b0 = octopus_builds(); }
                int a, b, c, d;
                if (render_debug_octo_drawn(&a, &b, &c, &d)) { drawn++; if (fabsf(0.5f * (a + c) - octopus_x()) > 50.0f * octopus_size() + 15.0f) bad++; }
            }
            t0 = octopus_debug_async_takes(); takes_after += t0;
            const int nb = b0 >= 0 ? octopus_builds() - b0 : 0; built_after += nb;
            if (nb < 10) frozen++;                                   /* (3 s at rest: 18 pictures at 6 a second) */
        }
        const float x0 = octopus_x(), far_x = x0 < (OCTO_XLO + OCTO_XHI) * 0.5f ? OCTO_XHI - 20 : OCTO_XLO + 20;
        int wdrawn = 0, wbad = 0, wticks = 0;
        for (int i = 0; i < 2500 && fabsf(octopus_x() - far_x) > 4.0f; i++) {
            if (octopus_idle()) octopus_goto(far_x);
            tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); render_tank(&T, fb, TANK_W);
            int a, b, c, d;
            wticks++;
            if (render_debug_octo_drawn(&a, &b, &c, &d)) { wdrawn++; if (fabsf(0.5f * (a + c) - octopus_x()) > 50.0f * octopus_size() + 15.0f) wbad++; }
        }
        render_debug_octo_async(false);
        printf("octo-clock: K5 core 1: 16 turns at rest; after them %d pictures (%d taken from core 1), %d turns left it still; drawn %d of %d frames, %d away; "
               "then walked %.0f px, drawn %d frames, %d away\n", built_after, takes_after, frozen, drawn, frames, bad, (double)fabsf(octopus_x() - x0), wdrawn, wbad);
        if (turned != 16) OK_FAIL("K5: its clock turned %d times in 16 tries", turned);
        if (frozen) OK_FAIL("K5: after %d of 16 turns its picture was not laid out again (a stamp from before the turn)", frozen);
        if (takes_after < 16) OK_FAIL("K5: only %d pictures taken from core 1 after the turns", takes_after);
        if (drawn < frames - 10 || bad) OK_FAIL("K5: at rest drawn on %d of %d frames, %d away from the body", drawn, frames, bad);
        if (walk_short(fabsf(octopus_x() - x0), x0, far_x) || wticks < 50 || wdrawn < wticks * 9 / 10 || wbad)
            OK_FAIL("K5: walked %.0f px of the %.0f it was sent (the sand: %.0f px), drawn %d of %d frames, %d away", (double)fabsf(octopus_x() - x0), (double)fabsf(far_x - x0), (double)room(), wdrawn, wticks, wbad);
    }
#endif
    remove(sav);
    printf("selftest-octo-clock: %s (%d failed)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
