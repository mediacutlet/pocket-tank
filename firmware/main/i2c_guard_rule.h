/* i2c_guard_rule.h - when the I2C bus guard (i2c_guard.h) calls a bus stuck and recovers it. Pure, so the host tests
 * it (sim/selftest_i2cguard.c, with the watch's night of 11-24/25 replayed through it).
 *
 * 0.4.4 (the watch's 671 useless recoveries, 11-24/25): a line read low an instant after a failure is not yet a held
 * bus - it is held only if still low I2C_GUARD_HOLD_US later; a recovery that did not free a held line (or that ran
 * on lines already free, for failures in a row) doubles the wait before the next, up to I2C_GUARD_GAP_MAX_US; the
 * wait comes back to I2C_GUARD_GAP_US only after that long with no recovery wanted.
 * 0.4.5: the clears themselves (i2c_guard_clears_run, below), the last of them a bus chip's own reset pin. */
#ifndef I2C_GUARD_RULE_H
#define I2C_GUARD_RULE_H
#include <stdbool.h>
#include <stdint.h>

#define I2C_GUARD_RUN        4              /* failures in a row, any chips, with no success between: the controller is wedged */
#define I2C_GUARD_GAP_US     2000000LL      /* the first wait between recoveries */
#define I2C_GUARD_GAP_MAX_US 600000000LL    /* ... doubled after each that freed nothing, to at most 10 min */
#define I2C_GUARD_HOLD_US    5000           /* a line still low this long after the failure is held (a chip lets go of a
                                               short hold by itself: the codec came up 78 ms after one, 11-24) */
#define I2C_GUARD_TOUCH_REST 0x38           /* the FT3168's reads that stretch past their 20 ms when it idles (11-02, the
                                               touch rest in touch_port_ft3168.c): counted apart, never a failure run */

typedef struct {
    int     run;            /* failures in a row (touch rests not counted) */
    int64_t gap_us;         /* the wait before the next recovery */
    int64_t last_rec_us;    /* when the last recovery ran */
    int64_t last_want_us;   /* when a recovery was last wanted (ran or not) */
} i2c_guard_rule_t;

static inline void i2c_guard_rule_init(i2c_guard_rule_t *g) {
    g->run = 0; g->gap_us = I2C_GUARD_GAP_US;
    g->last_rec_us = -I2C_GUARD_GAP_MAX_US; g->last_want_us = -I2C_GUARD_GAP_MAX_US;
}
static inline void i2c_guard_rule_ok(i2c_guard_rule_t *g) { g->run = 0; }

/* a touch rest: the FT3168's own stretched read (a timeout), the lines free again by the time it is seen */
static inline bool i2c_guard_is_touch_rest(uint8_t addr, bool timed_out, bool line_low) {
    return addr == I2C_GUARD_TOUCH_REST && timed_out && !line_low;
}

/* a failed transaction, the lines read at once (line_low: SDA or SCL low with the bus idle). True: look again
   (the HOLD_US poll) - a recovery is wanted and its wait is over. Cheap when false: no poll, no wait */
static inline bool i2c_guard_rule_fail(i2c_guard_rule_t *g, int64_t now_us, bool touch_rest, bool line_low) {
    if (!touch_rest) g->run++;
    if (!line_low && g->run < I2C_GUARD_RUN) return false;
    if (now_us - g->last_want_us > I2C_GUARD_GAP_MAX_US) g->gap_us = I2C_GUARD_GAP_US;   /* quiet that long: start over */
    g->last_want_us = now_us;
    return now_us - g->last_rec_us >= g->gap_us;
}

/* after the HOLD_US poll: recover? held = a line still low at its end */
static inline bool i2c_guard_rule_should_recover(const i2c_guard_rule_t *g, bool held) {
    return held || g->run >= I2C_GUARD_RUN;
}

/* a recovery ran: held = a line was held before it, freed = both lines high after it */
static inline void i2c_guard_rule_recovered(i2c_guard_rule_t *g, int64_t now_us, bool held, bool freed) {
    g->last_rec_us = now_us;
    g->run = 0;
    if (!(held && freed)) {                  /* it freed nothing (or had nothing to free): wait twice as long next time */
        g->gap_us *= 2;
        if (g->gap_us > I2C_GUARD_GAP_MAX_US) g->gap_us = I2C_GUARD_GAP_MAX_US;
    }
}

/* THE CLEARS, in order (0.4.5, the watch's dead bus of 12-13 and 12-14/15): the controller's bus reset; a line still
 * held, the software clear (nine clocks and a STOP); a line STILL held, and held long enough that it is no short hold
 * (below), the reset pin of a chip on the bus, where the board has one (the watch: its FT3168 touch chip, GPIO 9). Both
 * times the watch's SDA stayed low through every clock and every chip restart for hours: a chip that ignores the clock -
 * only its own reset or a power cut lets it go. A chip mid-byte lets go at the clocks, so the reset pin is only pulsed
 * when they did not free the line.
 *
 * WHO HELD IT (the review of 7e712f8a): the lines are read just before the pulse, at the end of its low phase with the
 * chip still in reset, and after the release. The chip is credited only if the line was low just before and high while
 * the chip was in reset (a chip in reset drives nothing: if the line came up then, the chip was holding it). Low before
 * and low in reset, free after: it let go by itself (another chip, or the hold's own end) - never credited. Free just
 * before: it let go by itself and the chip is not pulsed at all.
 *
 * NOT A SHORT HOLD: the chip answers nothing for ~300 ms after its reset (touch_port_ft3168.c), so a press would be
 * dropped. The pulse waits until the hold has outlived the wait: at boot the clear polls hold_wait_us (1 s) first; in the
 * run, the recovery pulses only when the recovery BEFORE it also left the line held (i2c_guard_holder_may_pulse - the
 * back-off's 4 s at least between them: the first recovery that freed nothing doubles its 2 s). The steps are the caller's (i2c_guard.c; the host test's model bus). */
typedef struct {
    void (*bus_reset)(void *c);           /* the controller's own reset and its clear (NULL: none - the boot, before the bus) */
    void (*soft_clear)(void *c);          /* the nine clocks and the STOP from the pins (NULL: none) */
    void (*holder_set)(void *c, bool in_reset);   /* a bus chip's reset pin asserted / let go (NULL: none, or not allowed now) */
    void (*sleep_us)(void *c, int us);    /* a wait (the reset's low phase) */
    bool (*low)(void *c);                 /* SDA or SCL low now */
    bool (*free_within)(void *c, int us); /* both lines high within us microseconds */
    int  hold_wait_us;                    /* the line held this long after the clocks before the chip is pulsed (0: at once) */
    void *c;
} i2c_guard_clears_t;
#define I2C_CLEAR_SOFT       0x01         /* the software clear ran */
#define I2C_CLEAR_HOLDER     0x02         /* the chip's reset was pulsed */
#define I2C_CLEAR_FREED      0x04         /* both lines high at the end */
#define I2C_CLEAR_CREDIT     0x08         /* ... and the chip in reset is what freed them (low before, high in reset) */
#define I2C_CLEAR_SELF       0x10         /* the line let go by itself, around the pulse or in the wait before it (no credit) */
#define I2C_GUARD_HOLDER_LOW_US  10000    /* the reset held low (the FT3168's, as touch_port_ft3168.c's init holds it) */
#define I2C_GUARD_HOLDER_WAIT_US 5000     /* the line let go within this after the reset */
#define I2C_GUARD_BOOT_HOLD_US   1000000  /* the boot's wait before the pulse (a short hold lets go by itself) */
typedef struct { int flags; int8_t before, in_reset, after; } i2c_guard_clears_res_t;   /* the samples: 1 a line low, 0 both high, -1 not read */
static inline i2c_guard_clears_res_t i2c_guard_clears_run(const i2c_guard_clears_t *o) {
    i2c_guard_clears_res_t r = { 0, -1, -1, -1 };
    if (o->bus_reset) o->bus_reset(o->c);
    bool freed = o->free_within(o->c, 1000);
    if (!freed && o->soft_clear) { r.flags |= I2C_CLEAR_SOFT; o->soft_clear(o->c); freed = o->free_within(o->c, 1000); }
    if (!freed && o->holder_set) {
        if (o->hold_wait_us > 0 && o->free_within(o->c, o->hold_wait_us)) { freed = true; r.flags |= I2C_CLEAR_SELF; }
        else {
            r.before = o->low(o->c);
            if (!r.before) { freed = true; r.flags |= I2C_CLEAR_SELF; }   /* (it let go just now: the chip is left alone) */
            else {
                r.flags |= I2C_CLEAR_HOLDER;
                o->holder_set(o->c, true);
                o->sleep_us(o->c, I2C_GUARD_HOLDER_LOW_US);
                r.in_reset = o->low(o->c);
                o->holder_set(o->c, false);
                freed = o->free_within(o->c, I2C_GUARD_HOLDER_WAIT_US);
                r.after = !freed;
                if (!r.in_reset) r.flags |= I2C_CLEAR_CREDIT;
                else if (freed) r.flags |= I2C_CLEAR_SELF;
            }
        }
    }
    if (freed) r.flags |= I2C_CLEAR_FREED;
    return r;
}
/* may the run's recovery pulse the chip now? a pin to pulse, the chip not held in reset on purpose (the drowse: its
   owner says so under the bus lock, i2c_guard_holder_parked), and the recovery before this one left the line held */
static inline bool i2c_guard_holder_may_pulse(bool have_pin, bool parked, bool held_at_last_recovery) {
    return have_pin && !parked && held_at_last_recovery;
}

/* THE BOOT (the second review of 65b9d9e9): only a board with a reset pin to pulse changes anything at boot. Without one
   (the 1.8, the pendant, the square) the boot is 0.4.4's (794222f7) step for step: the clocks, then the first probe goes
   to the driver - no wait, no pulse, nothing refused (a hold can still end while the driver waits). With one, a line
   held after the clocks waits and pulses (unless the chip is in reset since a deep sleep), and a line held after every
   clear is refused until it reads free, as after a recovery - and the next recovery may pulse again */
static inline bool i2c_guard_boot_may_pulse(bool have_pin, bool parked, bool held_after_clocks) { return have_pin && !parked && held_after_clocks; }
static inline bool i2c_guard_boot_leaves_stuck(bool have_pin, bool held_after_all) { return have_pin && held_after_all; }

/* 0.4.3's rule, kept for the host test's control only (it must lose the replay) */
static inline bool i2c_guard_should_recover_043(bool sda_low, bool scl_low, int run, int64_t since_us) {
    if (since_us < I2C_GUARD_GAP_US) return false;
    return sda_low || scl_low || run >= I2C_GUARD_RUN;
}
#endif
