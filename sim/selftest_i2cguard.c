/* selftest_i2cguard.c - --selftest-i2cguard (0.4.4, the restarts after an I2C timeout): THE I2C BUS GUARD's rule
 * (firmware/main/i2c_guard_rule.h) - when a failed transaction is a held bus, when a recovery runs, how it backs off.
 *
 * It replays the watch's night of 11-24/25 (44abb1b8): 841 failed touch reads at 0x38 in 3 h 10 min, each with SDA read
 * low at once - 0.4.3's rule ran 671 recoveries, none of which freed the line. The replay runs it both ways the hold can
 * have been: short (the chip let go within a few ms: the codec came up 78 ms after one) and lasting (no clear frees it).
 *
 * The guard's loop is modeled as i2c_guard.c's end() and recover_locked() run it. The control: PT_I2C_OLDRULE=1 makes the
 * model decide by 0.4.3's rule (i2c_guard_should_recover_043) - the replay's limits must then FAIL (the Makefile runs it
 * and wants a failure). */
#include "../firmware/main/i2c_guard_rule.h"
#include <stdio.h>
#include <stdlib.h>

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

    printf("i2cguard: %s (%d failures)%s\n", fail ? "FAILED" : "all checks pass", fail, control ? " [CONTROL: 0.4.3's rule]" : "");
    return fail ? 1 : 0;
}
