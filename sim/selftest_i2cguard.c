/* selftest_i2cguard.c - --selftest-i2cguard (0.4.4, the restarts after an I2C timeout): THE I2C BUS GUARD's rule
 * (firmware/main/i2c_guard_rule.h) - when a failed transaction is a held bus, when a recovery runs, how it backs off.
 *
 * It replays the watch's night of 11-24/25 (44abb1b8): 841 failed touch reads at 0x38 in 3 h 10 min, each with SDA read
 * low at once - 0.4.3's rule ran 671 recoveries, none of which freed the line. The replay runs it both ways the hold can
 * have been: short (the chip let go within a few ms: the codec came up 78 ms after one) and lasting (no clear frees it).
 *
 * The guard's loop is modeled as i2c_guard.c's end() and recover_locked() run it. The control: PT_I2C_OLDRULE=1 makes the
 * model decide by 0.4.3's rule (i2c_guard_should_recover_043) - the replay's limits must then FAIL (the Makefile runs it
 * and wants a failure). 0.4.5, the clears (section 9): PT_I2C_NOHOLDER=1 runs them without the touch chip's reset pin, as
 * 0.4.4 had them - 9b and 9e must then FAIL; PT_I2C_NOWAIT=1 pulses with no wait - 9f and 9i must then FAIL (the Makefile
 * checks exactly those). PT_I2C_BOOTSTUCK_ALL=1 refuses after a held boot on every board (65b9d9e9) - 9j must FAIL. */
#include "../firmware/main/i2c_guard_rule.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: i2cguard: " __VA_ARGS__); printf("\n"); fail++; } } while (0)

/* the model: one bus, the lines as the test says, the guard deciding */
typedef struct {
    i2c_guard_rule_t r;
    bool old;                   /* decide by 0.4.3's rule */
    int64_t old_last_rec;
    int recov, polls, refused, rests;
    bool stuck;                 /* the last recovery freed nothing */
} model_t;
static void m_init(model_t *m, bool old) { i2c_guard_rule_init(&m->r); m->old = old; m->old_last_rec = -I2C_GUARD_GAP_US;
                                           m->recov = m->polls = m->refused = m->rests = 0; m->stuck = false; }
static void m_ok(model_t *m) { i2c_guard_rule_ok(&m->r); }
/* a failure at t: low = a line low at once; held = still low HOLD_US later; frees = a recovery would free it */
static void m_fail(model_t *m, int64_t t, uint8_t addr, bool tmo, bool low, bool held, bool frees) {
    if (m->old) {   /* 0.4.3: i2c_guard.c's end() before this branch */
        m->r.run++;
        if (i2c_guard_should_recover_043(low, false, m->r.run, t - m->old_last_rec)) { m->old_last_rec = t; m->recov++; if (frees) m->r.run = 0; }
        return;
    }
    const bool rest = i2c_guard_is_touch_rest(addr, tmo, low);
    if (rest) m->rests++;
    if (i2c_guard_rule_fail(&m->r, t, rest, low)) {
        m->polls++;
        const bool h = low && held;
        if (i2c_guard_rule_should_recover(&m->r, h)) {
            m->recov++;
            m->stuck = !frees && h;
            i2c_guard_rule_recovered(&m->r, t, h, frees || !h);
        }
    }
}
/* a transaction about to start, the line held now or not: the guard refuses it after a recovery that freed nothing */
static bool m_refuse(model_t *m, bool low_now) {
    if (m->old || !m->stuck) return false;
    if (!low_now) { m->stuck = false; return false; }
    m->refused++;
    return true;
}

static uint32_t lcg = 12345;
static int rnd(int lo, int hi) { lcg = lcg * 1103515245u + 12345u; return lo + (int)((lcg >> 8) % (uint32_t)(hi - lo + 1)); }

/* the watch's night: 841 failed touch reads (0x38, timeouts), the touch read ~20 times a second
   between them succeeding (the same chip: lines free again); 3 to 24 s apart, 13.5 s on average, as 841 in 3 h 10 min.
   hold: 0 short, 1 lasting (no clear frees it) */
static int replay(bool old, int hold, model_t *m) {
    m_init(m, old); lcg = 12345;
    int64_t t = 0;
    for (int i = 0; i < 841; i++) {
        t += (int64_t)rnd(3, 24) * 1000000;
        if (hold == 1 && m_refuse(m, true)) { m_fail(m, t, 0x38, true, true, true, false); continue; }
        m_fail(m, t, 0x38, true, true, hold == 1, hold == 0);
        if (hold == 0) m_ok(m);   /* the next read, 50 ms on: through */
    }
    return m->recov;
}

/* 0.4.5 THE CLEARS (i2c_guard_clears_run) on a model bus: who holds SDA, and what lets it go.
   MIDBYTE: a chip cut off mid-byte - the controller's reset or the nine clocks free it. TOUCH_HUNG: the watch's touch chip
   ignoring the clock (12-13, 12-14/15: SDA low through every clock and every chip restart) - its reset pin frees it, the
   line up while the chip is in reset. OTHER_HUNG: another chip the same way - nothing the guard has frees it. SELF_AT: a
   hold that lets go by itself at a given time (a short hold, or another chip ending its own). Model time in us.
   Controls: PT_I2C_NOHOLDER=1 runs the clears without the reset pin, as 0.4.4 - 9b and 9e must FAIL; PT_I2C_NOWAIT=1
   pulses at the first recovery and at boot with no wait - 9f and 9i must FAIL (a hold that would have let go by itself
   costs the keeper a press) */
enum { H_NONE, H_MIDBYTE, H_TOUCH_HUNG, H_OTHER_HUNG, H_SELF_AT };
typedef struct { int holder; int64_t release_at; int resets, softs, pulses; bool in_reset, go_at_sample; } bus_t;
static bus_t bus(int holder, int64_t release_at) { bus_t b = { holder, release_at, 0, 0, 0, false, false }; return b; }
static int64_t g_t;   /* the model's clock, us */
static bool b_low_now(bus_t *b) { if (b->holder == H_SELF_AT && g_t >= b->release_at) b->holder = H_NONE; return b->holder != H_NONE; }
static void b_reset(void *c) { bus_t *b = c; b->resets++; if (b->holder == H_MIDBYTE) b->holder = H_NONE; }
static void b_soft(void *c)  { bus_t *b = c; b->softs++; if (b->holder == H_MIDBYTE) b->holder = H_NONE; }
static void b_set(void *c, bool in_reset) { bus_t *b = c; b->in_reset = in_reset; if (in_reset) { b->pulses++; if (b->holder == H_TOUCH_HUNG) b->holder = H_NONE; } }
static void b_sleep(void *c, int us) { (void)c; g_t += us; }
static bool b_low(void *c) { bus_t *b = c; if (b->go_at_sample) { b->go_at_sample = false; b->holder = H_NONE; } return b_low_now(b); }   /* (go_at_sample: it lets go just as the line is read) */
static bool b_free(void *c, int us) {
    bus_t *b = c;
    if (!b_low_now(b)) return true;
    if (b->holder == H_SELF_AT && b->release_at <= g_t + us) { g_t = b->release_at; b->holder = H_NONE; return true; }
    g_t += us; return false;
}
static bool s_noholder, s_nowait;
static i2c_guard_clears_res_t clears(bus_t *b, bool may_pulse, int hold_wait_us, bool boot) {
    i2c_guard_clears_t o = { boot ? NULL : b_reset, b_soft, s_noholder || !may_pulse ? NULL : b_set, b_sleep, b_low, b_free,
                             s_nowait ? 0 : hold_wait_us, b };
    return i2c_guard_clears_run(&o);
}
static bool may(bool parked, bool stuck_before) { return i2c_guard_holder_may_pulse(true, parked, s_nowait || stuck_before); }
/* a run of the guard: a transaction every 50 ms for `secs` (from t0), the bus as `b` makes it; the recovery's pulse gated as
   i2c_guard.c's recover_locked gates it. Returns the transactions refused */
static long run_guard(model_t *m, bus_t *b, int64_t t0, double secs, int hang_kind, int64_t hang_at, int64_t release_at) {
    m_init(m, false);
    const int64_t step = 50000, end = t0 + (int64_t)(secs * 1e6);
    for (int64_t t = t0; t < end; t += step) {
        g_t = t;
        if (t == hang_at) { b->holder = hang_kind; b->release_at = release_at; }
        const bool low = b_low_now(b);
        m_refuse(m, low);                             /* (refused or not, a held line is a failure: end() runs the rule) */
        if (!low) { m_ok(m); continue; }
        if (i2c_guard_rule_fail(&m->r, t, false, true)) {
            m->polls++;
            if (i2c_guard_rule_should_recover(&m->r, true)) {
                m->recov++;
                const bool freed = clears(b, may(false, m->stuck), 0, false).flags & I2C_CLEAR_FREED;
                m->stuck = !freed;
                i2c_guard_rule_recovered(&m->r, t, true, freed);
            }
        }
    }
    return m->refused;
}
int selftest_i2cguard(void) {
    const bool control = getenv("PT_I2C_OLDRULE") && atoi(getenv("PT_I2C_OLDRULE"));
    model_t m;

    /* 1. a line low an instant after a failure, free 5 ms later: no recovery (the HOLD_US poll) */
    m_init(&m, control);
    m_fail(&m, 10000000, 0x34, false, true, false, true);
    CHECK(m.recov == 0, "a short hold (free within %d us) ran %d recoveries", I2C_GUARD_HOLD_US, m.recov);

    /* 2. a line still low after the poll: a recovery */
    m_init(&m, control);
    m_fail(&m, 10000000, 0x34, false, true, true, true);
    CHECK(m.recov == 1, "a held line ran %d recoveries, want 1", m.recov);

    /* 3. the FT3168's stretched reads (timeouts at 0x38, lines free): touch rests, never a run - 100 in a row */
    m_init(&m, control);
    for (int i = 0; i < 100; i++) m_fail(&m, 10000000 + (int64_t)i * 3000000, 0x38, true, false, false, true);
    CHECK(m.recov == 0, "100 touch rests in a row ran %d recoveries (they are the chip's own stretched reads)", m.recov);
    CHECK(control || m.rests == 100, "%d of 100 counted as touch rests", m.rests);
    /* ... but the same at another chip, or a NACK at 0x38, is a run */
    m_init(&m, control);
    for (int i = 0; i < I2C_GUARD_RUN; i++) m_fail(&m, 10000000 + i, 0x38, false, false, false, true);
    CHECK(m.recov == 1, "%d NACKs in a row at 0x38 ran %d recoveries, want 1", I2C_GUARD_RUN, m.recov);

    /* 4. a success between failures ends the run */
    m_init(&m, control);
    for (int i = 0; i < 20; i++) { m_fail(&m, 10000000 + (int64_t)i * 3000000, 0x5A, false, false, false, true); m_ok(&m); }
    CHECK(m.recov == 0, "failures with successes between ran %d recoveries", m.recov);

    /* 5. the back-off: a held line no recovery frees - the gaps double, 2 s to 10 min */
    m_init(&m, control);
    { int64_t t = 0, last = -1, gaps[16]; int ng = 0;
      for (int s = 0; s < 3 * 3600 && ng < 16; s++) {   /* a failure every second for three hours */
          t = (int64_t)s * 1000000; const int before = m.recov;
          m_fail(&m, t, 0x34, true, true, true, false);
          if (m.recov > before) { if (last >= 0) gaps[ng++] = (t - last) / 1000000; last = t; }
      }
      CHECK(ng >= 10, "%d recoveries in three hours of a held line", ng + 1);
      for (int i = 0; i < ng; i++) {   /* (the first ran at once, and doubled the gap to 4 s) */
          const int64_t dbl = (I2C_GUARD_GAP_US << (i + 1)) / 1000000, want = dbl > I2C_GUARD_GAP_MAX_US / 1000000 ? I2C_GUARD_GAP_MAX_US / 1000000 : dbl;
          CHECK(gaps[i] == want, "back-off gap %d: %lld s, want %lld s", i, (long long)gaps[i], (long long)want);
      }
      CHECK(ng < 1 || gaps[ng - 1] <= I2C_GUARD_GAP_MAX_US / 1000000, "the last gap %lld s is past the 10 min cap", (long long)(ng ? gaps[ng - 1] : 0)); }

    /* 6. a recovery that frees a held line keeps the gap; quiet for 10 min brings it back to 2 s */
    m_init(&m, control);
    for (int i = 0; i < 5; i++) m_fail(&m, (int64_t)i * 700000000, 0x34, true, true, true, false);   /* five useless ones, 700 s apart */
    CHECK(control || m.r.gap_us == 2 * I2C_GUARD_GAP_US, "after five recoveries 700 s apart (each past the quiet time): gap %lld s, want 4 (back to 2 s each time, then doubled once)", (long long)(m.r.gap_us / 1000000));
    m_init(&m, control);
    m_fail(&m, 10000000, 0x34, true, true, true, true);
    CHECK(control || m.r.gap_us == I2C_GUARD_GAP_US, "a recovery that freed the line doubled the gap (%lld s)", (long long)(m.r.gap_us / 1000000));

    /* 7. refused while held: after a recovery that freed nothing, no transaction goes into the held line, and the first
          with the line free again goes through */
    m_init(&m, control);
    m_fail(&m, 10000000, 0x34, true, true, true, false);
    CHECK(m_refuse(&m, true), "a transaction started into a line the recovery could not free");
    CHECK(!m_refuse(&m, false) && !m_refuse(&m, true), "the line free again: still refused");

    /* 8. THE REPLAY: the watch's night */
    { model_t a, b;
      const int short_hold = replay(control, 0, &a), lasting = replay(control, 1, &b);
      printf("i2cguard: the watch's night (841 failed touch reads, 3 h 10 min): %d recoveries if each hold was short, %d if it lasted (%d transactions refused); 0.4.3 ran 671\n",
             short_hold, lasting, b.refused);
      CHECK(short_hold == 0, "short holds: %d recoveries, want 0 (each let go within %d us)", short_hold, I2C_GUARD_HOLD_US);
      CHECK(lasting <= 30, "a lasting hold: %d recoveries in 3 h 10 min, want at most 30 (the back-off)", lasting); }

    /* 9. THE CLEARS (0.4.5) */
    s_noholder = getenv("PT_I2C_NOHOLDER") && atoi(getenv("PT_I2C_NOHOLDER"));
    s_nowait = getenv("PT_I2C_NOWAIT") && atoi(getenv("PT_I2C_NOWAIT"));
    { bus_t b; i2c_guard_clears_res_t r; g_t = 0;
      b = bus(H_MIDBYTE, 0); r = clears(&b, true, 0, false);
      CHECK((r.flags & I2C_CLEAR_FREED) && b.pulses == 0, "9a: a chip mid-byte: freed %d, the touch chip reset %d times (want freed, never reset)", !!(r.flags & I2C_CLEAR_FREED), b.pulses);
      b = bus(H_TOUCH_HUNG, 0); r = clears(&b, true, 0, false);
      CHECK((r.flags & I2C_CLEAR_FREED) && (r.flags & I2C_CLEAR_CREDIT), "9b: the touch chip ignoring the clock: freed %d, credited %d (the clears ran: reset %d, soft %d, touch reset %d)",
            !!(r.flags & I2C_CLEAR_FREED), !!(r.flags & I2C_CLEAR_CREDIT), b.resets, b.softs, b.pulses);
      CHECK(b.pulses <= 1 && b.resets == 1 && b.softs == 1 && !b.in_reset, "9b: the order: reset %d, soft %d, touch reset %d, left in reset %d (want 1, 1, at most once, let go)", b.resets, b.softs, b.pulses, b.in_reset);
      CHECK(s_noholder || (r.before == 1 && r.in_reset == 0 && r.after == 0), "9b: the samples %d %d %d, want low, free in reset, free", r.before, r.in_reset, r.after);
      b = bus(H_OTHER_HUNG, 0); r = clears(&b, true, 0, false);
      CHECK(!(r.flags & (I2C_CLEAR_FREED | I2C_CLEAR_CREDIT)), "9c: another chip ignoring the clock: said freed or credited the touch chip");
      CHECK(s_noholder || ((r.flags & I2C_CLEAR_HOLDER) && b.pulses == 1 && r.in_reset == 1 && r.after == 1), "9c: another chip: pulsed %d times, samples %d %d %d (want once, low low low)", b.pulses, r.before, r.in_reset, r.after);
      b = bus(H_NONE, 0); r = clears(&b, true, 0, false);
      CHECK((r.flags & I2C_CLEAR_FREED) && !(r.flags & (I2C_CLEAR_SOFT | I2C_CLEAR_HOLDER | I2C_CLEAR_SELF)), "9d: a free bus: the clears ran past the controller's reset (soft %d, touch %d)", !!(r.flags & I2C_CLEAR_SOFT), b.pulses);
      /* 9f: THE BOOT'S WAIT - a hold that lets go by itself 400 ms in: no pulse, not credited (the clocks first, then the wait) */
      g_t = 0; b = bus(H_SELF_AT, 400000); r = clears(&b, !s_noholder, I2C_GUARD_BOOT_HOLD_US, true);
      CHECK(s_noholder || ((r.flags & I2C_CLEAR_FREED) && b.pulses == 0 && !(r.flags & I2C_CLEAR_CREDIT)), "9f: a hold that let go by itself 400 ms into the boot's wait: pulsed %d times, credited %d (want none)", b.pulses, !!(r.flags & I2C_CLEAR_CREDIT));
      /* ... and the touch chip hung at boot: pulsed after the wait, credited */
      g_t = 0; b = bus(H_TOUCH_HUNG, 0); r = clears(&b, true, I2C_GUARD_BOOT_HOLD_US, true);
      CHECK(s_noholder || ((r.flags & I2C_CLEAR_CREDIT) && (s_nowait || g_t >= I2C_GUARD_BOOT_HOLD_US)), "9f: the touch chip hung at boot: credited %d after %lld us (want credited, after the %d us wait)",
            !!(r.flags & I2C_CLEAR_CREDIT), (long long)g_t, I2C_GUARD_BOOT_HOLD_US);
      /* 9g: ATTRIBUTION - a line that lets go by itself after the release (in the 5 ms wait): freed, NOT credited */
      g_t = 0; b = bus(H_SELF_AT, 2000 + I2C_GUARD_HOLDER_LOW_US + 2000); r = clears(&b, true, 0, true);   /* (the boot: 2 ms of clocks, the 10 ms low, 2 ms into the wait) */
      CHECK(s_noholder || ((r.flags & I2C_CLEAR_FREED) && (r.flags & I2C_CLEAR_SELF) && !(r.flags & I2C_CLEAR_CREDIT) && r.in_reset == 1),
            "9g: a line that let go after the release: freed %d, self %d, credited %d, in reset %d (want freed, self, not credited, low in reset)",
            !!(r.flags & I2C_CLEAR_FREED), !!(r.flags & I2C_CLEAR_SELF), !!(r.flags & I2C_CLEAR_CREDIT), r.in_reset);
      /* ... one that lets go just before the pulse (between the clocks' check and the sample): the chip is not pulsed */
      g_t = 0; b = bus(H_OTHER_HUNG, 0); b.go_at_sample = true; r = clears(&b, true, 0, false);
      CHECK(s_noholder || (b.pulses == 0 && (r.flags & I2C_CLEAR_FREED) && (r.flags & I2C_CLEAR_SELF)), "9g: a line free just before the pulse: pulsed %d times (want 0)", b.pulses); }
    /* 9h: THE DROWSE GATE - a chip its owner holds in reset is never pulsed; nor one whose hold has not outlived a recovery */
    CHECK(!i2c_guard_holder_may_pulse(true, true, true), "9h: the touch chip held in reset on purpose (the drowse) would be pulsed");
    CHECK(!i2c_guard_holder_may_pulse(false, false, true), "9h: a board with no pin would be pulsed");
    CHECK(s_nowait || !may(false, false), "9h: the first recovery of a hold would pulse");
    CHECK(i2c_guard_holder_may_pulse(true, false, true), "9h: a hold that outlived a recovery would not be pulsed");
    /* 9j: THE BOOT ON A BOARD WITH NO PIN (the 1.8, the pendant, the square) is 794222f7's step for step, whatever the bus:
          the clocks, then the first probe goes to the driver - no wait, no pulse, nothing refused. Control:
          PT_I2C_BOOTSTUCK_ALL=1 refuses after a held boot on every board, as 65b9d9e9 did - 9j must FAIL */
    { const bool all = getenv("PT_I2C_BOOTSTUCK_ALL") && atoi(getenv("PT_I2C_BOOTSTUCK_ALL"));
      for (int held = 0; held < 2; held++) for (int parked = 0; parked < 2; parked++) {
          char got[64], want[64];
          snprintf(want, sizeof want, "clocks probe->driver");                 /* 794222f7: i2c_guard_boot_clear, then probe_chips */
          const bool pulse = i2c_guard_boot_may_pulse(false, parked, held);
          const bool stuck = all ? held : i2c_guard_boot_leaves_stuck(false, held);
          snprintf(got, sizeof got, "clocks%s probe->%s", pulse ? " wait pulse" : "", stuck ? "REFUSED" : "driver");
          CHECK(!strcmp(got, want), "9j: a board with no pin, the bus %s%s: boot \"%s\", want 794222f7's \"%s\"", held ? "held" : "free", parked ? " (after a deep sleep)" : "", got, want);
      }
      /* ... and the watch still pulses and refuses after a held boot */
      CHECK(i2c_guard_boot_may_pulse(true, false, true) && i2c_guard_boot_leaves_stuck(true, true) && !i2c_guard_boot_may_pulse(true, true, true),
            "9j: the watch's boot: pulse %d, refuse %d, pulse after a deep sleep %d (want 1 1 0)", i2c_guard_boot_may_pulse(true, false, true),
            i2c_guard_boot_leaves_stuck(true, true), i2c_guard_boot_may_pulse(true, true, true)); }
    if (!control) { model_t m9; bus_t b9 = bus(H_NONE, 0);
      /* 9e: the watch's night of 12-14/15: the touch chip hung at hour 9, 18.5 h more */
      const int64_t hang = 9LL * 3600 * 1000000;
      const long refused = run_guard(&m9, &b9, 0, 9 * 3600 + 18.5 * 3600, H_TOUCH_HUNG, hang, 0);
      printf("i2cguard: the watch's night of 12-14/15 (the touch chip hung 18.5 h): %d recoveries, %ld transactions refused, the touch chip reset %d times; the watch refused 1,549,061 and was hard-rebooted\n",
             m9.recov, refused, b9.pulses);
      CHECK(b9.holder == H_NONE && m9.recov <= 2 && refused <= 2 * I2C_GUARD_GAP_US / 50000 + 1 && b9.pulses == 1,
            "9e: the hung touch chip: %d recoveries, %ld refused, %d pulses, the bus %s (want at most 2 recoveries, at most %lld refused - the 4 s before the second - one pulse, free)",
            m9.recov, refused, b9.pulses, b9.holder == H_NONE ? "free" : "STILL HELD", (long long)(2 * I2C_GUARD_GAP_US / 50000 + 1));
      /* 9i: a hold of 1 s in the run (past the 5 ms poll, short of the second recovery): let go by itself, never pulsed */
      b9 = bus(H_NONE, 0);
      run_guard(&m9, &b9, 0, 60, H_SELF_AT, 10LL * 1000000, 11LL * 1000000);
      CHECK(b9.pulses == 0 && b9.holder == H_NONE, "9i: a 1 s hold in the run: the touch chip pulsed %d times (want 0: it let go by itself, a press kept)", b9.pulses); }
    printf("i2cguard: %s (%d failures)%s\n", fail ? "FAILED" : "all checks pass", fail, control ? " [CONTROL: 0.4.3's rule]" : s_noholder ? " [CONTROL: no touch reset]" : s_nowait ? " [CONTROL: no wait before the pulse]" : "");
    return fail ? 1 : 0;
}
