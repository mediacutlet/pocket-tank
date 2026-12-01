#define _DEFAULT_SOURCE   /* setenv under -std=c11 (glibc) */
/* selftest_clock_check.c - --selftest-clock-check (0.4.4): THE CLOCK CHECK (common/clock_gate.h clock_check, "candidate
 * (e)" of release-0.4.3.md H1). C1704's 1.8 (#help "Weird RTC behavior", 11-24): 2 to 3 hours off in a pocket, the clock
 * chip back with its stop flag down but 19 h 58 min AHEAD, a network saved, the last sync ok - the boot never asked and
 * lived a day that never happened.
 *
 * The real progression (save, boot, the first sync's rebase) on the sim's clock, which stands for the CHIP; real time is
 * the sim's clock minus s_off (how far the chip is off). The rest of firmware main.c's boot is modeled here line for line:
 * net_clock_boot's gate (clock_gate + clock_check, the save's stamp peeked before the load), the ask, the check's answer
 * (set before the load, or the step after it: net_clock_rebase, the save before the chip), and the power cuts between
 * those writes. CC_TODAY=1 runs the boot as 0.4.3 does (no check): the C cases go red. The battery page's stamp
 * (battery_clock_synced) is checked on its own at the end. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tank.h"
#include "advisor.h"
#include "progression.h"
#include "notice.h"
#include "shelf.h"
#include "clock_gate.h"
#include "battery.h"

void sim_clock_shift(int64_t s);
void sim_clock_freeze(int on);
const char *sim_shelf_dir(void);

static tank_t T;
static int s_fail;
static int64_t s_off;            /* the chip minus real time (s) */
static bool s_today;             /* CC_TODAY=1: the boot as 0.4.3 runs it */
#define H (3600)
#define CC_FAIL(...) do { printf("selftest-clock-check: FAIL - "); printf(__VA_ARGS__); printf("\n"); s_fail++; } while (0)

enum { NET_NONE, NET_UP };
enum { CUT_NONE, CUT_AFTER_CHIP_SET, CUT_BEFORE_SAVE, CUT_BETWEEN };   /* CUT_BETWEEN: between the step's two writes, the save and the chip */

static void cc_board(const char *name) {
    char dir[600], cmd[1400], p[700];
    snprintf(dir, sizeof dir, "%s/cc-%s", sim_shelf_dir(), name);
    snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s/frame'", dir, dir); (void)system(cmd);
    snprintf(p, sizeof p, "%s/tank.sav", dir); setenv("POCKET_TANK_SAVE", p, 1);
    snprintf(p, sizeof p, "%s/storage.bin", dir); setenv("POCKET_TANK_STORAGE", p, 1);
    snprintf(p, sizeof p, "%s/frame", dir); setenv("POCKET_TANK_FRAME", p, 1);
    sim_clock_shift(-s_off); s_off = 0;                      /* every case starts on a right chip */
}
static float cc_load(uint32_t seed) {                        /* main.c's order: the shelf, the save lived through, the carry */
    memset(&T, 0, sizeof T); tank_init(&T, seed);
    shelf_boot(clock_port_now_unix());
    float h = progression_boot(&T);
    progression_shelf_settle(&T);
    progression_swap_carry(&T);
    notice_sync(&T);
    return h < 0 ? 0 : h;                                    /* (-1: no span - a save stamped after now) */
}
static void cc_found(uint32_t seed) { cc_load(seed); progression_setup_done(&T); progression_save(&T); }
static void cc_up(int64_t s) { sim_clock_shift(s); progression_save(&T); }   /* the tank up s seconds, its last save then */
static void cc_off(int64_t real_s, int64_t chip_jump_s) {   /* off real_s; the chip jumps chip_jump_s while off */
    sim_clock_shift(real_s + chip_jump_s); s_off += chip_jump_s;
}
static void chip_set_right(void) { sim_clock_shift(-s_off); s_off = 0; }   /* rtc_port_store + settimeofday */

/* one cold boot of a chip-board on real time (netclk 1, netok 1, netlag 0: a chip that ran since a good sync).
   Returns the hours progression lived. *asked: the TIME CHECK page came up. */
static float cc_boot(uint32_t seed, int net, int cut, bool *asked) {
    const clock_gate_in_t g = { .rtc = true, .real = true, .set = true, .ok_before = true, .lag = CLOCK_LAG_NONE, .gave = 0, .missed = 0 };
    clock_gate_t d = clock_gate(&g);
    static uint8_t blob[16384]; size_t got = 0;              /* (main.c saved_stamp_peek: the stored save, before the load) */
    const int64_t saved = persist_port_load(blob, sizeof blob, &got) ? progression_blob_saved_unix(blob, got < sizeof blob ? got : sizeof blob) : 0;
    if (!s_today) d = clock_check(d, &g, (long long)(clock_port_now_unix() - saved), saved > 0);
    *asked = clock_gate_asks(d);
    if (!*asked || net == NET_NONE) return cc_load(seed);    /* no page, or no answer: the chip's time stands */
    const int64_t now_net = clock_port_now_unix() - s_off, off = s_off;
    if (d == CLOCK_ASK_CHECK && clock_check_after_load((long long)off, (long long)(now_net - saved))) {
        float h = cc_load(seed);                             /* the chip's account */
        if (cut == CUT_BEFORE_SAVE) return h;                /* (net_clock_rebase's shelf moves may be done; nothing else) */
        progression_clock_rebase(&T, now_net);               /* net_clock_rebase: the stamps first, then the clock ... */
        sim_clock_shift(-off);                               /* ... settimeofday (the chip not yet: s_off stands) */
        if (off > 0) {                                       /* ... AHEAD: the chip, then the save */
            s_off = 0;                                       /* rtc_port_store */
            if (cut == CUT_BETWEEN) return h;                /* the save still the old one, stamped ahead */
            progression_save(&T);
        } else {                                             /* ... BEHIND: the save, then the chip */
            progression_save(&T);
            if (cut == CUT_BETWEEN) { sim_clock_shift(off); return h; }   /* the chip never written: it still reads off */
            s_off = 0;                                       /* rtc_port_store */
        }
        progression_settings_changed();
        return h;
    }
    chip_set_right();                                        /* net_clock_boot's real branch: the clock and the chip, before the load */
    if (cut == CUT_AFTER_CHIP_SET) return -1;                /* (the caller boots again) */
    return cc_load(seed);
}

static void want(const char *what, float h, float lo, float hi) {
    printf("selftest-clock-check: %-74s lived %6.2f h (want %.2f..%.2f)\n", what, h, lo, hi);
    if (h < lo || h > hi) CC_FAIL("%s: lived %.2f h, want %.2f..%.2f", what, h, lo, hi);
}
static void want_right(const char *what) {
    printf("selftest-clock-check: %-74s the chip %+lld min off\n", what, (long long)(s_off / 60));
    if (s_off < -CLOCK_CHECK_SLACK_S || s_off > CLOCK_CHECK_SLACK_S) CC_FAIL("%s: the chip is still %+lld min off", what, (long long)(s_off / 60));
}

int selftest_clock_check(void) {
    sim_clock_freeze(1);
    s_today = getenv("CC_TODAY") != NULL;
    if (s_today) printf("selftest-clock-check: CC_TODAY - the boot as 0.4.3 runs it (no clock check)\n");
    bool asked; float h;

    /* C1: his 11-24 report - 2.5 h off, the chip 19 h 58 min ahead when it came back */
    cc_board("c1"); cc_found(8101); cc_up(H);
    cc_off(150 * 60, 19 * H + 58 * 60);
    h = cc_boot(8102, NET_UP, CUT_NONE, &asked);
    want("C1 2.5 h off, the chip back 19 h 58 min AHEAD (C1704), the router there", h, 2.45f, 2.55f);
    want_right("C1 after the boot");
    if (!asked) CC_FAIL("C1: no TIME CHECK page");
    cc_up(H); cc_off(H, 0); h = cc_boot(8103, NET_UP, CUT_NONE, &asked);
    want("C1 then up 1 h, off 1 h (no check: a short time off)", h, 0.95f, 1.05f);
    if (asked) CC_FAIL("C1: a TIME CHECK page after 1 h off on a right chip");

    /* C2: a day ahead */
    cc_board("c2"); cc_found(8201); cc_up(H);
    cc_off(150 * 60, 24 * H);
    h = cc_boot(8202, NET_UP, CUT_NONE, &asked);
    want("C2 2.5 h off, the chip a DAY ahead", h, 2.45f, 2.55f);
    want_right("C2 after the boot");

    /* C3: a night, the chip 10 minutes ahead (past the 5 min slack) */
    cc_board("c3"); cc_found(8301); cc_up(H);
    cc_off(8 * H, 10 * 60);
    h = cc_boot(8302, NET_UP, CUT_NONE, &asked);
    want("C3 an 8 h night, the chip 10 min ahead", h, 7.97f, 8.03f);
    want_right("C3 after the boot");

    /* C4: a night, the chip 4 h BEHIND: the chip's account is lived, the step up lives nothing */
    cc_board("c4"); cc_found(8401); cc_up(H);
    cc_off(8 * H, -4 * H);
    h = cc_boot(8402, NET_UP, CUT_NONE, &asked);
    want("C4 an 8 h night, the chip back 4 h BEHIND: its own account, nothing for the step", h, 3.95f, 4.05f);
    want_right("C4 after the boot");
    cc_up(10 * 60); cc_off(H, 0); h = cc_boot(8403, NET_UP, CUT_NONE, &asked);
    want("C4 then up 10 min, off 1 h: the step not lived late", h, 0.95f, 1.05f);

    /* C5: no network - nothing to check against: the chip's account, as before; the network back at a later night */
    cc_board("c5"); cc_found(8501); cc_up(H);
    cc_off(150 * 60, 20 * H);
    h = cc_boot(8502, NET_NONE, CUT_NONE, &asked);
    want("C5 2.5 h off, the chip 20 h ahead, NO network (nothing can tell)", h, 22.45f, 22.55f);
    cc_up(H); cc_off(8 * H, 0);                                    /* its saves now on the ahead clock; the router back */
    h = cc_boot(8503, NET_UP, CUT_NONE, &asked);
    want("C5 then an 8 h night with the router: the save was stamped ahead, the night", h, 7.95f, 8.05f);
    want_right("C5 after the boot");
    cc_up(10 * 60); cc_off(H, 0); h = cc_boot(8504, NET_UP, CUT_NONE, &asked);
    want("C5 then up 10 min, off 1 h", h, 0.95f, 1.05f);

    /* C6: power cuts inside the correction - each boot after lives no time it did not have */
    cc_board("c6a"); cc_found(8601); cc_up(H);
    cc_off(150 * 60, 20 * H);
    if (cc_boot(8602, NET_UP, CUT_AFTER_CHIP_SET, &asked) >= 0 && !s_today) CC_FAIL("C6a: staging: the cut did not happen");
    cc_off(6 * 60, 0); h = cc_boot(8603, NET_UP, CUT_NONE, &asked);
    want("C6a 20 h ahead, the chip set right, CUT before the load; 6 min later", h, 2.55f, 2.65f);
    want_right("C6a after the boot");

    cc_board("c6b"); cc_found(8611); cc_up(H);
    cc_off(8 * H, -4 * H);
    (void)cc_boot(8612, NET_UP, CUT_BEFORE_SAVE, &asked);          /* (that boot's tank never saved: the next one lives from the same save) */
    cc_off(6 * 60, 0); h = cc_boot(8613, NET_UP, CUT_NONE, &asked);
    want("C6b 4 h behind, CUT before the step's save; 6 min later", h, 4.05f, 4.15f);
    want_right("C6b after the second boot");

    cc_board("c6c"); cc_found(8621); cc_up(H);
    cc_off(8 * H, -4 * H);
    h = cc_boot(8622, NET_UP, CUT_BETWEEN, &asked);
    cc_off(6 * 60, 0); { bool a2; h += cc_boot(8623, NET_UP, CUT_NONE, &a2); if (!a2 && !s_today) CC_FAIL("C6c: no check with the chip behind its save"); }
    want("C6c 4 h behind, CUT after the step's save, before the chip; 6 min later", h, 3.95f, 4.25f);
    want_right("C6c after the second boot");

    /* C7: a cut between the step's two writes, NO network at the next boot (each way): that boot lives nothing */
    cc_board("c7a"); cc_found(8701); cc_up(H);
    cc_off(150 * 60, 20 * H); (void)cc_boot(8702, NET_NONE, CUT_NONE, &asked);   /* C5's start: saves on a clock 20 h ahead */
    cc_up(H); cc_off(8 * H, 0);
    h = cc_boot(8703, NET_UP, CUT_BETWEEN, &asked);
    want("C7a the save stamped 20 h ahead, the router: the chip's account (8 h night)", h, 7.95f, 8.05f);
    cc_off(6 * 60, 0); h = cc_boot(8704, NET_NONE, CUT_NONE, &asked);
    want("C7a CUT between the chip (set back) and the save; 6 min later, NO network", h, 0.0f, 0.15f);

    cc_board("c7b"); cc_found(8711); cc_up(H);
    cc_off(8 * H, -4 * H);
    h = cc_boot(8712, NET_UP, CUT_BETWEEN, &asked);
    want("C7b 4 h behind: the chip's account", h, 3.95f, 4.05f);
    cc_off(6 * 60, 0); h = cc_boot(8713, NET_NONE, CUT_NONE, &asked);
    want("C7b CUT between the save and the chip (still behind); 6 min later, NO network", h, 0.0f, 0.15f);

    /* B: the battery page's UNPLUGGED stamp through a sync (battery_clock_synced) */
    {   bat_t b; const int64_t R = 1795500000;
        battery_init(&b, NULL); b.h.since_unix = R + 20 * H - 30 * 60; b.h.since_pct = 90;   /* stamped on a clock 20 h ahead, 30 min ago */
        if (s_today) battery_clock_moved(&b, -20 * H, BAT_CLOCK_PAID);   /* (0.4.3's sync: a stamp not owed stays where it is) */
        else battery_clock_synced(&b, R, R + 20 * H);
        bat_info_t bi; battery_info(&b, R, 80, 4000, BAT_ON_BATTERY, &bi);
        printf("selftest-clock-check: B1 a stamp taken on a clock 20 h ahead, the clock set back: UNPLUGGED %d min ago\n", bi.since_min);
        if (bi.since_min < 29 || bi.since_min > 31) CC_FAIL("B1: UNPLUGGED reads %d min, want 30", bi.since_min);
        battery_init(&b, NULL); b.h.since_unix = R + 5 * H; b.h.since_pct = 90;
        battery_clock_synced(&b, R, 0);                             /* the clock had stopped: the step not known */
        battery_info(&b, R, 80, 4000, BAT_ON_BATTERY, &bi);
        if (b.h.since_unix != 0) CC_FAIL("B2: a stamp in the clock's future, the step unknown: kept (%lld)", (long long)b.h.since_unix);
        battery_init(&b, NULL); b.h.since_unix = R - 2 * H; b.h.since_pct = 90;   /* a stamp on a good clock: where it belongs */
        battery_clock_synced(&b, R, R + 20 * H);
        battery_info(&b, R, 80, 4000, BAT_ON_BATTERY, &bi);
        if (bi.since_min != 120) CC_FAIL("B3: a good stamp moved by the step: %d min, want 120", bi.since_min);
    }

    sim_clock_shift(-s_off); s_off = 0;
    printf("selftest-clock-check: %s\n", s_fail ? "FAIL" : "PASS");
    return s_fail ? 1 : 0;
}
