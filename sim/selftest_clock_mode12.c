/* selftest_clock_mode12.c - --selftest-clock-mode12 (0.4.4 audit CK-1 and its review): a PCF85063 left in 12-HOUR mode.
 *
 * A pretend chip: its registers (Control_1, the seven time registers), counting in whichever mode its 12_24 bit says - a
 * chip whose bit is cleared over 12-hour hours counts on from them read as 24-hour, as the real one does. Writes can be
 * refused, or refused yet taken. The boot is firmware's, step by step: rtc_port_init's 12-hour branch (rtcj_pcf_mode12_fix,
 * rtcj_mode12_clock, and the deep-sleep wake's write-back), its normal read (rtcj_one), net_clock_boot's gate (clock_gate +
 * clock_check, the save's stamp peeked), the sync (a first one: the rebase), the cold boot's seed (rtcj_seed_stamp) and
 * rtc_port_store (rtc_write: all seven registers) - the rest of main.c modeled line for line, as selftest_clock_check.c does.
 *
 * Every hour of a day; the run before (0.4.3) right or this chip misread; the soft restart (an update's install), then
 * a power cut, then the cold boots after - with the router up or gone, a first sync (netclk 0), the store refused, a
 * power cut on the TIME CHECK page before any store, the clear refused (and refused yet taken), and the deep-sleep wake
 * after a refused clear. No boot may live more than the real time away (+5 s); a boot that lives less must leave the
 * stretch owed (the next sync pays it). MODE12_TODAY=1 runs the 0.4.4 head as audited: red.
 * Round 2 (R2-PW-1, -2): a GOOD chip whose Control_1 reads come back acknowledged yet wrong (0xFF: a chip that stopped
 * driving; garbles), once, twice running or at every try, at a cold boot, a soft restart, a deep-sleep wake, then nights of
 * deep sleep and power cuts: the chip never left frozen (STOP, EXT_TEST - the pretend chip's time stands under them) or
 * 12-hour, nothing written over a byte no chip holds, CIE / CAP_SEL kept. A chip RC8 already left frozen: set going, its
 * time lost, the account as ever. Control_1 refused three times (RC9 then read 12-hour hours as 24) and at every try. A
 * good chip's boot is RC9's exactly - clock, registers, account - with one Control_1 read more and no write.
 * MODE12_RC9=1 runs RC9's Control_1 code (8d4ea98e): red.
 * Not reached: the I2C bus itself, esp_reset_reason, settimeofday, the network; the save's own writes (a save is its stamp). */
#define _DEFAULT_SOURCE
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "rtc_judge.h"
#include "clock_gate.h"

#define H 3600
static int s_fail, s_cases;
static bool s_today, s_v1;      /* MODE12_TODAY: the head as audited; MODE12_V1: the first fix (51d1604c: the kept clock dropped, the time not marked) */
static bool s_rc9;              /* MODE12_RC9: RC9's Control_1 (8d4ea98e: one acknowledged read trusted, the read byte written back with 12H off) */
#define M12_FAIL(...) do { printf("selftest-clock-mode12: FAIL - "); printf(__VA_ARGS__); printf("\n"); s_fail++; } while (0)

/* ---- the pretend chip ---- */
typedef struct {
    uint8_t ctl1, t[7];          /* Control_1; sec, min, hour, day, weekday, month, year (BCD) */
    int64_t at;                  /* real time the registers were last brought up to date */
    int fail_reg, fail_taken;    /* a write to this register refused (-1: none); fail_taken: refused, yet the chip took it */
    bool fail_always;            /* every write to it refused, every boot (a chip that will not take one) */
    int rd_fail;                 /* Control_1 reads refused this many times */
    bool cut_ctl1, cut;          /* the power cut as Control_1 is written (between the year's write and the bit's): the boot ends */
    int stores_refused;          /* rtc_port_store refused this many times */
    uint8_t gl[8]; int gl_n, gl_i;   /* (round 2, R2-PW-1) the next gl_n reads of Control_1 acknowledged yet wrong: gl[i] read, not the register */
    int c1_reads, c1_writes;     /* Control_1's reads and writes, counted */
} chip_t;
#define FROZEN (RTCJ_CTL1_STOP | RTCJ_CTL1_EXT_TEST)
static int64_t s_real;           /* the real time now */
static uint8_t bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static int unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }
static void encode(chip_t *c, int64_t u) {   /* u into the registers, in the chip's counting mode (the year kept if it is 2000: a marked chip) */
    time_t tt = (time_t)u; struct tm tm; gmtime_r(&tt, &tm);
    uint8_t h = bcd(tm.tm_hour);
    if (c->ctl1 & RTCJ_CTL1_12H) { int x = tm.tm_hour % 12; if (!x) x = 12; h = (uint8_t)(bcd(x) | (tm.tm_hour >= 12 ? 0x20 : 0)); }
    c->t[0] = bcd(tm.tm_sec); c->t[1] = bcd(tm.tm_min); c->t[2] = h; c->t[3] = bcd(tm.tm_mday);
    c->t[4] = (uint8_t)tm.tm_wday; c->t[5] = bcd(tm.tm_mon + 1); c->t[6] = bcd(tm.tm_year - 100);
}
static void tick(chip_t *c) {    /* the registers counted on to s_real, as the chip reads them in its mode */
    const int64_t dt = s_real - c->at; c->at = s_real;
    if (dt <= 0 || (c->ctl1 & FROZEN)) return;               /* (STOP holds the divider chain; EXT_TEST counts on CLKOUT's edges, none here: the time stands) */
    int hr;
    if (c->ctl1 & RTCJ_CTL1_12H) { int x = unbcd(c->t[2] & 0x1f) % 12; hr = x + ((c->t[2] & 0x20) ? 12 : 0); }
    else hr = unbcd(c->t[2] & 0x3f);
    if (hr > 23) return;                                     /* (a value it cannot count from: stuck, as the date check reads it) */
    const int y = 2000 + unbcd(c->t[6]), mo = unbcd(c->t[5] & 0x1f), d = unbcd(c->t[3] & 0x3f);
    if (mo < 1 || mo > 12 || d < 1) return;
    const bool marked = c->t[6] == 0x00;
    int64_t u = rtcj_days(y, mo, d) * 86400 + hr * 3600 + unbcd(c->t[1] & 0x7f) * 60 + unbcd(c->t[0] & 0x7f) + dt;
    encode(c, u);
    if (marked) c->t[6] = 0x00;                              /* (a chip marked 2000 counts on in 2000: the year carries only on New Year) */
}
static bool chip_rd(void *ctx, uint8_t reg, uint8_t *v, int n) {
    chip_t *c = ctx; tick(c);
    if (reg == 0) c->c1_reads++;
    if (reg == 0 && c->rd_fail > 0) { c->rd_fail--; return false; }
    for (int i = 0; i < n; i++) { const int r = reg + i; v[i] = r == 0 ? c->ctl1 : (r >= 4 && r <= 0x0A) ? c->t[r - 4] : 0; }
    if (reg == 0 && c->gl_i < c->gl_n) v[0] = c->gl[c->gl_i++];   /* (acknowledged, the byte wrong: the chip stopped driving, or a garble) */
    return true;
}
static bool chip_wr(void *ctx, uint8_t reg, const uint8_t *v, int n) {
    chip_t *c = ctx; tick(c);
    if (reg == 0) c->c1_writes++;
    if (reg == 0 && c->cut_ctl1) { c->cut_ctl1 = false; c->cut = true; return false; }
    const bool refuse = reg == c->fail_reg;
    if (refuse && !c->fail_always) c->fail_reg = -1;         /* (refused once) */
    if (refuse && !c->fail_taken) return false;
    for (int i = 0; i < n; i++) { const int r = reg + i; if (r == 0) c->ctl1 = (uint8_t)(v[i] & ~RTCJ_CTL1_NEVER); else if (r >= 4 && r <= 0x0A) c->t[r - 4] = v[i]; }
    return !refuse;                                          /* (Control_1's unused bits and SR are not kept: they read 0) */
}
static bool chip_store(chip_t *c, int64_t u) {               /* rtc_port_store: rtc_write, the seven registers in 24-hour BCD */
    if (c->stores_refused > 0) { c->stores_refused--; return false; }
    tick(c);
    const uint8_t keep = c->ctl1; c->ctl1 &= (uint8_t)~RTCJ_CTL1_12H;   /* (the store's BCD is 24-hour whatever the bit: encode as such) */
    encode(c, u); c->ctl1 = keep;
    return true;
}

/* ---- the board ---- */
typedef struct {
    int64_t clock;               /* the system clock (0 = unset) */
    int64_t save;                /* the last save's stamp */
    bool netclk, netok, owed;    /* NVS netclk, netok; netlag 1 */
    double lived_h, real0;       /* the tank's account: hours lived since the first save; the real time of that save */
    bool excused;                /* a shortfall the firmware means: a FIRST sync's jump (nothing lived), an unread chip's seed (owes nothing) */
    double ahead_h;              /* the run before's clock ahead of real time (already lived then: paid back by the first right clock) */
} board_t;
enum { B_COLD, B_SOFT, B_DEEP };
typedef struct { bool router, cut_on_check, today; } env_t;

/* RC9's rtcj_pcf_mode12_fix (8d4ea98e), word for word: the run MODE12_RC9=1 must go red */
static int rc9_mode12_fix(const rtcj_rx_bus_t *b, uint8_t *c1_out) {
    uint8_t c1 = 0;
    int tries = 0;
    while (!b->rd(b->ctx, RTCJ_PCF_CTL1, &c1, 1)) if (++tries >= 3) return RTCJ_M12_NONE;
    if (!(c1 & RTCJ_CTL1_12H)) return RTCJ_M12_NONE;
    if (c1_out) *c1_out = c1;
    const uint8_t y2000 = 0x00, c24 = (uint8_t)(c1 & ~RTCJ_CTL1_12H);
    if (!b->wr(b->ctx, RTCJ_PCF_YEARS, &y2000, 1)) return RTCJ_M12_FAILED;
    if (!b->wr(b->ctx, RTCJ_PCF_CTL1, &c24, 1)) return RTCJ_M12_FAILED;
    return RTCJ_M12_CLEARED;
}

/* one boot, firmware's order. Returns the hours lived at this boot (the clock the load sees minus the save), -1 if cut */
static double boot(board_t *b, chip_t *c, int kind, const env_t *e) {
    const rtcj_rx_bus_t bus = { chip_rd, chip_wr, c };
    bool stopped = false, unread = false;
    int64_t clock = kind == B_COLD ? 0 : b->clock;
    /* rtc_port_init */
    uint8_t c1 = 0;
    if (e->today) {                                          /* the head as audited: the bit cleared, nothing marked, the kept clock kept */
        chip_rd(c, 0, &c1, 1);
        if (c1 & RTCJ_CTL1_12H) { const uint8_t w = (uint8_t)(c1 & ~RTCJ_CTL1_12H); if (chip_wr(c, 0, &w, 1)) stopped = true; else unread = true; goto net; }
    } else if (s_v1) {
        chip_rd(c, 0, &c1, 1);
        if (c1 & RTCJ_CTL1_12H) { const uint8_t w = (uint8_t)(c1 & ~RTCJ_CTL1_12H); if (chip_wr(c, 0, &w, 1)) stopped = true; else unread = true;
                                  clock = rtcj_mode12_clock(clock, kind == B_DEEP); goto net; }
    } else {
        const int m12 = s_rc9 ? rc9_mode12_fix(&bus, &c1) : rtcj_pcf_mode12_fix(&bus, NULL, &c1);
        if (c->cut) { c->cut = false; return -1; }          /* (the power went between the two writes) */
        if (m12 == RTCJ_M12_UNREAD) { unread = true; goto net; }   /* (the chip left, its time not read: the clock as the boot found it) */
        if (m12 != RTCJ_M12_NONE) {
            if (m12 == RTCJ_M12_CLEARED) stopped = true; else unread = true;
            const int64_t kept = clock;
            clock = rtcj_mode12_clock(kept, kind == B_DEEP);
            if (clock == kept && m12 == RTCJ_M12_CLEARED && kept > 1700000000 && rtcj_unix_sane(kept) && chip_store(c, kept)) stopped = false;
            goto net;
        }
    }
    {   uint8_t r[7]; chip_rd(c, 4, r, 7); int64_t u = 0;
        if (rtcj_one(r, &u) == RTCJ_OK) clock = u; else { stopped = true; if (kind == B_COLD) clock = 0; } }
net:;
    (void)stopped;
    /* net_clock_boot (a pocket board with a saved network) */
    const clock_gate_in_t g = { .rtc = 1, .real = b->netclk, .set = clock != 0, .ok_before = b->netok,
                                .lag = b->owed ? CLOCK_LAG_OWED : CLOCK_LAG_NONE, .gave = 0, .missed = 0 };
    const int64_t saved_u = g.set ? b->save : 0;
    const clock_gate_t d = clock_check(clock_gate(&g), &g, (long long)(clock - saved_u), saved_u > 0);
    const bool asked = d != CLOCK_SKIP_GOOD && d != CLOCK_SKIP_RAN && d != CLOCK_SKIP_GAVE_UP;
    if (asked && e->cut_on_check) return -1;                 /* the power cut on WAKING UP / CHECKING THE TIME: nothing written after it */
    bool rebase = false;
    if (unread && clock == 0 && kind != B_DEEP) b->excused = true;   /* (the seed below owes nothing for a chip not written: main.c's rule) */
    if (asked && e->router) {
        if (b->netclk) { clock = s_real; if (chip_store(c, clock)) b->owed = false; b->netok = true; }
        else { rebase = true; b->netok = true; }             /* the FIRST sync: the clock moves after the load, nothing lived */
    } else if (asked) b->netok = false;
    double lived;
    if (kind == B_DEEP) lived = clock && clock > b->save ? (clock - b->save) / 3600.0 : 0;   /* progression_wake (a wake with no clock lives nothing) */
    else {
        lived = clock && clock > b->save ? (clock - b->save) / 3600.0 : 0;   /* progression_boot (never less than nothing) */
        if (!clock) {                                        /* the seed: the save's stamp, owed */
            clock = rtcj_seed_stamp(b->save);
            if (!unread) { b->owed = true; chip_store(c, clock); }
        }
    }
    if (rebase) { clock = s_real; if (chip_store(c, clock)) b->owed = false; b->netclk = true; b->excused = true; }
    b->clock = clock;
    return lived;
}

#define SLACK_H (5.0 / 3600)
static void after_boot(const char *what, double lived, board_t *b) {   /* the account after a boot: never more lived than real time */
    s_cases++;
    if (lived > 0) b->lived_h += lived;
    const double real_h = (s_real - b->real0) / 3600.0;
    if (b->lived_h > real_h + SLACK_H) M12_FAIL("%s: %.2f h lived in all for %.2f h of real time", what, b->lived_h, real_h);
}
static void run_a_minute(board_t *b) { b->clock += 60; s_real += 60; b->lived_h += 60 / 3600.0; b->save = b->clock; }
static void at_the_end(const char *what, const board_t *b) {   /* less lived only with the stretch owed, or as the firmware means it */
    const double real_h = (s_real - b->real0) / 3600.0;
    if (b->lived_h < real_h - b->ahead_h - SLACK_H && !b->owed && !b->excused)
        M12_FAIL("%s: %.2f h lived in all for %.2f h of real time, and nothing owed", what, b->lived_h, real_h);
}

/* the scenario: the 0.4.3 run (its clock right or misread) saves and installs 0.4.4; the soft restart; a minute of
   running; then a power cut of two hours and the cold boot after it, a minute, a cut of an hour and the next */
static void scenario(int hour, bool misread, bool router, bool netclk, int store_refused, bool cut_on_check, int clear_fail) {
    chip_t c; memset(&c, 0, sizeof c); c.fail_reg = -1;
    c.ctl1 = RTCJ_CTL1_12H;
    s_real = rtcj_days(2026, 11, 21) * 86400 + hour * H + 15 * 60;
    encode(&c, s_real); c.at = s_real;
    board_t b; memset(&b, 0, sizeof b);
    {   uint8_t r[7]; memcpy(r, c.t, 7); int64_t u = 0;     /* the run before: its clock (a sync, or this chip read as 24-hour) */
        b.clock = misread && rtcj_one(r, &u) == RTCJ_OK ? u : s_real; }
    if (misread && b.clock == s_real) return;                /* (an hour 0.4.3 reads right or not at all: the right case covers it) */
    b.ahead_h = (b.clock - s_real) / 3600.0;
    s_real -= 10; b.save = b.clock - 10; b.real0 = (double)s_real; s_real += 10;   /* the install's save, 10 s before its restart */
    b.netclk = netclk; b.netok = true;
    if (clear_fail >= 1 && clear_fail <= 3) { c.fail_reg = 0x00; c.fail_taken = clear_fail == 2; c.fail_always = clear_fail == 3; }
    if (clear_fail == 4) c.fail_reg = RTCJ_PCF_YEARS;        /* the year's write refused once */
    if (clear_fail == 5) c.cut_ctl1 = true;                  /* the power cut between the year's write and the bit's */
    if (clear_fail == 6) c.rd_fail = 2;                      /* Control_1's read refused twice (the third answers) */
    if (clear_fail == 7) c.rd_fail = 3;                      /* (R2-PW-2) refused three times: RC9 read the 12-hour registers as 24-hour */
    if (clear_fail == 8) c.rd_fail = 5;                      /* refused at every try: the time not read at this boot */
    c.stores_refused = store_refused;
    char what[220];
    snprintf(what, sizeof what, "%02d:15, the run before %s, router %s, netclk %d, a store refused %d%s%s", hour, misread ? "misread" : "right",
             router ? "up" : "gone", netclk, store_refused, cut_on_check ? ", cut on the check" : "",
             clear_fail == 1 ? ", the clear refused once" : clear_fail == 2 ? ", the clear refused yet taken" : clear_fail == 3 ? ", the clear always refused" : clear_fail == 4 ? ", the year's write refused" :
             clear_fail == 5 ? ", a power cut between the two writes" : clear_fail == 6 ? ", Control_1's read refused twice" :
             clear_fail == 7 ? ", Control_1's read refused three times" : clear_fail == 8 ? ", Control_1's read refused at every try" : "");
    s_real += 5;
    const env_t e = { router, cut_on_check, s_today };
    const double l0 = boot(&b, &c, B_SOFT, &e);
    if (l0 >= 0) { after_boot(what, l0, &b); run_a_minute(&b); }
    const env_t e2 = { router, false, s_today };
    for (int k = 0; k < 2; k++) {                            /* the power cuts and the mornings after */
        s_real += k ? H : 2 * H; b.clock = 0;
        after_boot(what, boot(&b, &c, B_COLD, &e2), &b);
        run_a_minute(&b);
    }
    at_the_end(what, &b);
}
/* the review's deep-sleep case: the clear refused at a cold boot (the clock seeded from the save; the chip not written), the
   run deep-sleeps, the wake clears the bit and keeps its clock (written into the chip now), then a power cut and the morning */
static void deep_case(int hour, bool router) {
    chip_t c; memset(&c, 0, sizeof c); c.fail_reg = 0x00;
    c.ctl1 = RTCJ_CTL1_12H;
    s_real = rtcj_days(2026, 11, 21) * 86400 + hour * H + 15 * 60;
    encode(&c, s_real); c.at = s_real;
    board_t b; memset(&b, 0, sizeof b);
    b.save = s_real - 30 * 60; b.real0 = (double)(s_real - 30 * 60); b.netclk = true; b.netok = true;
    char what[200]; snprintf(what, sizeof what, "%02d:15, the clear refused at a cold boot, then a deep-sleep wake, then a power cut (router %s)", hour, router ? "up" : "gone");
    const env_t e = { false, false, s_today };
    after_boot(what, boot(&b, &c, B_COLD, &e), &b);          /* (after a 30 min cut: the clear refused - the chip unread, the clock seeded) */
    run_a_minute(&b);
    s_real += H; b.clock += H;                                /* an hour of deep sleep: the ESP32's clock runs on */
    const env_t ew = { router, false, s_today };
    after_boot(what, boot(&b, &c, B_DEEP, &ew), &b);
    run_a_minute(&b);
    s_real += 3 * H; b.clock = 0;                             /* the power cut, three hours */
    after_boot(what, boot(&b, &c, B_COLD, &ew), &b);
    at_the_end(what, &b);
}

/* ---- round 2 (R2-PW-1): a GOOD chip (24-hour, running) whose Control_1 reads come back wrong, k reads running, at the
   first boot of the run (cold after a cut, an update's soft restart, a deep-sleep wake); then nights of deep sleep and
   power cuts. The chip must be running at the end, CIE and CAP_SEL as they were, and the account as ever ---- */
static void chip_ends_right(const char *what, const chip_t *c, uint8_t ctl1_was, bool keep_checked) {
    if (c->ctl1 & FROZEN) M12_FAIL("%s: the chip left STOPPED for good (Control_1 0x%02x)", what, c->ctl1);
    if (c->ctl1 & RTCJ_CTL1_12H) M12_FAIL("%s: the chip left in 12-hour mode (Control_1 0x%02x)", what, c->ctl1);
    /* (CIE / CAP_SEL are written back as the two agreeing reads gave them: one wrong read, then the chip's own twice, keeps
       them; the SAME wrong byte read twice running is taken as the chip's - its CIE / CAP_SEL then written, the chip running) */
    if (keep_checked && (c->ctl1 & RTCJ_CTL1_KEEP) != (ctl1_was & RTCJ_CTL1_KEEP)) M12_FAIL("%s: CIE / CAP_SEL changed (0x%02x, was 0x%02x)", what, c->ctl1, ctl1_was);
}
static void nights(const char *what, board_t *b, chip_t *c, bool router) {
    const env_t e = { router, false, false };
    for (int k = 0; k < 2; k++) {
        s_real += 8 * H; b->clock += 8 * H;                   /* a night of deep sleep: the ESP32's clock runs on */
        after_boot(what, boot(b, c, B_DEEP, &e), b); run_a_minute(b);
        s_real += 2 * H; b->clock = 0;                        /* a power cut of two hours */
        after_boot(what, boot(b, c, B_COLD, &e), b); run_a_minute(b);
    }
}
static const char *kind_name(int k) { return k == B_COLD ? "a cold boot" : k == B_SOFT ? "a soft restart" : "a deep-sleep wake"; }
static void glitch_case(int hour, int kind, uint8_t g, int k, uint8_t ctl1, bool router) {
    chip_t c; memset(&c, 0, sizeof c); c.fail_reg = -1; c.ctl1 = ctl1;
    s_real = rtcj_days(2026, 11, 21) * 86400 + hour * H + 15 * 60;
    encode(&c, s_real); c.at = s_real;
    board_t b; memset(&b, 0, sizeof b);
    b.clock = s_real; b.save = s_real - 30; b.real0 = (double)(s_real - 30); b.netclk = true; b.netok = true;
    for (int i = 0; i < k; i++) c.gl[i] = g;
    c.gl_n = k;
    char what[200]; snprintf(what, sizeof what, "%02d:15, a good chip (Control_1 0x%02x), %d read%s of 0x%02x at %s, router %s", hour, ctl1, k, k == 1 ? "" : "s", g, kind_name(kind), router ? "up" : "gone");
    if (kind == B_COLD) { s_real += 2 * H; b.clock = 0; } else if (kind == B_DEEP) { s_real += 8 * H; b.clock += 8 * H; } else { s_real += 5; b.clock += 5; }
    const env_t e = { router, false, false };
    after_boot(what, boot(&b, &c, kind, &e), &b); run_a_minute(&b);
    nights(what, &b, &c, router);
    if ((g & RTCJ_CTL1_NEVER) && c.c1_writes) M12_FAIL("%s: Control_1 written over a byte no chip holds", what);
    chip_ends_right(what, &c, ctl1, k == 1);
    at_the_end(what, &b);
}
/* a chip RC8 already left frozen (its write-back of a bad read: STOP, or STOP and EXT_TEST), its time standing since then.
   The next boot must set it going and take its time as lost; nothing after may live less than real time unowed */
static void frozen_case(int hour, int kind, uint8_t ctl1, bool router) {
    chip_t c; memset(&c, 0, sizeof c); c.fail_reg = -1; c.ctl1 = 0;
    s_real = rtcj_days(2026, 11, 21) * 86400 + hour * H + 15 * 60;
    encode(&c, s_real - 30 * H); c.at = s_real; c.ctl1 = ctl1;   /* (stood still 30 h) */
    board_t b; memset(&b, 0, sizeof b);
    b.clock = s_real; b.save = s_real - 30; b.real0 = (double)(s_real - 30); b.netclk = true; b.netok = true;
    char what[200]; snprintf(what, sizeof what, "%02d:15, a chip left frozen (Control_1 0x%02x), then %s, router %s", hour, ctl1, kind_name(kind), router ? "up" : "gone");
    if (kind == B_COLD) { s_real += 2 * H; b.clock = 0; } else if (kind == B_DEEP) { s_real += 8 * H; b.clock += 8 * H; } else { s_real += 5; b.clock += 5; }
    const env_t e = { router, false, false };
    after_boot(what, boot(&b, &c, kind, &e), &b); run_a_minute(&b);
    nights(what, &b, &c, router);
    chip_ends_right(what, &c, ctl1, true);
    at_the_end(what, &b);
}
/* a good chip with nothing wrong: the boot is RC9's exactly (the clock, the chip's registers, the account), one Control_1
   read more and no write - the blast radius of reading it twice at every boot */
static void good_chip_same(int hour, int kind, uint8_t ctl1) {
    chip_t c[2]; board_t b[2]; double lived[2]; int64_t real0 = 0;
    for (int v = 0; v < 2; v++) {
        memset(&c[v], 0, sizeof c[v]); c[v].fail_reg = -1; c[v].ctl1 = ctl1;
        s_real = rtcj_days(2026, 11, 21) * 86400 + hour * H + 15 * 60; real0 = s_real;
        encode(&c[v], s_real); c[v].at = s_real;
        memset(&b[v], 0, sizeof b[v]); b[v].clock = s_real; b[v].save = s_real - 30; b[v].real0 = (double)(s_real - 30); b[v].netclk = true; b[v].netok = true;
        if (kind == B_COLD) { s_real += 2 * H; b[v].clock = 0; } else if (kind == B_DEEP) { s_real += 8 * H; b[v].clock += 8 * H; } else { s_real += 5; b[v].clock += 5; }
        const bool keep = s_rc9; s_rc9 = v == 0;
        const env_t e = { true, false, false };
        lived[v] = boot(&b[v], &c[v], kind, &e);
        s_rc9 = keep;
    }
    (void)real0; s_cases++;
    char what[120]; snprintf(what, sizeof what, "%02d:15, a good chip (Control_1 0x%02x) at %s", hour, ctl1, kind_name(kind));
    if (lived[0] != lived[1] || b[0].clock != b[1].clock || b[0].owed != b[1].owed || b[0].netok != b[1].netok || b[0].excused != b[1].excused)
        M12_FAIL("%s: the boot differs from RC9's (lived %.4f / %.4f h, clock %lld / %lld)", what, lived[0], lived[1], (long long)b[0].clock, (long long)b[1].clock);
    if (memcmp(c[0].t, c[1].t, 7) || c[0].ctl1 != c[1].ctl1) M12_FAIL("%s: the chip's registers differ from RC9's", what);
    if (c[1].c1_writes || c[1].c1_reads != c[0].c1_reads + 1)
        M12_FAIL("%s: Control_1 read %d time%s and written %d (RC9: read %d): one read more, no write, is all it may cost", what, c[1].c1_reads, c[1].c1_reads == 1 ? "" : "s", c[1].c1_writes, c[0].c1_reads);
}

int selftest_clock_mode12(void) {
    s_today = getenv("MODE12_TODAY") && getenv("MODE12_TODAY")[0] == '1';
    s_v1 = getenv("MODE12_V1") && getenv("MODE12_V1")[0] == '1';
    s_rc9 = getenv("MODE12_RC9") && getenv("MODE12_RC9")[0] == '1';
    s_fail = s_cases = 0;
    for (int hour = 0; hour < 24; hour++) {
        for (int mis = 0; mis < 2; mis++) for (int net = 0; net < 2; net++) for (int nc = 0; nc < 2; nc++) {
            scenario(hour, mis, net, nc, 0, false, 0);
            scenario(hour, mis, net, nc, 1, false, 0);       /* the store refused once */
            scenario(hour, mis, net, nc, 0, true, 0);        /* a cut on the check page */
            scenario(hour, mis, net, nc, 0, false, 1);       /* the clear refused once */
            scenario(hour, mis, net, nc, 0, false, 2);       /* the clear refused, yet taken */
            scenario(hour, mis, net, nc, 0, false, 3);       /* the clear always refused (a chip that takes no write) */
            for (int f = 4; f <= 8; f++) scenario(hour, mis, net, nc, 0, false, f);   /* the year refused; a cut between the writes; Control_1's read refused */
        }
        deep_case(hour, false); deep_case(hour, true);
        static const uint8_t bad[] = { 0xFF, 0xFD, 0x22, 0x7F, 0xA2, 0x02, 0x20 };   /* (0xFF: a chip that stopped driving; the rest garbles) */
        static const uint8_t good[] = { 0x00, 0x01, 0x04, 0x05 };                  /* (CAP_SEL, CIE: as a board may have them) */
        for (int kind = B_COLD; kind <= B_DEEP; kind++) for (int net = 0; net < 2; net++) {
            for (unsigned i = 0; i < sizeof bad; i++) for (int k = 1; k <= 5; k += (k == 2 ? 3 : 1))   /* k 1, 2, 5 (five: every try the firmware makes) */
                glitch_case(hour, kind, bad[i], k, good[(hour + i) % 4], net);
            static const uint8_t frozen[] = { 0x20, 0xA0, 0xA5, 0x21, 0x22 };          /* (0x22: frozen and 12-hour) */
            for (unsigned i = 0; i < sizeof frozen; i++) frozen_case(hour, kind, frozen[i], net);
        }
        if (!s_rc9) for (int kind = B_COLD; kind <= B_DEEP; kind++) for (unsigned i = 0; i < sizeof good; i++) good_chip_same(hour, kind, good[i]);
    }
    if (rtcj_mode12_clock(1764000000, true) != 1764000000) M12_FAIL("a deep-sleep wake dropped its clock");
    if (rtcj_mode12_clock(1764000000, false) != 0) M12_FAIL("a soft restart kept its clock over a 12-hour chip");
    if (s_fail) { printf("selftest-clock-mode12: %d FAIL%s of %d (%s)\n", s_fail, s_fail == 1 ? "" : "S", s_cases, s_today ? "MODE12_TODAY: the 0.4.4 head as audited" : s_rc9 ? "MODE12_RC9: RC9's Control_1, 8d4ea98e" : s_v1 ? "MODE12_V1: the first fix, 51d1604c" : "the fix"); return 1; }
    printf("selftest-clock-mode12: OK - %d boots over a 12-hour chip (every hour; the run before right or misread; router up or gone; a first sync; a store refused; a cut on the check page; the clear refused, or refused yet taken; a deep-sleep wake after a refused clear; the year's write refused; a cut between the two writes; Control_1's read refused twice, three times, at every try; a good chip's Control_1 read wrong 1, 2 or 5 times at a cold boot, a soft restart, a deep-sleep wake; a chip RC8 left frozen; a good chip's boot as RC9's with one read more): the chip never left frozen or 12-hour, never more lived than real time, and less only with the stretch owed (or a first sync's jump, a chip that takes no write, a clock already ahead)%s\n",
           s_cases, s_today || s_rc9 || s_v1 ? " (an old head's switch set, yet green?)" : "");
    return 0;
}
