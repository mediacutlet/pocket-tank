#define _DEFAULT_SOURCE   /* setenv under -std=c11 (glibc) */
/* selftest_light_tap.c - --selftest-light-tap (0.4.4, abumaia in #ideas, approved by Strato 11-29): with a LIGHTS OUT
 * time set (AUTO), a bump woke the tank and the double-tap could not put it back out. Now:
 *
 *   T1  AUTO, lit: a double-tap puts the light out at once - one LIGHTS OUT cue, the kept light and tank_light_off agree,
 *       and no LIGHTS OUT notice (its words are MANUAL's "double-tap to turn it on")
 *   T2  ... the tank's movement (tank_moved, the IMU) is ignored for STILL_HUSH_S: setting it down does not relight it;
 *       after that a pick-up lights it, and the timer puts it out again
 *   T3  ... a touch inside the hush lights it at once
 *   T4  AUTO, dark: a double-tap only wakes it (the light was off before the first press); it does not go straight back
 *       out - quick and long presses, at 30 and 16 frames a second, the lift found by the chip's silence and a slow frame
 *       (0.25 s, main.c's clamp) before the first tap: what the light was is read at the press, not from any timing
 *   T5  MANUAL is as it was: the double-tap flips light_manual_off; movement never touches the light or the hush
 *   T6  the deep sleep's wake and a MY TANKS swap (on the device a save and a restart: firmware main.c shelf_swap_in ->
 *       esp_restart -> tank_init + progression_boot, run here on the same tank_t, not cleared first) come back on the
 *       plain timer rule; a page that holds the light (hold_light) wins; three taps are a startle, never a lights-out
 *
 * Taps arrive as the device's touch port sends them (firmware/main/touch_port_ft3168.c): every touched poll of a press
 * goes to tank_touch_drag (which handles the tank: a dark one lights at the next tick), the frames tick on, and the tap
 * comes at the lift. A tap called on its own, with no press before it, would not see what the device does (the 11-29
 * review of 18fb5185: T4 passed there and the device turned a dark tank straight back off). The real port's own run of
 * this is sim --selftest-touch-port's light_tap_port. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tank.h"
#include "tank_events.h"
#include "advisor.h"
#include "progression.h"

const char *sim_shelf_dir(void);

static tank_t T;
static int lt_bad, s_off, s_on;
static float s_dt = 1.0f / 30.0f;
#define LT_FAIL(...) do { printf("light-tap: FAIL: "); printf(__VA_ARGS__); printf("\n"); lt_bad++; } while (0)

static void lt_count(int ev, int fish, void *ud) { (void)fish; (void)ud; if (ev == TEV_LIGHT_OFF) s_off++; if (ev == TEV_LIGHT_ON) s_on++; }
static void ticks(float s, bool moving) { for (int i = 0; i < (int)(s / s_dt + 0.5f); i++) { if (moving) tank_moved(&T); tank_tick(&T, s_dt, advisor_rules); } }
/* one tap as the device makes it: the press edge (tank_touch_press), the press's polls (a drag each, a frame each), the
   chip's silence before the port calls it a lift (GT / ST_LIFT_US, 0.12 s, the longest), and - slow - one frame at main.c's
   0.25 s clamp before the tap comes at the lift */
static void tap_as(float press_s, bool slow) {
    int n = (int)(press_s / s_dt + 0.5f); if (n < 1) n = 1;
    tank_touch_press(&T);
    for (int i = 0; i < n; i++) { tank_touch_drag(&T, 200, 200); tank_tick(&T, s_dt, advisor_rules); }
    ticks(0.12f, false);
    if (slow) tank_tick(&T, 0.25f, advisor_rules);
    tank_touch_tap(&T, 200, 200);
}
static void tap(float press_s) { tap_as(press_s, false); }
/* a double-tap: the slow frame before the first tap's lift (where the light is read; between the taps it would only break the
   burst, TAP_WINDOW) */
static void dtap_long(float press_s) { tap_as(press_s, true); tank_tick(&T, s_dt, advisor_rules); tap(press_s); ticks(0.8f, false); }
static void dtap(void) { dtap_long(0.1f); }
static void fresh(bool auto_, int idle) {
    memset(&T, 0, sizeof T); tank_init(&T, 4044);
    T.light_auto = auto_; T.light_idle_s = idle;
    ticks(1, false); s_off = s_on = 0;
}
static void board(void) {                        /* a scratch board of its own ($PT_SHELF_DIR/light-tap) */
    char cmd[800], d[600], p[700];
    snprintf(d, sizeof d, "%s/light-tap", sim_shelf_dir());
    snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s/frame'", d, d); (void)system(cmd);
    snprintf(p, sizeof p, "%s/tank.sav", d); setenv("POCKET_TANK_SAVE", p, 1);
    snprintf(p, sizeof p, "%s/storage.bin", d); setenv("POCKET_TANK_STORAGE", p, 1);
    snprintf(p, sizeof p, "%s/frame", d); setenv("POCKET_TANK_FRAME", p, 1);
}

int selftest_light_tap(void) {
    tank_events_set(lt_count, NULL);

    /* T1 */
    fresh(true, 30);
    if (T.night) LT_FAIL("T1: AUTO 30 s went dark in 1 s");
    dtap();
    if (!T.night || s_off != 1) LT_FAIL("T1: an AUTO double-tap did not put the light out (night %d, %d cues)", T.night, s_off);
    if (!tank_light_off(&T) || !tank_light_off_kept(&T)) LT_FAIL("T1: tank_light_off %d / kept %d disagree with the dark", tank_light_off(&T), tank_light_off_kept(&T));
    if (T.light_tip_seen || T.light_manual_off) LT_FAIL("T1: AUTO's lights-out marked MANUAL's notice (%d) or state (%d)", T.light_tip_seen, T.light_manual_off);

    /* T2 (the hush runs from the double-tap's firing, 0.5 s after its second tap's lift) */
    ticks(STILL_HUSH_S - 1.5f, true);
    if (!T.night || s_on) LT_FAIL("T2: movement inside the hush relit the tank");
    ticks(1.5f, false); ticks(0.2f, true);
    if (T.night || s_on != 1) LT_FAIL("T2: a pick-up after the hush did not light it (night %d, %d cues)", T.night, s_on);
    ticks(31, false);
    if (!T.night) LT_FAIL("T2: the timer did not put it out again after 31 s still");

    /* T3 */
    fresh(true, 30); dtap(); ticks(2, true);
    tank_touch_drag(&T, 300, 250); tank_tick(&T, s_dt, advisor_rules);
    if (T.night || T.still_hush > 0) LT_FAIL("T3: a touch inside the hush did not light it at once (night %d, hush %.1f)", T.night, T.still_hush);
    tank_touch_tap(&T, 300, 250);
    ticks(5, true);
    if (T.night) LT_FAIL("T3: after the touch, movement did not keep it lit");

    /* T4: quick and long presses (as long as still makes a double-tap with the chip's lift silence: TAP_WINDOW), at 30 and 16 fps */
    const float fps[2] = { 30, 16 }, press[2] = { 0.06f, 0.25f };
    for (int f = 0; f < 2; f++) for (int p = 0; p < 2; p++) {
        s_dt = 1.0f / fps[f];
        fresh(true, 5); ticks(6, false);
        if (!T.night) LT_FAIL("T4: AUTO 5 s still lit after 6 s");
        s_off = s_on = 0; dtap_long(press[p]);
        if (T.night || s_on != 1 || s_off) LT_FAIL("T4 (%.0f fps, %.2f s presses): a dark tank's double-tap did not just wake it (night %d, on %d, off %d)",
                                                   (double)fps[f], (double)press[p], T.night, s_on, s_off);
        if (T.still_hush > 0) LT_FAIL("T4 (%.0f fps, %.2f s presses): a waking double-tap started the hush", (double)fps[f], (double)press[p]);
        ticks(2, false);
        if (T.night) LT_FAIL("T4 (%.0f fps, %.2f s presses): woken by a double-tap, it went dark before its 5 s", (double)fps[f], (double)press[p]);
        dtap_long(press[p]);                                             /* ... and now that it is lit, a double-tap puts it out */
        if (!T.night) LT_FAIL("T4 (%.0f fps, %.2f s presses): a double-tap on the lit tank did not put it out", (double)fps[f], (double)press[p]);
    }
    s_dt = 1.0f / 30.0f;

    /* T5 */
    fresh(false, 30);
    dtap();
    if (!T.night || !T.light_manual_off || !T.light_tip_seen) LT_FAIL("T5: MANUAL's double-tap off changed (night %d, manual_off %d, tip %d)", T.night, T.light_manual_off, T.light_tip_seen);
    if (T.still_hush > 0) LT_FAIL("T5: MANUAL started the hush");
    ticks(3, true);
    if (!T.night) LT_FAIL("T5: movement relit a MANUAL tank");
    dtap();
    if (T.night || T.light_manual_off) LT_FAIL("T5: MANUAL's second double-tap did not light it");
    ticks(60, false);
    if (T.night) LT_FAIL("T5: MANUAL went dark on its own");

    /* T6: the swap and the wake as the device does them (the tank_t is not cleared: tank_init must start the hush at 0) */
    board();
    fresh(true, 30);
    dtap();
    if (!T.night || T.still_hush <= 0) LT_FAIL("T6: the double-tap before the swap did not put it out (night %d, hush %.1f)", T.night, T.still_hush);
    if (!progression_save(&T)) LT_FAIL("T6: the save failed");
    tank_init(&T, 4045); progression_boot(&T);
    T.light_auto = true; T.light_idle_s = 30;                          /* (the board's settings ride the swap's carry: progression_swap_carry) */
    tank_tick(&T, s_dt, advisor_rules);
    if (T.night || T.still_hush > 0) LT_FAIL("T6: a swap after a double-tap off came back dark or hushed (night %d, hush %.1f)", T.night, T.still_hush);
    ticks(31, false);
    if (!T.night) LT_FAIL("T6: after the swap the timer did not put it out");
    tap(0.1f); ticks(1.5f, false); dtap();                               /* (woken first: it is dark after the timer) */
    if (!T.night) LT_FAIL("T6: the double-tap before the wake did not put it out");
    tank_init(&T, 4046); progression_wake(&T, 1800000000LL); progression_woke(&T); T.light_auto = true; T.light_idle_s = 30;
    tank_tick(&T, s_dt, advisor_rules);
    if (T.night || T.still_hush > 0) LT_FAIL("T6: the deep sleep's wake after a double-tap off came back dark or hushed (night %d, hush %.1f)", T.night, T.still_hush);
    fresh(true, 30); dtap(); tank_tick_sleep(&T, 3600); tank_tick(&T, s_dt, advisor_rules);
    if (T.night || T.still_hush > 0) LT_FAIL("T6: a slept span after a double-tap off did not light it (night %d, hush %.1f)", T.night, T.still_hush);
    fresh(true, 30); dtap(); T.hold_light = true; ticks(0.5f, false);
    if (T.night) LT_FAIL("T6: hold_light did not win over the double-tap's dark");
    T.hold_light = false; ticks(0.2f, false);
    if (!T.night || !tank_light_off_kept(&T)) LT_FAIL("T6: the page closing did not go back to the double-tap's dark");
    fresh(true, 30);
    for (int i = 0; i < 3; i++) { tap(0.1f); tank_tick(&T, s_dt, advisor_rules); }
    ticks(1, false);
    if (T.night || s_off) LT_FAIL("T6: three taps put an AUTO light out");

    tank_events_set(NULL, NULL);
    if (lt_bad) printf("selftest-light-tap: %d FAILED\n", lt_bad);
    else printf("selftest-light-tap: PASS (taps as the device sends them; AUTO double-tap off, %.0f s movement hush, dark tank only wakes at 30/16 fps, 0.06/0.25 s presses, silence lifts and a slow frame, MANUAL unchanged, swap/wake/sleep/hold)\n", (double)STILL_HUSH_S);
    return lt_bad ? 1 : 0;
}
