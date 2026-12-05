#define _DEFAULT_SOURCE
/* selftest_audit044.c - the 0.4.4 audit's (r1) findings that header code alone shows, each red until its fix lands. Not in make check:
 * they run with AUDIT044_FINDINGS=1 (`make audit044-findings`), and each FAIL names the finding it guards; once a finding is fixed its
 * case passes and belongs in make check. Without the switch each only prints what it measures.
 *   --selftest-a44-clock    PW-3: the year caps disagree - the judge keeps a time the NTP reader refuses (the 2036 era) or the big
 *                           screens call doubtful; PW-2: a SWAP IN restart's stamp (the incoming tank's shelf time) asks for the CLOCK
 *                           CHECK. Reviewer PW's harness (harness/PW/pw_caps_gate.c), on common/rtc_judge.h, home_net.h, clock_gate.h
 *   --selftest-a44-linknote LK-2: STARTING THE LINK held back - a press begun before the card was drawn closes it on its lift.
 *                           Reviewer LK's harness (harness/LK/link_note_hold_press.c), on firmware/main/link_note.h (verifier V5's
 *                           case3_ln.c proves the same: kept once, here)
 *   --selftest-a44-oldcard  TP-5: OLDER VERSION marked told when queued, not when shown - a card the queue drops (notice_sync, a full
 *                           queue) never comes that start (reviewer TP, verifier V6's V6_NOTICE: rewritten here on common/notice.c) */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "rtc_judge.h"
#include "home_net.h"
#include "clock_gate.h"
#include "link_note.h"
#include "tank.h"
#include "notice.h"

static int64_t a44_ymd(int y, int m, int d) { return rtcj_days(y, m, d) * 86400; }
static int a44_ntp(int64_t u) {                       /* an NTP reply carrying unix time u, read as the big screens read it */
    uint8_t r[48] = { 0 }; r[0] = 0x24; r[1] = 2; uint32_t s = (uint32_t)(u + 2208988800LL);
    r[40] = (uint8_t)(s >> 24); r[41] = (uint8_t)(s >> 16); r[42] = (uint8_t)(s >> 8); r[43] = (uint8_t)s; int64_t got = 0;
    return home_net_ntp_reply(r, 48, HOME_NET_CEILING(__DATE__), &got);
}
int selftest_a44_clock(void) {
    const bool judge = getenv("AUDIT044_FINDINGS") != NULL; int bad = 0;
    const int by = RTCJ_BUILD_YEAR;
    printf("a44-clock: build year %d | the judge's cap: sane before %d-01-01 | big screens doubtful from %d-01-01 | NTP ceiling ~%d-01-01\n", by, RTCJ_YEAR_MAX + 1, by + 3, by + 21);
    const int64_t probes[] = { a44_ymd(by + 2, 12, 31), a44_ymd(by + 3, 1, 2), a44_ymd(by + 10, 12, 31), a44_ymd(2036, 6, 1) };
    for (unsigned i = 0; i < sizeof probes / sizeof probes[0]; i++) {
        const int64_t u = probes[i];
        const bool sane = rtcj_unix_sane(u), doubt = home_net_clock_doubtful(u, by); const int ntp = a44_ntp(u);
        printf("a44-clock: t=%lld: the judge %s | big-screen doubtful %d | an NTP reply accepted %d\n", (long long)u, sane ? "keeps it" : "says 0", doubt, ntp);
        if (judge && sane && (doubt || !ntp)) { printf("FAIL: a44-clock: FINDING PW-3: a time the judge keeps (t=%lld) is %s\n", (long long)u, !ntp ? "refused by the NTP reader" : "doubtful on the big screens"); bad++; }
    }
    for (int h = 1; h <= 32; h *= 2) {               /* SWAP IN of a DORMANT tank shelved h hours: its save stamped now - lived; the restart peeks it */
        clock_gate_in_t g = { .rtc = true, .real = true, .set = true, .ok_before = true, .lag = CLOCK_LAG_NONE, .gave = 0, .missed = 0 };
        const clock_gate_t d = clock_check(clock_gate(&g), &g, (long long)h * 3600, true);
        printf("a44-clock: SWAP IN restart, the incoming tank lived %2d h on the shelf: %s\n", h, d == CLOCK_ASK_CHECK ? "CLOCK_ASK_CHECK (WAKING UP / CHECKING THE TIME)" : d == CLOCK_SKIP_GOOD ? "SKIP_GOOD" : "other");
        if (judge && d == CLOCK_ASK_CHECK) { printf("FAIL: a44-clock: FINDING PW-2: a SWAP IN restart (the board never off) asks for the CLOCK CHECK (shelved %d h)\n", h); bad++; }
    }
    printf("selftest-a44-clock: %s\n", bad ? "FAIL" : judge ? "PASS" : "ok (measured; AUDIT044_FINDINGS=1 judges)");
    return bad ? 1 : 0;
}
int selftest_a44_linknote(void) {
    const bool judge = getenv("AUDIT044_FINDINGS") != NULL;
    link_note_t n; ln_init(&n);
    ln_open(&n, LN_BEGIN_WAIT); ln_hold(&n, 0);       /* LINK tapped at t=0: STARTING THE LINK held back */
    int closed_at = -1;
    for (unsigned t = 0; t <= 1200; t += 30) {        /* a press begun at 900 ms (the card not drawn yet), lifted at 1140 ms */
        ln_hold_tick(&n, t);
        const bool down = t >= 900 && t < 1140;
        if (ln_touch(&n, down, LN_TAP_OK)) { closed_at = (int)t; break; }
    }
    if (closed_at >= 0) printf("a44-linknote: the card closed at %d ms by a press begun at 900 ms (the card first drawn at %d ms)\n", closed_at, LN_HOLD_MS);
    else printf("a44-linknote: the press begun under the hold did not close the card\n");
    const int bad = judge && closed_at >= 0;
    if (bad) printf("FAIL: a44-linknote: FINDING LK-2: a press begun before STARTING THE LINK was drawn closed it on its lift (THE TOUCH RULE)\n");
    printf("selftest-a44-linknote: %s\n", bad ? "FAIL" : judge ? "PASS" : "ok (measured; AUDIT044_FINDINGS=1 judges)");
    return bad;
}
int selftest_a44_oldcard(void) {
    const bool judge = getenv("AUDIT044_FINDINGS") != NULL;
    static tank_t t; tank_init(&t, 4404); t.night = false; notice_sync(&t);
    bool ctl = false;                                 /* the control: another 0.4.2 partner, its card left in the queue - it comes up */
    notice_old_partner(&t, 0x0c0c0c0cu, 0x00040200u);
    for (int k = 0; k < 600 && !ctl; k++) { notice_tick(&t, 1.0f / 30, false); const notice_t *n = notice_current(); if (n && n->kind == NOTICE_OLD_PARTNER) ctl = true; else if (n) notice_dismiss(); }
    for (int k = 0; k < 300; k++) { if (notice_current()) notice_dismiss(); notice_tick(&t, 1.0f / 30, false); }   /* (the control's card closed, the gap after it run out) */
    if (!ctl) { printf("FAIL: a44-oldcard: (the test) the control's OLDER VERSION never came up\n"); return 1; }
    const uint32_t peer = 0x0a0b0c0du;
    const bool q1 = notice_old_partner(&t, peer, 0x00040200u); const int p1 = notice_pending();
    notice_sync(&t);                                  /* a reset's sync (main.c, notice_tick's reset): the queue emptied before the card was up */
    const int p2 = notice_pending();
    const bool q2 = notice_old_partner(&t, peer, 0x00040200u);
    bool shown = false; for (int k = 0; k < 600 && !shown; k++) { notice_tick(&t, 1.0f / 30, false); const notice_t *n = notice_current(); if (n && n->kind == NOTICE_OLD_PARTNER) shown = true; else if (n) notice_dismiss(); }
    printf("a44-oldcard: a 0.4.2 partner: queued %d (pending %d); the queue synced (pending %d); the same partner again: queued %d; the card up in 20 s: %d\n", q1, p1, p2, q2, shown);
    const int bad = judge && !shown;
    if (bad) printf("FAIL: a44-oldcard: FINDING TP-5: OLDER VERSION was marked told when queued: dropped by the queue, it never came this start\n");
    printf("selftest-a44-oldcard: %s\n", bad ? "FAIL" : judge ? "PASS" : "ok (measured; AUDIT044_FINDINGS=1 judges)");
    return bad;
}
