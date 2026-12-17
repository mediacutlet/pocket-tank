/* selftest_updhint.c - --selftest-updhint (0.4.5): A NEW VERSION NOTICED AT THE TIME CHECK (common/upd_hint.h).
 * The reader against made answers - a good record, another board, an older or equal version, garbage, a bad check, an
 * oversized or truncated answer, a captive portal's, another question's, NXDOMAIN - and the keeping's rules boot by boot:
 * once a day with the tank's own spread, a clock gone back, the running version reaching the hint, a decline never offered
 * again and the next release offered, the boot line once per release, update mode's real check pulling a forged hint back.
 * The records are tools/dns_hint.py's (its VECTORS): the two must agree. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "upd_hint.h"

static int s_fail;
#define UHF(...) do { printf("FAIL: selftest-updhint: " __VA_ARGS__); printf("\n"); s_fail++; } while (0)
#define V(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))

static uint8_t Q[128]; static size_t QN;
/* an answer to Q: flags (byte 2, 3), and up to three TXT records (each one string) or an A record (txt NULL, type 1) */
static size_t answer(uint8_t *a, uint8_t f2, uint8_t f3, int n, const char *const *txt, uint16_t type) {
    memcpy(a, Q, QN); a[2] = f2; a[3] = f3; a[7] = (uint8_t)n;
    size_t m = QN;
    for (int k = 0; k < n; k++) {
        const char *s = txt ? txt[k] : NULL; const size_t sl = s ? strlen(s) : 4;
        a[m++] = 0xc0; a[m++] = 0x0c; a[m++] = 0; a[m++] = (uint8_t)type; a[m++] = 0; a[m++] = 1;
        a[m++] = 0; a[m++] = 0; a[m++] = 0x0e; a[m++] = 0x10;
        if (type == 16) { a[m++] = 0; a[m++] = (uint8_t)(sl + 1); a[m++] = (uint8_t)sl; memcpy(a + m, s, sl); m += sl; }
        else { a[m++] = 0; a[m++] = 4; a[m++] = 10; a[m++] = 0; a[m++] = 0; a[m++] = 1; }
    }
    return m;
}
static void expect(const char *what, const uint8_t *a, size_t n, int want, uint32_t want_rel) {
    uint32_t rel = 1; const int got = uh_answer(a, n, Q, QN, "amoled18", &rel);
    if (got != want || (want == UH_GOT && rel != want_rel) || (want != UH_GOT && rel != 0))
        UHF("%s: got %d rel 0x%08x, want %d rel 0x%08x", what, got, rel, want, want_rel);
}

int selftest_updhint(void) {
    char name[UH_NAME_MAX];
    if (!uh_name("amoled18", name, sizeof name) || strcmp(name, "amoled18.hint.pocketank.com")) UHF("the name: %s", name);
    if (uh_name("AMOLED18", name, sizeof name) || uh_name("", name, sizeof name) || uh_name("a.b", name, sizeof name)) UHF("a bad board named");
    QN = uh_query(Q, sizeof Q, "amoled18.hint.pocketank.com", 0xbeef);
    if (QN != 12 + 29 + 4) UHF("the question is %zu bytes", QN);

    /* tools/dns_hint.py's VECTORS, as it prints them */
    if (uh_record("pt1 amoled18 0.4.5 db7e7b76", 27, "amoled18") != V(0, 4, 5, 0)) UHF("vector 1");
    if (uh_record("pt1 p4home101 0.4.5.1 eacdf66b", 30, "p4home101") != V(0, 4, 5, 1)) UHF("vector 2");
    if (uh_record("pt1 round175c 1.0.0 0f6fd273", 28, "round175c") != V(1, 0, 0, 0)) UHF("vector 3");

    uint8_t a[700]; size_t n;
    const char *good[] = { "pt1 amoled18 0.4.5 db7e7b76" };
    n = answer(a, 0x81, 0x80, 1, good, 16);                      expect("a good record", a, n, UH_GOT, V(0, 4, 5, 0));
    n = answer(a, 0x85, 0x80, 1, good, 16);                      expect("a good record, authoritative", a, n, UH_GOT, V(0, 4, 5, 0));
    { const char *t[] = { "pt1 square216 0.4.5 00000000", "pt1 amoled18 0.4.5 db7e7b76", "v=spf1 -all" };
      n = answer(a, 0x81, 0x80, 3, t, 16);                       expect("among others", a, n, UH_GOT, V(0, 4, 5, 0)); }
    { const char *t[] = { "pt1 round175c 1.0.0 0f6fd273" };
      n = answer(a, 0x81, 0x80, 1, t, 16);                       expect("another board's (its check right)", a, n, UH_NONE, 0); }
    { const char *t[] = { "pt1 amoled18 0.4.5 db7e7b77" };
      n = answer(a, 0x81, 0x80, 1, t, 16);                       expect("a check one off", a, n, UH_NONE, 0); }
    { const char *t[] = { "pt1 amoled18 0.4.6 db7e7b76" };
      n = answer(a, 0x81, 0x80, 1, t, 16);                       expect("the version changed, the check not", a, n, UH_NONE, 0); }
    { const char *t[] = { "pt1 amoled18 0.4.5 DB7E7B76" };
      n = answer(a, 0x81, 0x80, 1, t, 16);                       expect("the check in capitals", a, n, UH_NONE, 0); }
    { const char *t[] = { "pt1  amoled18 0.4.5 db7e7b76" };
      n = answer(a, 0x81, 0x80, 1, t, 16);                       expect("two spaces", a, n, UH_NONE, 0); }
    { const char *t[] = { "pt1 amoled18 0.4.5 db7e7b76 x" };
      n = answer(a, 0x81, 0x80, 1, t, 16);                       expect("something after", a, n, UH_NONE, 0); }
    { const char *t[] = { "pt2 amoled18 0.4.5 db7e7b76" };
      n = answer(a, 0x81, 0x80, 1, t, 16);                       expect("a later format", a, n, UH_NONE, 0); }
    { const char *t[] = { "<html><body>Sign in to the hotel Wi-Fi</body></html>" };
      n = answer(a, 0x81, 0x80, 1, t, 16);                       expect("garbage text", a, n, UH_NONE, 0); }
    n = answer(a, 0x81, 0x80, 1, NULL, 1);                       expect("a portal's A record for everything", a, n, UH_NONE, 0);
    n = answer(a, 0x81, 0x83, 0, NULL, 16);                      expect("NXDOMAIN (no record yet)", a, n, UH_NONE, 0);
    n = answer(a, 0x81, 0x82, 0, NULL, 16);                      expect("SERVFAIL", a, n, UH_NONE, 0);
    n = answer(a, 0x83, 0x80, 1, good, 16);                      expect("truncated (TC)", a, n, UH_NONE, 0);
    n = answer(a, 0x01, 0x00, 1, good, 16);                      expect("our own question echoed", a, n, UH_NONE, 0);
    n = answer(a, 0x81, 0x80, 1, good, 16); a[1] ^= 1;           expect("another id", a, n, UH_NONE, 0);
    n = answer(a, 0x81, 0x80, 1, good, 16); a[14] ^= 0x10;       expect("another question's answer", a, n, UH_NONE, 0);
    n = answer(a, 0x81, 0x80, 1, good, 16); a[13] -= 32;          expect("the name in capitals (0x20 case)", a, n, UH_GOT, V(0, 4, 5, 0));
    n = answer(a, 0x81, 0x80, 1, good, 16);                      expect("cut short", a, n - 3, UH_NONE, 0);
    n = answer(a, 0x81, 0x80, 1, good, 16); memset(a + n, 0, sizeof a - n);
                                                                 expect("oversized (512 B or more)", a, UH_MSG_MAX, UH_NONE, 0);
    n = answer(a, 0x81, 0x80, 1, good, 16); a[QN + 11] = 200;     expect("a record longer than the packet", a, n, UH_NONE, 0);
    n = answer(a, 0x81, 0x80, 1, good, 16); a[7] = 40;            expect("40 answers claimed", a, n, UH_NONE, 0);
    n = answer(a, 0x81, 0x80, 1, good, 16); a[QN] = 0x3f;         expect("a broken name pointer", a, n, UH_NONE, 0);
    if (uh_answer(a, 5, Q, QN, "amoled18", &(uint32_t){ 0 }) != UH_NONE) UHF("five bytes");
    {   /* the versions: what is read and what is not */
        static const struct { const char *s; uint32_t v; } VV[] = {
            { "0.4.5", V(0, 4, 5, 0) }, { "0.4.5.1", V(0, 4, 5, 1) }, { "255.255.255.255", 0xffffffffu }, { "1.0.0", V(1, 0, 0, 0) },
            { "0.4", 0 }, { "0.4.256", 0 }, { "0.04.5", 0 }, { "0.4.5.", 0 }, { ".4.5", 0 }, { "0.4.5.6.7", 0 }, { "0.4.-5", 0 }, { "0.4.5a", 0 }, { "0..5", 0 },
        };
        for (size_t k = 0; k < sizeof VV / sizeof *VV; k++)
            if (uh_version(VV[k].s, strlen(VV[k].s)) != VV[k].v) UHF("version %s", VV[k].s);
    }
    {   char w[20]; uh_words(V(0, 4, 5, 0), w, sizeof w); if (strcmp(w, "0.4.5")) UHF("words %s", w);
        uh_words(V(0, 4, 10, 2), w, sizeof w); if (strcmp(w, "0.4.10.2")) UHF("words %s", w); }

    /* ---- the keeping, boot by boot ---- */
    const uint32_t R044 = V(0, 4, 4, 0), R045 = V(0, 4, 5, 0), R046 = V(0, 4, 6, 0);
    const int64_t D0 = 1796000000;                               /* a morning in December 2026 */
    const uint8_t mac[6] = { 0x90, 0x70, 0x69, 0xfe, 0x4d, 0x8c };
    const uint32_t sp = uh_spread(mac);
    if (sp >= UH_SPREAD_S) UHF("spread %u", sp);
    {   uint32_t lo = UH_SPREAD_S, hi = 0; uint8_t m[6] = { 0 };   /* many tanks: spread over the four hours */
        for (int k = 0; k < 4000; k++) { m[4] = (uint8_t)(k >> 8); m[5] = (uint8_t)k; const uint32_t s2 = uh_spread(m); if (s2 < lo) lo = s2; if (s2 > hi) hi = s2; }
        if (lo > 600 || hi < UH_SPREAD_S - 600) UHF("the spread %u..%u s does not cover the four hours", lo, hi); }
    uh_store_t s = { 0 };
    if (uh_due(&s, 0, sp)) UHF("asked with no time");
    if (!uh_due(&s, D0, sp)) UHF("never asked: not due");
    uh_asked(&s, D0, UH_GOT, R045);
    if (uh_offer(&s, R044) != R045) UHF("0.4.5 on 0.4.4: not offered");
    if (uh_offer(&s, R045) || uh_offer(&s, R046)) UHF("offered to a tank already there");
    if (uh_due(&s, D0 + 3600, sp) || uh_due(&s, D0 + UH_DAY_S - 1, sp)) UHF("asked twice in a day");
    if (uh_due(&s, D0 + UH_DAY_S + sp - 1, sp)) UHF("asked before its own spread");
    if (!uh_due(&s, D0 + UH_DAY_S + sp, sp)) UHF("not asked after a day and its spread");
    if (!uh_due(&s, D0 - 7200, sp)) UHF("the clock went back: not asked");
    if (!uh_due(&s, D0 + 30 * 86400, sp)) UHF("weeks away: not asked");
    {   uh_store_t t = s; uh_asked(&t, D0 + 86400, UH_NONE, 0);    /* the record gone (NXDOMAIN): the last hint stays, the day is spent */
        if (t.rel != R045 || t.at != (uint32_t)(D0 + 86400)) UHF("a no-hint answer changed the hint"); }
    if (!uh_boot_line(&s, R044)) UHF("the boot line not shown for 0.4.5");
    if (uh_boot_line(&s, R044)) UHF("the boot line shown twice");
    uh_decline(&s);
    if (uh_offer(&s, R044)) UHF("a declined release offered again");
    uh_asked(&s, D0 + 86400, UH_GOT, R045);
    if (uh_offer(&s, R044)) UHF("the same release offered after the next day's ask");
    uh_asked(&s, D0 + 2 * 86400, UH_GOT, R046);
    if (uh_offer(&s, R044) != R046) UHF("the next release not offered after a decline");
    if (!uh_boot_line(&s, R044)) UHF("the next release's boot line not shown");
    {   uh_store_t t = s;                                          /* updated to 0.4.6: everything spent */
        if (!uh_settle(&t, R046) || t.rel || t.no || t.seen || uh_offer(&t, R046)) UHF("0.4.6 running: the hint not cleared");
        if (uh_settle(&t, R046)) UHF("settle not idempotent"); }
    {   uh_store_t t = s;                                          /* updated to 0.4.5 only: 0.4.6 still to offer */
        uh_settle(&t, R045);
        if (uh_offer(&t, R045) != R046 || t.no) UHF("0.4.5 running: 0.4.6 lost or the old decline kept"); }
    {   uh_store_t t = { .at = (uint32_t)D0, .rel = V(9, 9, 9, 0) };   /* a FORGED high number, then declined */
        uh_decline(&t);
        uh_asked(&t, D0 + 86400, UH_GOT, R046);
        if (uh_offer(&t, R044)) UHF("(as feared) the forged decline silences 0.4.6 - until the real check");
        if (!uh_real(&t, R045) || t.no || t.rel != R045) UHF("the real check did not pull the forged hint back");
        if (uh_offer(&t, R044) != R045) UHF("after the real check: the real release not offered");
        if (uh_real(&t, R045)) UHF("uh_real not idempotent"); }
    {   uh_store_t t = { .at = (uint32_t)D0, .rel = R046 };          /* the real check finds what the hint said, or more */
        if (uh_real(&t, R046) || uh_real(&t, V(0, 4, 7, 0)) || t.rel != R046) UHF("the real check moved a true hint");
        if (uh_real(&t, 0)) UHF("the real check with no answer moved it"); }
    if (sizeof(uh_store_t) != 16) UHF("the store is %zu bytes", sizeof(uh_store_t));
    if (s_fail) return 1;
    printf("selftest-updhint: PASS (the name and the question, 3 vectors from tools/dns_hint.py, 25 answers read or refused: another board, a bad check,"
           " garbage, a portal's, NXDOMAIN, truncated, oversized, another question's; 13 versions; the keeping: once a day with a %u s spread,"
           " a clock gone back, a decline never offered again, the next release offered, the boot line once, a forged decline undone by the real check)\n", sp);
    return 0;
}
