#define _DEFAULT_SOURCE   /* timegm under -std=c11 (glibc) */
/* selftest_homepower.c - the Tab5's clock chip and battery meter (0.4.4, docs/home-power-0.4.4.md).
 *
 * --selftest-rx8130: the RX8130CE's own steps (common/rtc_judge.h rtcj_rx_*: the ones the Tab5's rtc_port runs) against a
 *   pretend chip with Epson's rules - a standby supply that is there while USB or a battery is, a 70 mF supercap behind
 *   the chip's switch, the switch and the charging OFF after the chip's own power-on reset (manual table 13), VLF when the
 *   time is lost, its flags cleared by a 0 written, STOP holding the count:
 *   A  the burst decodes through the judge to the second (the week register one bit a day; leap days)
 *   B  the 0.4.4 boot: a chip from power-on (VLF, control 1 = 0) is STOPPED; the boot's setup switches the supercap in; a
 *      time written clears VLF and runs
 *   C  time through a power cut with no battery: after a few minutes powered, 2 h unplugged -> the clock 2 h on (within
 *      2 s); the CONTROL (0.4.3: control 1 left 0) loses it (STOPPED)
 *   D  with a battery fitted the standby supply never drops: the time is kept, setup or not
 *   E  a cut longer than the supercap holds (8 days) is STOPPED, never a wrong time; a cut right after the first power-up
 *      (supercap still empty) too
 *   F  the setup: alarm, timer and update interrupts off, their flags cleared, the time and VLF untouched; a write
 *      failing mid-set never leaves STOP on
 * --selftest-gauge2s: common/gauge_2s.h, the percent the pill shows
 *   G  the curve: 6.60 V = 0, 8.30 V = 100, rising all the way; LOW BATTERY (10%) at about 7.1 V, well above the board's
 *      6.0 V cut-out under the tank's load
 *   H  no pack (0 V, a cut-off pack, a voltage no 2-cell pack has) is NO meter, never 0%
 *   I  the state from the current: charging, on battery, full, plugged and resting
 *   J  on battery the percent only falls (a load pause does not lift it), falls smoothly; charging stops at 99 until FULL
 *   K  the INA226's registers: 1.25 mV and 0.5 mA a bit, a charge negative on the shunt */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "rtc_judge.h"
#include "gauge_2s.h"
#include "update.h"     /* (0.4.5) UPD_BATTERY_MIN_PCT, the PLUG IN FIRST gate: the carry test (U) */
#include <math.h>

static int g_fail;
#define HCHECK(c, ...) do { if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)

/* ---- the pretend RX8130CE ---- */
typedef struct {
    uint8_t r[0x40];          /* 0x1C.. kept here; the time registers are made from t at each read */
    int64_t t;                /* the chip's count, unix s (UTC) */
    double  cap_v;            /* the supercap */
    bool    vdd;              /* the standby supply (USB or a battery) */
    int     fail_wr_at;       /* the n-th write fails (0 = none) */
    bool    fail_lands;       /* ... and lands all the same (an error reported after the chip took the byte) */
    int     n_wr;
} chip_t;
#define CAP_F      0.070
#define CAP_FULL_V 3.02       /* BFVSEL 00 (manual: 2.94 .. 3.10) */
#define CAP_MIN_V  1.10       /* VCLK: below, the oscillator stops */
#define BACKUP_A   300e-9     /* the chip on its supercap, typical (manual table 5) */
#define LEAK_A     1.0e-6     /* the supercap's own leakage: not in any datasheet we have (a 70 mF part is commonly ~1 uA): a guess, on the long side of the chip's */
#define CHARGE_TAU 150.0      /* through 1 kOhm and the switch: a few minutes to full */
static uint8_t bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static int unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }
static void chip_por(chip_t *c, int64_t junk_t) {   /* the chip's own power-on reset (from 0 V): table 13 */
    memset(c->r, 0, sizeof c->r);
    c->r[0x1C] = 0x04; c->r[0x1D] = 0x06; c->r[0x1E] = 0; c->r[0x1F] = 0;
    c->t = junk_t;            /* "X: usually keeps data of before" - whatever it held, VLF says it is not to be trusted */
}
static void chip_run(chip_t *c, double secs) {     /* time passes: the count, the supercap */
    const bool inien = c->r[0x1F] & 0x10, chgen = c->r[0x1F] & 0x20, stop = c->r[0x1E] & 0x40;
    for (double left = secs; left > 0; ) {
        const double dt = left > 60 ? 60 : left; left -= dt;
        if (c->vdd) {
            if (inien && chgen) c->cap_v += (CAP_FULL_V - c->cap_v) * (1 - __builtin_exp(-dt / CHARGE_TAU));
            if (!stop) c->t += (int64_t)dt;
        } else if (inien && c->cap_v > CAP_MIN_V) {          /* backup mode: on the supercap */
            c->cap_v -= (BACKUP_A + LEAK_A) * dt / CAP_F;
            if (!stop) c->t += (int64_t)dt;
            if (c->cap_v <= CAP_MIN_V) { chip_por(c, 946684800); c->cap_v = 0; }   /* it ran out: a power-on reset at the next supply */
        } else {                                               /* no supply and no switch: the chip is dead */
            chip_por(c, 946684800); c->cap_v = 0;
        }
    }
}
static bool chip_rd(void *ctx, uint8_t reg, uint8_t *v, int n) {
    chip_t *c = ctx;
    if (!c->vdd) return false;
    struct tm tm; time_t tt = (time_t)c->t; gmtime_r(&tt, &tm);
    uint8_t live[7] = { bcd(tm.tm_sec), bcd(tm.tm_min), bcd(tm.tm_hour), (uint8_t)(1u << tm.tm_wday), bcd(tm.tm_mday), bcd(tm.tm_mon + 1), bcd(tm.tm_year % 100) };
    for (int i = 0; i < n; i++) { const int a = reg + i; v[i] = a >= 0x10 && a <= 0x16 ? live[a - 0x10] : c->r[a]; }
    return true;
}
static bool chip_wr(void *ctx, uint8_t reg, const uint8_t *v, int n) {
    chip_t *c = ctx;
    if (!c->vdd) return false;
    bool fail = c->fail_wr_at && ++c->n_wr == c->fail_wr_at;
    if (fail && !c->fail_lands) return false;
    if (reg == 0x10 && n == 7) {                             /* the time */
        if (fail) return false;
        struct tm tm; memset(&tm, 0, sizeof tm);
        tm.tm_sec = unbcd(v[0]); tm.tm_min = unbcd(v[1]); tm.tm_hour = unbcd(v[2]); tm.tm_mday = unbcd(v[4]);
        tm.tm_mon = unbcd(v[5]) - 1; tm.tm_year = unbcd(v[6]) + 100;
        c->t = (int64_t)timegm(&tm); c->r[0x13] = v[3];
        return true;
    }
    for (int i = 0; i < n; i++) {
        const int a = reg + i;
        if (a == 0x1D) c->r[a] = (uint8_t)(c->r[a] & (v[i] | 0xC1));   /* W0C: UF TF AF RSF VLF (VBLF, bit 6, VBFF as read) */
        else c->r[a] = v[i];
    }
    return !fail;
}
static int judge(chip_t *c, int64_t *u) {
    rtcj_rx_bus_t b = { chip_rd, chip_wr, c }; int reads = 0;
    return rtcj_boot(rtcj_rx_read, &b, NULL, u, &reads);
}
/* the Tab5's boot, as rtc_port_init and main.c do it: the judge; the setup (with_setup); a stopped chip given `seed` */
static int boot(chip_t *c, bool with_setup, int64_t seed, int64_t *u) {
    rtcj_rx_bus_t b = { chip_rd, chip_wr, c };
    const int v = judge(c, u);
    int c1;
    if (with_setup) rtcj_rx_setup(&b, &c1);
    if (v == RTCJ_STOPPED) {
        struct tm tm; time_t tt = (time_t)seed; gmtime_r(&tt, &tm);
        HCHECK(rtcj_rx_set(&b, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, tm.tm_wday), "the seed was written");
    }
    return v;
}

static int selftest_rx8130(void) {
    g_fail = 0;
    chip_t c; memset(&c, 0, sizeof c); int64_t u = 0;
    const int64_t T0 = 1795000000;   /* 2026-11-18 */
    /* A */
    {
        int n = 0;
        const int64_t cap_last = rtcj_days(RTCJ_YEAR_MAX + 1, 1, 1) * 86400 - 1;   /* (0.4.4) the year cap's last second */
        const int64_t ts[] = { 1709164800, 1709251199, 1735689599, T0, cap_last };   /* 2024-02-29 00:00, its last second, 2024-12-31 23:59:59, now, the cap's last second */
        for (int k = 0; k < 5; k++) {
            chip_por(&c, 0); c.vdd = true; c.r[0x1D] = 0; c.t = ts[k];
            const int v = judge(&c, &u);
            HCHECK(v == RTCJ_OK && u == ts[k], "A: %lld read back as %lld (verdict %d)", (long long)ts[k], (long long)u, v); n += v == RTCJ_OK && u == ts[k];
        }
        printf("selftest-rx8130: A %d of 5 dates through the judge\n", n);
    }
    /* A2 (0.4.4) a chip never set: running, VLF clear, at 2044 (the Tab5 on the bench, 11-28: flags 0xa5) - STOPPED by
       the year cap, as one that lost its time; one second past the cap the same; the cap's last second still OK (A) */
    {
        const int64_t t44 = rtcj_days(2044, 1, 10) * 86400 + 12 * 3600 + 46 * 60, past = rtcj_days(RTCJ_YEAR_MAX + 1, 1, 1) * 86400;
        chip_por(&c, 0); c.vdd = true; c.r[0x1D] = 0; c.t = t44;
        HCHECK(judge(&c, &u) == RTCJ_STOPPED, "A2: a running chip at 2044-01-10, VLF clear, is STOPPED (the year cap)");
        chip_por(&c, 0); c.vdd = true; c.r[0x1D] = 0; c.t = past;
        HCHECK(judge(&c, &u) == RTCJ_STOPPED, "A2: one second past the cap is STOPPED");
        chip_por(&c, 0); c.vdd = true; c.r[0x1D] = 0; c.t = T0;
        HCHECK(judge(&c, &u) == RTCJ_OK && u == T0, "A2: the control - a sane chip reads as before");
        printf("selftest-rx8130: A2 a never-set chip at 2044 and one past the cap %d are STOPPED, a sane chip unchanged\n", RTCJ_YEAR_MAX);
    }
    /* B */
    chip_por(&c, T0 - 999999); c.vdd = true; c.cap_v = 0;
    int v = boot(&c, true, T0, &u);
    HCHECK(v == RTCJ_STOPPED, "B: a chip from its power-on reset is STOPPED (got %d)", v);
    HCHECK((c.r[0x1F] & 0x30) == 0x30, "B: the setup switched the supercap in (0x1F = %02x)", c.r[0x1F]);
    HCHECK(!(c.r[0x1D] & RTCJ_RX_VLF) && !(c.r[0x1E] & RTCJ_RX_STOP), "B: the time written: VLF %d STOP %d", !!(c.r[0x1D] & 2), !!(c.r[0x1E] & 0x40));
    chip_run(&c, 30); v = judge(&c, &u);
    HCHECK(v == RTCJ_OK && u >= T0 + 29 && u <= T0 + 31, "B: running from the seed (%d, %+lld s)", v, (long long)(u - T0));
    printf("selftest-rx8130: B the first boot: STOPPED, the supercap switched in, the seed running\n");
    /* C */
    for (int ctl = 0; ctl < 2; ctl++) {
        chip_por(&c, 0); c.vdd = true; c.cap_v = 0;
        boot(&c, ctl == 0, T0, &u);
        chip_run(&c, 10 * 60);                                 /* ten minutes on the cable */
        c.vdd = false; chip_run(&c, 2 * 3600); c.vdd = true;   /* two hours unplugged, no battery */
        int64_t u2 = 0; v = boot(&c, ctl == 0, T0 + 99, &u2);
        if (ctl == 0) { HCHECK(v == RTCJ_OK && u2 >= T0 + 600 + 7200 - 2 && u2 <= T0 + 600 + 7200 + 2, "C: 2 h unplugged: %d, the clock %+lld s from the 2 h 10 min", v, (long long)(u2 - (T0 + 7800)));
                        printf("selftest-rx8130: C 2 h unplugged with no battery: the clock %+lld s off, supercap at %.2f V\n", (long long)(u2 - (T0 + 7800)), c.cap_v); }
        else { HCHECK(v == RTCJ_STOPPED, "C: the CONTROL (0.4.3, the supercap never switched in) should lose the time: got %d", v);
               printf("selftest-rx8130: C the control (0.4.3's chip, no setup): %s, as on CC's Tab5\n", v == RTCJ_STOPPED ? "STOPPED" : "KEPT?"); }
    }
    /* D */
    chip_por(&c, 0); c.vdd = true; boot(&c, false, T0, &u);
    chip_run(&c, 24 * 3600);                                   /* switched off a day, the battery in: VDD_STBY stays */
    v = judge(&c, &u);
    HCHECK(v == RTCJ_OK && u == T0 + 86400, "D: a day off with a battery: %d, %+lld s", v, (long long)(u - T0 - 86400));
    printf("selftest-rx8130: D a day off with the battery in: kept\n");
    /* E */
    chip_por(&c, 0); c.vdd = true; c.cap_v = 0; boot(&c, true, T0, &u); chip_run(&c, 3600);
    c.vdd = false; chip_run(&c, 8 * 86400.0); c.vdd = true;
    v = judge(&c, &u);
    HCHECK(v == RTCJ_STOPPED, "E: 8 days unplugged (the supercap ran out) must be STOPPED, got %d (%lld)", v, (long long)u);
    { chip_t d; memset(&d, 0, sizeof d); chip_por(&d, 0); d.vdd = true; d.cap_v = 0; boot(&d, true, T0, &u);
      double held = 0; chip_run(&d, 1800); d.vdd = false;
      while (d.cap_v > CAP_MIN_V && held < 30 * 86400) { chip_run(&d, 3600); held += 3600; }
      printf("selftest-rx8130: E the supercap (%.0f mF, the chip %.0f nA + a guessed %.1f uA leak) holds about %.1f days; 8 days off: %s\n", CAP_F * 1000, BACKUP_A * 1e9, LEAK_A * 1e6, held / 86400,
             v == RTCJ_STOPPED ? "STOPPED (the save's time takes over)" : "WRONG");
      HCHECK(held > 0.5 * 86400 && held < 10 * 86400, "E: the supercap's hold %.1f days is not the half day .. 10 days the parts say", held / 86400); }
    chip_por(&c, 0); c.vdd = true; c.cap_v = 0; boot(&c, true, T0, &u);
    c.vdd = false; chip_run(&c, 600); c.vdd = true;            /* unplugged at once: nothing charged */
    v = judge(&c, &u);
    HCHECK(v == RTCJ_STOPPED, "E: unplugged right after the first power-up: must be STOPPED, got %d", v);
    /* F */
    chip_por(&c, 0); c.vdd = true; c.cap_v = 3;
    { rtcj_rx_bus_t b = { chip_rd, chip_wr, &c }; int c1;
      HCHECK(rtcj_rx_set(&b, 2026, 11, 27, 12, 0, 0, 5), "F: set");
      c.r[0x1E] |= 0x38; c.r[0x1C] |= 0x10; c.r[0x1D] |= 0x38;   /* an alarm, a timer and an update left armed and fired */
      const int64_t t_before = c.t;
      HCHECK(rtcj_rx_setup(&b, &c1), "F: setup's writes");
      HCHECK(!(c.r[0x1E] & 0x38) && !(c.r[0x1C] & 0x10) && !(c.r[0x1D] & 0x38), "F: interrupts off (1E %02x 1C %02x) and flags cleared (1D %02x)", c.r[0x1E], c.r[0x1C], c.r[0x1D]);
      HCHECK(c.t == t_before && !(c.r[0x1D] & RTCJ_RX_VLF), "F: the time and VLF untouched by the setup");
      c.r[0x1D] |= RTCJ_RX_VLF; rtcj_rx_setup(&b, &c1);
      HCHECK(c.r[0x1D] & RTCJ_RX_VLF, "F: setup never clears VLF (a lost time keeps saying so)");
      int held_n = 0;
      for (int at = 1; at <= 5; at++) {                         /* each write of the set failing in turn (STOP on, the time, VLF, STOP off) */
          c.r[0x1E] = 0; c.n_wr = 0; c.fail_wr_at = at;
          const bool ok = rtcj_rx_set(&b, 2026, 11, 27, 12, 0, 0, 5);
          c.fail_wr_at = 0;
          const bool held = c.r[0x1E] & RTCJ_RX_STOP;
          held_n += held;
          v = judge(&c, &u);
          HCHECK(!held || v == RTCJ_STOPPED, "F: write %d failing left the chip held and the judge said %d (must be STOPPED)", at, v);
          HCHECK(at < 5 ? !ok : ok, "F: write %d failing: the set said %s", at, ok ? "ok" : "failed");
      }
      HCHECK(held_n <= 1, "F: STOP was left on by %d failures (only the last write's own failure can)", held_n);
      c.r[0x1E] = 0; c.n_wr = 0; c.fail_wr_at = 1; c.fail_lands = true;   /* STOP on "failed", yet the chip took it */
      (void)rtcj_rx_set(&b, 2026, 11, 27, 12, 0, 0, 5); c.fail_wr_at = 0; c.fail_lands = false;
      HCHECK(!(c.r[0x1E] & RTCJ_RX_STOP), "F: a STOP-on write that failed but landed left the chip held");
    }
    printf("selftest-rx8130: F the setup's bits; a failed write never leaves a running time it cannot see\n");
    /* W: the wake alarm (director tab5off N): N minutes ahead of the chip's own time, whole minutes, the day of the month
       (across a month's end), AIE on and AF cleared; refused on a chip whose time is not to be trusted; the next boot's
       setup turns it off */
    chip_por(&c, 0); c.vdd = true; c.cap_v = 3;
    { rtcj_rx_bus_t b = { chip_rd, chip_wr, &c }; int c1; int64_t at = 0;
      rtcj_rx_set(&b, 2026, 11, 30, 23, 58, 30, 1); c.r[0x1D] |= 0x08;
      HCHECK(rtcj_rx_alarm(&b, 180, &at), "W: the alarm's writes");
      struct tm tm; time_t tt = (time_t)at; gmtime_r(&tt, &tm);
      HCHECK(at % 60 == 0 && at - c.t >= 180 * 60 && at - c.t < 181 * 60, "W: 180 min ahead in whole minutes (%lld s)", (long long)(at - c.t));
      HCHECK(tm.tm_mday == 1 && tm.tm_mon == 11 && c.r[0x17] == bcd(tm.tm_min) && c.r[0x18] == bcd(tm.tm_hour) && c.r[0x19] == bcd(1),
             "W: 2026-12-01 %02d:%02d in the registers (17 %02x 18 %02x 19 %02x)", tm.tm_hour, tm.tm_min, c.r[0x17], c.r[0x18], c.r[0x19]);
      HCHECK((c.r[0x1C] & 0x08) && (c.r[0x1E] & 0x08) && !(c.r[0x1D] & 0x08) && !(c.r[0x1E] & 0x40), "W: WADA, AIE on, AF cleared (1C %02x 1E %02x 1D %02x)", c.r[0x1C], c.r[0x1E], c.r[0x1D]);
      HCHECK(rtcj_rx_alarm(&b, 999999, &at) && at - c.t <= (int64_t)RTCJ_RX_ALARM_MAX * 60 + 60, "W: the alarm stays within %d days", RTCJ_RX_ALARM_MAX / 1440);
      rtcj_rx_setup(&b, &c1);
      HCHECK(!(c.r[0x1E] & 0x08), "W: the next boot's setup turns the alarm off");
      c.r[0x1D] |= RTCJ_RX_VLF; c.r[0x1E] = 0;
      HCHECK(!rtcj_rx_alarm(&b, 3, &at) && !(c.r[0x1E] & 0x08), "W: a chip that lost its time is not armed");
      c.r[0x1D] &= ~RTCJ_RX_VLF; c.r[0x1E] = RTCJ_RX_STOP;
      HCHECK(!rtcj_rx_alarm(&b, 3, &at) && (c.r[0x1E] & RTCJ_RX_STOP), "W: a held chip is not armed, nor let go");
      printf("selftest-rx8130: W the wake alarm: 180 min ahead across the month's end, AIE on; refused on a chip that lost its time; off at the next boot\n"); }
    printf("selftest-rx8130: %s\n", g_fail ? "FAILED" : "ALL PASS");
    return g_fail ? 1 : 0;
}

/* a pack shown: its steady readings first (GAUGE_2S_CONFIRM with current through it, GAUGE_2S_REST_CONFIRM with none) */
static void prime(gauge_2s_t *g, int mv, int ma) { for (int k = 0; k < GAUGE_2S_REST_CONFIRM && !g->have; k++) gauge_2s_feed(g, mv, ma, 1, k ? 1 : 0); }
static int selftest_gauge2s(void) {
    g_fail = 0;
    /* G */
    HCHECK(gauge_2s_pct(6600, 0) == 0 && gauge_2s_pct(8300, 0) == 100 && gauge_2s_pct(8400, 0) == 100 && gauge_2s_pct(6000, 0) == 0, "G: the ends");
    float last = -1; bool up = true;
    for (int mv = 6500; mv <= 8400; mv += 10) { float p = gauge_2s_pct(mv, 0); if (p < last) up = false; last = p; }
    HCHECK(up, "G: the curve falls somewhere");
    int low_mv = 0; for (int mv = 6600; mv <= 8300; mv += 5) if (gauge_2s_pct(mv, 0) <= 10.0f) low_mv = mv;
    const int low_load = low_mv - 300 * GAUGE_2S_R_MOHM / 1000;   /* the terminal voltage at 10% with the tank's ~300 mA */
    HCHECK(low_mv >= 7000 && low_mv <= 7200 && low_load > 6400, "G: LOW BATTERY at %d mV at rest, %d under load (the board cuts at 6000)", low_mv, low_load);
    printf("selftest-gauge2s: G 0%% 6.60 V, 50%% %.2f V, 100%% 8.30 V; LOW BATTERY (10%%) at %.2f V (%.2f V under 300 mA; the board cuts at 6.0)\n",
           ({ int m = 6600; while (gauge_2s_pct(m, 0) < 50) m += 5; m; }) / 1000.0, low_mv / 1000.0, low_load / 1000.0);
    /* H */
    gauge_2s_t g; memset(&g, 0, sizeof g);
    const int nopack[] = { 0, 40, 3100, 5400, 9200, 12600 };
    for (int k = 0; k < 6; k++) HCHECK(!gauge_2s_feed(&g, nopack[k], 0, 1, 1) && !g.have, "H: %d mV must read as NO battery", nopack[k]);
    memset(&g, 0, sizeof g); prime(&g, 6700, -300);
    HCHECK(g.have && g.pct < 3, "H: a nearly flat pack reads as one (%.1f%%)", g.pct);
    printf("selftest-gauge2s: H no pack, a cut-off pack, 12.6 V: no meter; a flat pack: %.0f%%\n", g.pct);
    /* I */
    HCHECK(gauge_2s_state(7800, 800) == BAT_CHARGING && gauge_2s_state(7400, -250) == BAT_ON_BATTERY && gauge_2s_state(8350, 0) == BAT_FULL
           && gauge_2s_state(8350, -10) == BAT_FULL && gauge_2s_state(7900, 5) == BAT_PLUGGED, "I: the states");
    /* J */
    memset(&g, 0, sizeof g);
    prime(&g, 7700, -300);
    float p0 = g.pct, prev = g.pct; bool fell = true, smooth = true;
    for (int s = 0; s < 3600; s++) {
        const int mv = 7700 - s / 6 + ((s / 7) % 2 ? 40 : 0);           /* draining, the load and the voltage bouncing */
        const int ma = (s / 7) % 2 ? -150 : -300;
        gauge_2s_feed(&g, mv, ma, 1, 1);
        if (g.pct > prev + 1e-4f) fell = false;
        if (prev - g.pct > 1.0f) smooth = false;
        prev = g.pct;
    }
    HCHECK(fell, "J: on battery the percent rose");
    HCHECK(smooth && g.pct < p0, "J: the fall jumped by more than 1%% in a second, or did not fall (%.1f -> %.1f)", p0, g.pct);
    gauge_2s_feed(&g, 8100, -300, 1, 1); HCHECK(g.pct <= prev, "J: a voltage jump on battery lifts nothing");
    for (int s = 0; s < 1200; s++) gauge_2s_feed(&g, 8400, 900, 1, 1);
    HCHECK(g.state == BAT_CHARGING && g.pct <= 99, "J: charging at 8.4 V reads %.1f%% %d (full is the charger's word)", g.pct, g.state);
    gauge_2s_feed(&g, 8380, 0, 1, 1); gauge_2s_feed(&g, 8380, 0, 1, 1);   /* (a new state: two readings) */
    HCHECK(g.state == BAT_FULL && g.pct == 100, "J: the charger done: FULL 100 (%.1f, %d)", g.pct, g.state);
    printf("selftest-gauge2s: J an hour on battery %.0f%% -> %.0f%%, never up; charging stops at 99, FULL is 100\n", p0, prev);
    /* S: the steadiness */
    memset(&g, 0, sizeof g);
    for (int k = 0; k < 30; k++) gauge_2s_feed(&g, 7500, -300, 1, 1);
    { const float was = g.pct;
      HCHECK(gauge_2s_feed(&g, 0, 0, 1, 1) && g.have && g.pct == was, "S: one 0 mV read hid the meter or moved it");
      gauge_2s_feed(&g, 7600, -100, 1, 1);
      HCHECK(g.pct <= was && g.state == BAT_ON_BATTERY, "S: after a bad read the percent rose (%.1f -> %.1f)", was, g.pct);
      gauge_2s_feed(&g, 7600, -5, 1, 1);
      HCHECK(g.state == BAT_ON_BATTERY, "S: one reading of 5 mA out flipped ON BATTERY to %d", g.state);
      gauge_2s_feed(&g, 7600, -300, 1, 1);
      for (int k = 0; k < 3; k++) gauge_2s_feed(&g, 0, 0, 1, 1);
      HCHECK(!g.have, "S: three readings with no pack hide the meter"); }
    memset(&g, 0, sizeof g);
    prime(&g, 8380, 0);
    int flips = 0, prev_st = g.state;
    for (int s2 = 0; s2 < 600; s2++) { gauge_2s_feed(&g, 8100 + (s2 % 3 ? -15 : 15), (s2 % 5) - 2, 1, 1); flips += g.state != prev_st; prev_st = g.state; }
    HCHECK(flips == 0 && g.state == BAT_FULL && g.pct == 100, "S: a pack resting at 8.1 V flipped %d times (now %d, %.0f%%)", flips, g.state, g.pct);
    for (int s2 = 0; s2 < 5; s2++) gauge_2s_feed(&g, 7900, 0, 1, 1);
    HCHECK(g.state == BAT_PLUGGED && g.pct < 100, "S: below the charger's restart FULL gives way to PLUGGED (%d, %.0f%%)", g.state, g.pct);
    /* N: no pack on the cable (Strato's Tab5, 11-27: the charger cycling, 8.38 / 4.16 V at 0 mA): never a meter */
    { static const int seen[] = { 8381, 4157, 8381, 8382, 8381, 8382, 4158, 8381, 8382, 8382, 8383, 4158, 8381, 8382, 8382, 4161, 4158, 8382, 8382, 8382 };
      memset(&g, 0, sizeof g); int shown = 0;
      for (int r = 0; r < 6; r++) for (int k = 0; k < 20; k++) shown += gauge_2s_feed(&g, seen[k], k == 12 ? 1 : 0, 1, 1);
      HCHECK(shown == 0, "N: the charger cycling with no pack showed a meter %d times in 120 s", shown);
      memset(&g, 0, sizeof g); int first = -1;
      for (int k = 0; k < 300 && first < 0; k++) if (gauge_2s_feed(&g, 8340, 0, 1, 1)) first = k + 1;
      HCHECK(first == GAUGE_2S_REST_CONFIRM, "N: a real pack resting full shows after %d readings (got %d)", GAUGE_2S_REST_CONFIRM, first);
      gauge_2s_feed(&g, 4150, 0, 1, 1);
      HCHECK(!g.have, "N: on the cable, one reading out of a pack's range hides it (the pack pulled out)");
      printf("selftest-gauge2s: N the charger cycling with no pack (Strato's Tab5): no meter in 120 s; a real pack resting full shows after %d s\n", first); }
    /* L: a charger whose high phase runs longer (the integration review): 20 and 60 readings high at 8.38 V and 0 mA, then
       a few low, BAT_STAT toggling at each edge (or not read at all): never a meter in 10 minutes. A pack put in then takes
       charge and shows; a pack on battery from the start shows at once */
    { const int highs[] = { 20, 60, 110 }; int worst = 0;
      for (int h = 0; h < 3; h++) for (int rd = 0; rd < 2; rd++) {
          memset(&g, 0, sizeof g); int shown = 0, t = 0, st = 1;
          while (t < 600) {
              for (int k = 0; k < highs[h] && t < 600; k++, t++) shown += gauge_2s_feed(&g, 8381 + (k & 1), 0, rd ? -1 : st, 1);
              st ^= 1;
              for (int k = 0; k < 3 && t < 600; k++, t++) shown += gauge_2s_feed(&g, 4157, 0, rd ? -1 : st, 1);
              st ^= 1;
          }
          if (shown > worst) worst = shown;
          HCHECK(shown == 0, "L: high phase %d s (BAT_STAT %s): a meter %d times in 10 min", highs[h], rd ? "not read" : "toggling", shown);
      }
      memset(&g, 0, sizeof g); int shown = 0;                       /* BAT_STAT alone toggling at 8.38 V, no jump, no current */
      for (int t = 0; t < 600; t++) shown += gauge_2s_feed(&g, 8381, 0, (t / 30) & 1, 1);
      HCHECK(shown == 0, "L: BAT_STAT toggling every 30 s with no current showed a meter %d times", shown);
      int first = -1;                                               /* ... then a pack put in: the charger feeds it */
      for (int k = 0; k < 60 && first < 0; k++) if (gauge_2s_feed(&g, 7600, 700, 1, 1)) first = k + 1;
      HCHECK(first > 0 && first <= GAUGE_2S_CONFIRM + 1, "L: a pack taking charge after the cycling showed after %d readings", first);
      memset(&g, 0, sizeof g); first = -1;
      for (int k = 0; k < 60 && first < 0; k++) if (gauge_2s_feed(&g, 7400, -300, 1, 1)) first = k + 1;
      HCHECK(first == GAUGE_2S_CONFIRM, "L: a pack on battery showed after %d readings (want %d)", first, GAUGE_2S_CONFIRM);
      printf("selftest-gauge2s: L the charger's high phase 20/60/110 s, BAT_STAT toggling or unread: no meter in 10 min; a pack taking charge shows after %d s\n", GAUGE_2S_CONFIRM); }
    printf("selftest-gauge2s: S one bad read, one odd current: nothing moves; FULL at 8.1 V holds 10 min without a flicker\n");
    /* U: THE CARRY into update mode (0.4.5). Update mode reads the gauge once, at its start: a fresh gauge's first reading
       shows no pack (the bug: PLUG IN FIRST never applied on the Tab5); the carried one shows the pack at that first read */
    { gauge_2s_t t, u; gauge_2s_carry_t c; memset(&t, 0, sizeof t); prime(&t, 7050, -300);
      memset(&u, 0, sizeof u);
      HCHECK(!gauge_2s_feed(&u, 7050, -300, 1, 0), "U: (the old way) a fresh gauge's first reading shows no pack");
      gauge_2s_carry_put(&c, &t); memset(&u, 0, sizeof u);
      HCHECK(gauge_2s_carry_take(&c, &u) && gauge_2s_feed(&u, 7050, -300, 1, 0) && u.state == BAT_ON_BATTERY && fabsf(u.pct - t.pct) < 0.01f,
             "U: carried, the first reading shows the pack ON BATTERY at %.1f%% (was %.1f%%)", u.pct, t.pct);
      HCHECK(!BAT_ON_POWER(u.state) && u.pct < UPD_BATTERY_MIN_PCT, "U: ... low enough for PLUG IN FIRST (%.1f%% < %d)", u.pct, UPD_BATTERY_MIN_PCT);
      memset(&u, 0, sizeof u);
      HCHECK(!gauge_2s_carry_take(&c, &u) && !u.have, "U: the carry is good for one boot only");
      gauge_2s_carry_put(&c, &t); c.g.pct += 1;
      HCHECK(!gauge_2s_carry_take(&c, &u) && !u.have, "U: a carry its check word does not fit is no carry");
      memset(&c, 0xA5, sizeof c);
      HCHECK(!gauge_2s_carry_take(&c, &u) && !u.have, "U: a power-on's noise is no carry");
      gauge_2s_t none; memset(&none, 0, sizeof none); gauge_2s_carry_put(&c, &none);
      HCHECK(!gauge_2s_carry_take(&c, &u), "U: a gauge with no pack shown carries nothing");
      printf("selftest-gauge2s: U the carry into update mode: the pack shown at update mode's one read (%.0f%%); once only; noise and a bad check word refused\n", t.pct); }
    /* K */
    HCHECK(gauge_2s_bus_mv(0x1770) == 7500 && gauge_2s_bus_mv(0) == 0, "K: bus 0x1770 = 7500 mV (%d)", gauge_2s_bus_mv(0x1770));
    HCHECK(gauge_2s_ma((uint16_t)(int16_t)-1600) == 800 && gauge_2s_ma(600) == -300, "K: the shunt: -1600 = +800 mA in, 600 = 300 mA out");
    printf("selftest-gauge2s: %s\n", g_fail ? "FAILED" : "ALL PASS");
    return g_fail ? 1 : 0;
}

int selftest_homepower(const char *which) {
    if (strcmp(which, "rx8130") == 0) return selftest_rx8130();
    return selftest_gauge2s();
}
