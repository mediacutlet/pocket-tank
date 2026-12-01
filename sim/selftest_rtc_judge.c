#define _DEFAULT_SOURCE   /* timegm under -std=c11 (glibc) */
/* selftest_rtc_judge.c - --selftest-rtc-judge (0.4.3): what the boot makes of the clock chip (common/rtc_judge.h).
 *   A  a date decodes to the second timegm gives, across 2024..2099 (leap days, month ends, midnight)
 *   B  no date, no clock: the stop flag, a year before 2024, a BCD digit over 9, the 31st of a 30-day month, hour 24
 *   C  the boot: two reads alike are the verdict in two reads; ONE wrong read among three is outvoted wherever it falls
 *      (a day field one too high - the day of grass after two hours off - never sets the clock); a second turning between
 *      the reads agrees; no answer three times, or three reads all apart, is UNKNOWN (the chip is never written over)
 *   D  the control: the old single read takes the wrong read as the time */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "rtc_judge.h"
#include "progression.h"   /* clock_port_now_unix */
void sim_clock_shift(int64_t s);   /* persist_port_sim.c */

static int g_fail;
#define RCHECK(c, ...) do { if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); g_fail++; } } while (0)
static uint8_t bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static void regs(uint8_t b[7], int y, int mo, int d, int h, int mi, int s) {
    b[0] = bcd(s); b[1] = bcd(mi); b[2] = bcd(h); b[3] = bcd(d); b[4] = 0; b[5] = bcd(mo); b[6] = bcd(y - 2000);
}
typedef struct { uint8_t r[9][7]; bool ans[9]; int n, at; } feed_t;
static bool feed_rd(void *ctx, uint8_t b[7]) {
    feed_t *f = ctx;
    if (f->at >= f->n) return false;
    const int k = f->at++;
    if (!f->ans[k]) return false;
    memcpy(b, f->r[k], 7); return true;
}
static void feed_add(feed_t *f, const uint8_t b[7], bool ans) { memcpy(f->r[f->n], b, 7); f->ans[f->n++] = ans; }

int selftest_rtc_judge(void) {
    uint8_t b[7], w[7]; int64_t u = 0; int n = 0;
    /* A */
    for (int y = 2024; y <= 2099; y++)
        for (int mo = 1; mo <= 12; mo++) {
            static const int md[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
            const int last = md[mo - 1] + (mo == 2 && y % 4 == 0);
            const int ds[3] = { 1, 15, last };
            for (int q = 0; q < 3; q++) {
                struct tm t; memset(&t, 0, sizeof t);
                t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = ds[q]; t.tm_hour = q == 2 ? 23 : q * 7; t.tm_min = q == 2 ? 59 : 13; t.tm_sec = q == 2 ? 59 : 0;
                regs(b, y, mo, ds[q], t.tm_hour, t.tm_min, t.tm_sec);
                const int v = rtcj_one(b, &u);
                if (y > RTCJ_YEAR_MAX) { if (v != RTCJ_STOPPED) RCHECK(0, "%04d-%02d-%02d: past the cap %d, verdict %d", y, mo, ds[q], RTCJ_YEAR_MAX, v); continue; }
                if (v != RTCJ_OK || u != (int64_t)timegm(&t)) { RCHECK(0, "%04d-%02d-%02d: verdict %d, %lld vs timegm %lld", y, mo, ds[q], v, (long long)u, (long long)timegm(&t)); }
                n++;
            }
        }
    printf("selftest-rtc-judge: A %d dates 2024..%d decode to timegm's second; every date after %d is STOPPED (the year cap)\n", n, RTCJ_YEAR_MAX, RTCJ_YEAR_MAX);
    /* B */
    regs(b, 2026, 11, 20, 9, 30, 0); b[0] |= 0x80; RCHECK(rtcj_one(b, &u) == RTCJ_STOPPED, "the stop flag is STOPPED");
    regs(b, 2000, 1, 1, 0, 0, 5);  RCHECK(rtcj_one(b, &u) == RTCJ_STOPPED, "a chip back at 2000 is STOPPED");
    regs(b, 2023, 12, 31, 23, 59, 59); RCHECK(rtcj_one(b, &u) == RTCJ_STOPPED, "2023 is STOPPED");
    regs(b, 2026, 11, 20, 9, 30, 0); b[1] = 0x6a; RCHECK(rtcj_one(b, &u) == RTCJ_STOPPED, "a BCD digit over 9 is no date");
    regs(b, 2026, 11, 31, 9, 30, 0); RCHECK(rtcj_one(b, &u) == RTCJ_STOPPED, "November 31 is no date");
    regs(b, 2026, 2, 29, 9, 30, 0);  RCHECK(rtcj_one(b, &u) == RTCJ_STOPPED, "February 29 2026 is no date");
    regs(b, 2028, 2, 29, 9, 30, 0);  RCHECK(rtcj_one(b, &u) == RTCJ_OK, "February 29 2028 is a date");
    regs(b, 2026, 11, 20, 9, 30, 0); b[2] = 0x24; RCHECK(rtcj_one(b, &u) == RTCJ_STOPPED, "hour 24 is no date");
    regs(b, 2026, 11, 20, 9, 30, 0); b[3] = 0x00; RCHECK(rtcj_one(b, &u) == RTCJ_STOPPED, "day 0 is no date");
    regs(b, 2026, 11, 20, 9, 30, 0); b[5] = 0x13; RCHECK(rtcj_one(b, &u) == RTCJ_STOPPED, "month 13 is no date");
    /* B2 (0.4.4) THE YEAR CAP: a chip never set (the Tab5, 11-28: 2044, VLF clear) is a chip that lost its time; the
       save's stamp is held to the same cap where the clock is given back from it (main.c: rtc_port_seed's argument) */
    {
        const int ym = RTCJ_YEAR_MAX;
        RCHECK(RTCJ_BUILD_YEAR >= 2026 && RTCJ_BUILD_YEAR <= 2099, "the build year from __DATE__ (%d)", RTCJ_BUILD_YEAR);
        regs(b, 2044, 1, 10, 12, 46, 0); RCHECK(rtcj_one(b, &u) == RTCJ_STOPPED, "B2: a chip at 2044-01-10 is STOPPED (never set)");
        regs(b, ym, 12, 31, 23, 59, 59);  RCHECK(rtcj_one(b, &u) == RTCJ_OK, "B2: the cap's last second (%d-12-31 23:59:59) is a date", ym);
        const int64_t edge = u;
        RCHECK(rtcj_unix_sane(edge) && !rtcj_unix_sane(edge + 1), "B2: rtcj_unix_sane ends at the same second as the judge");
        if (ym < 2099) { regs(b, ym + 1, 1, 1, 0, 0, 0); RCHECK(rtcj_one(b, &u) == RTCJ_STOPPED, "B2: %d-01-01 00:00:00 is past the cap", ym + 1); }
        regs(b, 2026, 11, 28, 17, 30, 0); RCHECK(rtcj_one(b, &u) == RTCJ_OK, "B2: the control - a sane chip (2026-11-28) is OK");
        const int64_t sane = u;
        int64_t s44 = 0;   /* (the 2044 stamp, worked out as the judge would without the cap) */
        { struct tm t; memset(&t, 0, sizeof t); t.tm_year = 2044 - 1900; t.tm_mon = 0; t.tm_mday = 10; t.tm_hour = 12; t.tm_min = 46; s44 = timegm(&t); }
        /* the seed's argument, main.c's own rtcj_seed_stamp: chip at 2044 + no save (stamp 0), + a save at 2044, + a sane save */
        RCHECK(rtcj_seed_stamp(0) == 0, "B2: chip 2044 + no save: the seed gets 0 (the build time)");
        RCHECK(rtcj_seed_stamp(s44) == 0, "B2: chip 2044 + a save stamped 2044: the stamp is NOT given back (the build time)");
        RCHECK(rtcj_seed_stamp(sane) == sane, "B2: the control - a save stamped 2026-11-28 is given back unchanged");
        RCHECK(rtcj_seed_stamp(edge) == edge && rtcj_seed_stamp(edge + 1) == 0, "B2: the stamp's edge is the judge's");
        /* the running clock through the port (clock_port_now_unix, the sim's as the firmware's): a year carried from the
           run before (RTC memory) past the cap reads 0, the seed path; back to now, the clock as before */
        {
            const int64_t was = clock_port_now_unix(), shift = s44 - (int64_t)time(NULL);
            sim_clock_shift(shift);
            const int64_t at44 = clock_port_now_unix();
            sim_clock_shift(-shift);
            const int64_t back = clock_port_now_unix();
            RCHECK(was > 0 && at44 == 0 && back >= was && back - was < 5, "B2: the port's clock at 2044 reads 0 (got %lld), now again after (%lld vs %lld)",
                   (long long)at44, (long long)back, (long long)was);
        }
        printf("selftest-rtc-judge: B2 the year cap %d (build year %d + %d): 2044 STOPPED, the edge second, the save's stamp held to it\n", ym, RTCJ_BUILD_YEAR, RTCJ_YEAR_AHEAD);
    }
    /* C */
    int64_t good = 0, got = 0; int reads = 0; feed_t f;
    regs(b, 2026, 11, 20, 9, 30, 10); rtcj_one(b, &good);
    regs(w, 2026, 11, 21, 9, 30, 10);                        /* the day field one too high */
    memset(&f, 0, sizeof f); feed_add(&f, b, true); feed_add(&f, b, true);
    RCHECK(rtcj_boot(feed_rd, &f, NULL, &got, &reads) == RTCJ_OK && got == good && reads == 2 && f.at == 2, "two good reads: OK in two (%d reads)", reads);
    for (int bad = 0; bad < 3; bad++) {
        memset(&f, 0, sizeof f); got = 0;
        for (int k = 0; k < 3; k++) feed_add(&f, k == bad ? w : b, true);
        const int v = rtcj_boot(feed_rd, &f, NULL, &got, &reads);
        RCHECK(v == RTCJ_OK && got == good, "a wrong read at %d of three is outvoted: verdict %d, %lld vs %lld", bad, v, (long long)got, (long long)good);
    }
    { uint8_t b2[7]; regs(b2, 2026, 11, 20, 9, 30, 11);
      memset(&f, 0, sizeof f); feed_add(&f, b, true); feed_add(&f, b2, true);
      RCHECK(rtcj_boot(feed_rd, &f, NULL, &got, &reads) == RTCJ_OK && got == good + 1, "a second turning between the reads agrees, the later one kept"); }
    { uint8_t st[7]; memcpy(st, b, 7); st[0] |= 0x80;
      memset(&f, 0, sizeof f); feed_add(&f, st, true); feed_add(&f, st, true);
      RCHECK(rtcj_boot(feed_rd, &f, NULL, &got, &reads) == RTCJ_STOPPED && reads == 2, "the stop flag twice is STOPPED");
      memset(&f, 0, sizeof f); feed_add(&f, st, true); feed_add(&f, b, true); feed_add(&f, b, true); got = 0;
      RCHECK(rtcj_boot(feed_rd, &f, NULL, &got, &reads) == RTCJ_OK && got == good, "ONE read with the stop flag up, then two good: the chip's time stands, nothing written over it");
      uint8_t z[7]; regs(z, 2000, 1, 1, 0, 0, 3); z[0] |= 0x80;
      memset(&f, 0, sizeof f); feed_add(&f, z, true); feed_add(&f, z, true);
      RCHECK(rtcj_boot(feed_rd, &f, NULL, &got, &reads) == RTCJ_STOPPED, "a chip that lost its power is STOPPED, as before"); }
    memset(&f, 0, sizeof f); feed_add(&f, b, false); feed_add(&f, b, false); feed_add(&f, b, false);
    RCHECK(rtcj_boot(feed_rd, &f, NULL, &got, &reads) == RTCJ_UNKNOWN && reads == 0, "no answer three times is UNKNOWN");
    memset(&f, 0, sizeof f); feed_add(&f, b, false); feed_add(&f, b, true); feed_add(&f, b, false); feed_add(&f, b, false); feed_add(&f, b, true);
    RCHECK(rtcj_boot(feed_rd, &f, NULL, &got, &reads) == RTCJ_OK && got == good, "a bus hiccup before each read is tried again");
    { uint8_t x[7], y2[7]; regs(x, 2026, 11, 22, 9, 30, 10); regs(y2, 2027, 1, 20, 9, 30, 10);
      memset(&f, 0, sizeof f); feed_add(&f, b, true); feed_add(&f, x, true); feed_add(&f, y2, true); got = -1;
      RCHECK(rtcj_boot(feed_rd, &f, NULL, &got, &reads) == RTCJ_UNKNOWN && got == -1 && reads == 3, "three reads all apart is UNKNOWN, no time given"); }
    /* D */
    { int64_t one = 0; RCHECK(rtcj_one(w, &one) == RTCJ_OK && one == good + 86400, "the control: a single read takes the wrong day as the time (a day lived)"); }
    /* E (0.4.4): a chip in 12-HOUR mode read as 24-hour - C1704's +8 h at 14:44 UTC, and +12 h in the 12 AM hour */
    {   uint8_t m[7]; int64_t real = 0, read = 0;
        regs(m, 2026, 11, 21, 14, 44, 0); (void)rtcj_one(m, &real);
        m[2] = 0x20 | 0x02;                                  /* 2 PM in 12-hour mode */
        RCHECK(rtcj_one(m, &read) == RTCJ_OK && read - real == 8 * 3600, "E: 2:44 PM in 12-hour mode reads 8 h ahead (got %+lld s)", (long long)(read - real));
        regs(m, 2026, 11, 21, 0, 30, 0); (void)rtcj_one(m, &real);
        m[2] = 0x12;                                         /* 12 AM (the 00 hour) in 12-hour mode */
        RCHECK(rtcj_one(m, &read) == RTCJ_OK && read - real == 12 * 3600, "E: 12:30 AM in 12-hour mode reads 12 h ahead (got %+lld s)", (long long)(read - real));
        m[2] = 0x20 | 0x05;                                  /* 5 PM: no date at all */
        RCHECK(rtcj_one(m, &read) == RTCJ_STOPPED, "E: 5 PM in 12-hour mode reads as a chip that lost its time");
        printf("selftest-rtc-judge: E a 12-hour chip read as 24-hour: 2 PM +8 h, 12 AM +12 h, 4 PM..12 PM no date (C1704's +7 h 58 and +19 h 58)\n");
    }
    printf("selftest-rtc-judge: %s\n", g_fail ? "FAILED" : "OK - two reads alike or the chip is left alone; one wrong read in three never sets the clock");
    return g_fail ? 1 : 0;
}
