#define _DEFAULT_SOURCE
/* selftest_tab5save.c - --selftest-tab5-save (0.4.5, release-0.4.5.md "Save every 120 s on a Tab5 on battery", Strato 12-15).
 * The Tab5's key cuts the power with no save first, so what a press loses is the time since the last save. On its
 * battery the firmware sets progression_heartbeat_short(true) (main.c battery_frame, TANK_TAB5_HW only):
 *   S1  short on: a power cut at every second of 6 quiet minutes (nothing changed but time) loses at most 119 s of the
 *       tank's life (a fish's grown age, read back after the boot)
 *   S2  the control, short off (every other board, and the Tab5 on its cable): the same cuts lose up to 10 min - S1's
 *       check is not one that passes anyway
 *   S3  saves counted over 30 quiet minutes: short 15 (one every 2 min, no more), off 3 (the 10-min heartbeat as before)
 *   S4  the switch back: short off after short on is the 10-min heartbeat again (the cable in)
 *   S0  the firmware's choice (battery_save_short, main.c battery_frame): short only for a real reading of ON BATTERY - the
 *       cable in (charging, full, resting), no reading, a staged gauge: 10 min; fed through progression_heartbeat_short
 *       as battery_frame does, the heartbeat follows each change of the gauge
 * Prints the save's size (the flash wear sum in release-0.4.5.md uses it). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "tank.h"
#include "advisor.h"
#include "progression.h"
#include "shelf.h"
#include "notice.h"
#include "setup.h"
#include "battery.h"

const char *sim_shelf_dir(void);
goal_t advisor_rules(const tank_t *t, int fish_idx, bool request);
void sim_clock_shift(int64_t s);
int64_t clock_port_now_unix(void);
extern int g_sim_tank_saves;

static tank_t T;
static int s_boots, fails;
static char s_dir[700];
#define T5_FAIL(...) do { printf("FAIL: tab5-save: "); printf(__VA_ARGS__); printf("\n"); fails++; } while (0)

static void board(const char *name) {
    char p[800], cmd[1700];
    snprintf(s_dir, sizeof s_dir, "%s/t5save-%s-%dx%d", sim_shelf_dir(), name, TANK_W, TANK_H);
    snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s/frame'", s_dir, s_dir); (void)system(cmd);
    snprintf(p, sizeof p, "%s/tank.sav", s_dir); setenv("POCKET_TANK_SAVE", p, 1);
    snprintf(p, sizeof p, "%s/storage.bin", s_dir); setenv("POCKET_TANK_STORAGE", p, 1);
    snprintf(p, sizeof p, "%s/frame", s_dir); setenv("POCKET_TANK_FRAME", p, 1);
}
static void boot(void) {                              /* main.c's order (selftest_pw.c's boot) */
    if (setup_active()) setup_cancel(&T);
    shelf_boot(clock_port_now_unix());
    memset(&T, 0, sizeof T);
    tank_init(&T, 77 + 104729u * ++s_boots);
    progression_set_jelly(false);
    progression_boot(&T);
    progression_shelf_settle(&T);
    progression_swap_carry(&T);
    notice_sync(&T);
}
static void quiet(float secs) {                       /* awake, fed, the light on: nothing happens but time */
    for (float s = 0; s < secs; s += 1.0f) {
        for (int i = 0; i < T.n_fish; i++) T.fish[i].hunger = 2;
        progression_tick(&T, 1.0f);
    }
}
static void fresh(const char *name) {
    board(name); boot(); progression_setup_done(&T);
    T.light_override = true; T.light_on = true;
    quiet(40);                                        /* (the first events' saves past) */
    progression_save(&T);
}
/* the most a cut loses: cut after k s for every k in 1..span, the boot reads fish 0's age */
static float worst_loss(bool short_hb, int span) {
    float worst = 0;
    for (int k = 1; k <= span; k++) {
        fresh(short_hb ? "s1" : "s2");
        progression_heartbeat_short(short_hb);
        quiet((float)k);
        const uint32_t uid = T.fish[0].uid;
        const float lived = progression_age_s(&T, 0);
        boot();                                       /* the key: the power gone, no save; back at once (the clock not moved) */
        int i = -1; for (int j = 0; j < T.n_fish; j++) if (T.fish[j].uid == uid) i = j;
        if (i < 0) { T5_FAIL("%s cut at %d s: fish 0 gone after the boot", short_hb ? "S1" : "S2", k); return 1e9f; }
        const float lost = lived - progression_age_s(&T, i);
        if (lost > worst) worst = lost;
    }
    return worst;
}
static int saves_over(bool short_hb, float secs) {
    fresh("s3");
    progression_heartbeat_short(short_hb);
    const int s0 = g_sim_tank_saves;
    quiet(secs);
    return g_sim_tank_saves - s0;
}

int selftest_tab5_save(void) {
    progression_heartbeat_short(false);
    if (progression_heartbeat_s() != 600.0f) T5_FAIL("the heartbeat out of the box is %.0f s, not 600", progression_heartbeat_s());

    {   /* S0: the choice, every gauge case */
        static const struct { bool ok; int st; bool staged; bool want; const char *what; } C[] = {
            { true,  BAT_ON_BATTERY, false, true,  "on battery" },
            { true,  BAT_CHARGING,   false, false, "the cable in, charging" },
            { true,  BAT_FULL,       false, false, "the cable in, full" },
            { true,  BAT_PLUGGED,    false, false, "the cable in, resting" },
            { false, BAT_ON_BATTERY, false, false, "no gauge reading (main.c sets ON BATTERY then)" },
            { true,  BAT_ON_BATTERY, true,  false, "a staged gauge, on battery" },
            { true,  BAT_CHARGING,   true,  false, "a staged gauge, the cable in" },
        };
        for (unsigned k = 0; k < sizeof C / sizeof C[0]; k++) {
            const bool got = battery_save_short(C[k].ok, C[k].st, C[k].staged);
            if (got != C[k].want) T5_FAIL("S0: %s chose the %s heartbeat", C[k].what, got ? "120 s" : "10 min");
            progression_heartbeat_short(got);              /* (battery_frame: the choice into the saver) */
            if (progression_heartbeat_s() != (C[k].want ? 120.0f : 600.0f)) T5_FAIL("S0: %s - the heartbeat is %.0f s", C[k].what, progression_heartbeat_s());
        }
        printf("tab5-save S0: the choice - 120 s only for a real reading of ON BATTERY (7 cases)\n");
        progression_heartbeat_short(false);
    }

    const float s1 = worst_loss(true, 360);
    printf("tab5-save S1: short on, a cut at every second of 6 min: at most %.1f s of life lost\n", s1);
    if (s1 > 119.5f) T5_FAIL("S1: a cut on battery lost %.1f s (more than 119)", s1);
    if (s1 < 110.0f) T5_FAIL("S1: the worst cut lost only %.1f s: the heartbeat is not 120 s", s1);

    const float s2 = worst_loss(false, 660);
    printf("tab5-save S2: short off (the control), the same cuts over 11 min: at most %.1f s lost\n", s2);
    if (s2 < 540.0f) T5_FAIL("S2: the control lost only %.1f s: the check cannot tell a short heartbeat from none", s2);

    const int n_on = saves_over(true, 1800), n_off = saves_over(false, 1800);
    printf("tab5-save S3: saves in 30 quiet min: short on %d, off %d\n", n_on, n_off);
    if (n_on < 14 || n_on > 16) T5_FAIL("S3: short on saved %d times in 30 min (want 15)", n_on);
    if (n_off < 2 || n_off > 4) T5_FAIL("S3: short off saved %d times in 30 min (want 3, the 10-min heartbeat)", n_off);

    progression_heartbeat_short(true); progression_heartbeat_short(false);
    const int n_back = saves_over(false, 1200);
    printf("tab5-save S4: short on then off (the cable in): %d saves in 20 min, heartbeat %.0f s\n", n_back, progression_heartbeat_s());
    if (progression_heartbeat_s() != 600.0f || n_back > 3) T5_FAIL("S4: off after on is not the 10-min heartbeat (%.0f s, %d saves)", progression_heartbeat_s(), n_back);

    {   char p[800]; snprintf(p, sizeof p, "%s/tank.sav", s_dir);
        FILE *f = fopen(p, "rb"); long n = -1; if (f) { fseek(f, 0, SEEK_END); n = ftell(f); fclose(f); }
        printf("tab5-save: one save is %ld bytes\n", n); }

    progression_heartbeat_short(false);
    if (fails) { printf("selftest-tab5-save: %d FAIL\n", fails); return 1; }
    printf("selftest-tab5-save: PASS - on battery a cut loses at most two minutes; the 10-min heartbeat everywhere else\n");
    return 0;
}
