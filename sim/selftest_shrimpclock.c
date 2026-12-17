#define _DEFAULT_SOURCE
/* selftest_shrimpclock.c - --selftest-shrimp-clock (0.4.5, octoplace-045, the blind review's S1). THE SHRIMP'S PHASE after days.
 *
 * Each shrimp's q->ph (its legs, its peck, its bob) was a float that grew by the tick's dt (0.04 s) and was set again only when the
 * school was placed (a boot, a load, a put-back): its age was the tank's time awake. From 2^19 s (6.07 days) a float's step is 1/16 s
 * and each tick's 0.04 s rounds UP to it - the legs run 56% fast, and the idle frame fmodf(ph * 8, 1) (render.c) steps half a cycle a
 * tick: it flips every frame. From 2^20 s (12.1 days) 0.04 s is lost and the legs, the peck and the bob stand still. A Home Tank that
 * is never switched off gets there.
 *   S1  its phase set to so long awake (a fresh school, 1 day, 6.1 days, 12.2 days, 30 days): over 10 s every shrimp's phase runs
 *       10 s (a turn back counted as time run), and the idle frame changes 50 times (2.5 cycles a second, two changes a cycle), not every frame
 *   S2  (the fix) a turn of SHRIMP_PH_WRAP is a whole number of every frame cycle it drives (3, 8 and 2.5 a second) and of the
 *       bob's (2.1 rad/s) to within 0.004 rad: the turn shows nothing
 *   S3  (the fix) the turn as it lives: 3 s short of it, over 10 s every phase turns once and runs 10 s
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "tank.h"
#include "advisor.h"
#include "progression.h"

const char *sim_shelf_dir(void);
goal_t advisor_rules(const tank_t *t, int fish_idx, bool request);
static tank_t T;
static int fails;
#define SC_FAIL(...) do { printf("FAIL: shrimp-clock: "); printf(__VA_ARGS__); printf("\n"); fails++; } while (0)
#ifdef SHRIMP_PH_WRAP
#define SC_WRAP SHRIMP_PH_WRAP
#else
#define SC_WRAP 0.0f
#endif

int selftest_shrimp_clock(void) {
    char sav[700]; snprintf(sav, sizeof sav, "%s-shrimpclock-%dx%d.sav", sim_shelf_dir(), TANK_W, TANK_H);
    setenv("POCKET_TANK_SAVE", sav, 1); remove(sav);
    static const float AGE_DAYS[5] = { 0.0f, 1.0f, 6.1f, 12.2f, 30.0f };
    for (int ai = 0; ai < 5; ai++) {
        tank_init(&T, 9300u + (uint32_t)ai); progression_boot(&T); progression_setup_done(&T); T.sd_balance = 100000;
        progression_buy(&T, 5);                                      /* the shrimp school */
        T.light_override = true; T.light_on = true;
        for (int i = 0; i < 25; i++) { tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); }
        const int n = T.shrimp_n;
        if (n <= 0) { SC_FAIL("S1 (%.1f days): no shrimp in the water", (double)AGE_DAYS[ai]); continue; }
        if (AGE_DAYS[ai] > 0) for (int i = 0; i < n; i++) T.shrimp[i].ph = AGE_DAYS[ai] * 86400.0f + 0.37f * i;
        float prev[SHRIMP_MAX], ran[SHRIMP_MAX] = { 0 }; int flips = 0, ticks = 0; bool was = false;
        for (int i = 0; i < n; i++) prev[i] = T.shrimp[i].ph;
        for (int k = 0; k < 250; k++) {
            tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); ticks++;
            for (int i = 0; i < n; i++) {
                float d = T.shrimp[i].ph - prev[i]; prev[i] = T.shrimp[i].ph;
                if (d < -1.0f && SC_WRAP > 0) d += roundf(-d / SC_WRAP) * SC_WRAP;
                ran[i] += d;
            }
            const bool a = fmodf(T.shrimp[0].ph * 2.5f, 1) < 0.5f;  /* (render.c's idle frame, at rest: 2.5 a second) */
            if (k && a != was) flips++;
            was = a;
        }
        const float lived = ticks * 0.04f; float worst = 0;
        for (int i = 0; i < n; i++) if (fabsf(ran[i] - lived) > worst) worst = fabsf(ran[i] - lived);
        printf("shrimp-clock: S1 %4.1f days: %d shrimp, their phase ran %.2f s in %.2f s (worst off %.3f s); the idle frame changed %d times\n",
               (double)AGE_DAYS[ai], n, (double)ran[0], (double)lived, (double)worst, flips);
        if (ticks < 250) SC_FAIL("S1 (%.1f days): %d ticks of 250", (double)AGE_DAYS[ai], ticks);
        if (worst > 0.02f * lived) SC_FAIL("S1 (%.1f days): a shrimp's phase ran %.3f s off in %.2f s", (double)AGE_DAYS[ai], (double)worst, (double)lived);
        if (flips < 46 || flips > 54) SC_FAIL("S1 (%.1f days): the idle frame changed %d times in %.0f s (2.5 cycles a second, two changes each: 50)", (double)AGE_DAYS[ai], flips, (double)lived);
    }
#ifdef SHRIMP_PH_WRAP
    {   float worst_f = 0, worst_b = 0;
        static const float CYC[3] = { 3.0f, 8.0f, 2.5f };
        for (int k = 0; k < 3; k++) { const float c = CYC[k] * SHRIMP_PH_WRAP; const float d = fabsf(c - roundf(c)); if (d > worst_f) worst_f = d; }
        { const double b = fmod(2.1 * (double)SHRIMP_PH_WRAP, 6.283185307179586); worst_b = (float)fmin(b, 6.283185307179586 - b); }
        printf("shrimp-clock: S2 a turn of %.0f s: the frames off by %.4f of a cycle, the bob by %.4f rad\n", (double)SHRIMP_PH_WRAP, (double)worst_f, (double)worst_b);
        if (worst_f > 1e-3f || worst_b > 0.01f) SC_FAIL("S2: the turn moves a frame by %.4f of a cycle, the bob by %.4f rad", (double)worst_f, (double)worst_b);
    }
    {   tank_init(&T, 9400u); progression_boot(&T); progression_setup_done(&T); T.sd_balance = 100000;
        progression_buy(&T, 5); T.light_override = true; T.light_on = true;
        for (int i = 0; i < 25; i++) { tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); }
        const int n = T.shrimp_n; float prev[SHRIMP_MAX], ran[SHRIMP_MAX] = { 0 }; int turned[SHRIMP_MAX] = { 0 }, ticks = 0;
        for (int i = 0; i < n; i++) prev[i] = T.shrimp[i].ph = SHRIMP_PH_WRAP - 3.0f - 0.1f * i;
        for (int k = 0; k < 250; k++) {
            tank_tick(&T, 0.04f, advisor_rules); tank_handled(&T); ticks++;
            for (int i = 0; i < n; i++) { float d = T.shrimp[i].ph - prev[i]; prev[i] = T.shrimp[i].ph; if (d < -1.0f) { d += SHRIMP_PH_WRAP; turned[i]++; } ran[i] += d; }
        }
        float worst = 0; int bad_turns = 0;
        for (int i = 0; i < n; i++) { if (fabsf(ran[i] - ticks * 0.04f) > worst) worst = fabsf(ran[i] - ticks * 0.04f); if (turned[i] != 1) bad_turns++; }
        printf("shrimp-clock: S3 %d shrimp turned back as they lived, %d ticks: worst off %.4f s, %d not turned once\n", n, ticks, (double)worst, bad_turns);
        if (n <= 0 || ticks < 250 || worst > 0.02f || bad_turns) SC_FAIL("S3: %d shrimp, worst off %.4f s, %d not turned once", n, (double)worst, bad_turns);
    }
#endif
    remove(sav);
    printf("selftest-shrimp-clock: %s (%d failed)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
