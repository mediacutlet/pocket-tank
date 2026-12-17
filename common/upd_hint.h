/* upd_hint.h - A NEW VERSION NOTICED AT THE TIME CHECK (0.4.5; Strato 12-02, "i like the dns hint idea"; the study:
 * update-check-0.4.5.md, the design: docs/release-0.4.5.md). Pure, so the sim's --selftest-updhint drives every line the
 * boards run; firmware/main/net_port_esp.c does the asking and the keeping.
 *
 * WHAT IT IS. The boot's time check is joined to a network anyway (before the tank exists: the whole heap, no frames).
 * Right after the time is got, at most once a day, the tank asks the network's own name server ONE question: the TXT
 * record of <board>.hint.pocketank.com. One UDP packet out (about 45 B), one back (about 120 B), 1 s at the most, all
 * silent. The answer is only a HINT that a release is out: it is kept, and a mark may say so. Nothing is installed from
 * it - the real check is update mode's as ever (TLS to GitHub, the manifest, the signed image, this board's marker, HOLD
 * TO UPDATE). A forged answer (someone on the keeper's network) can show a mark for a version that is not there, or hide
 * one; the real check then says what is true. It cannot fetch, choose or install anything.
 *
 * THE RECORD (one TXT string; tools/dns_hint.py writes it from the release's manifests, never by hand):
 *      pt1 <board> <version> <check>          e.g.  pt1 amoled18 0.4.5 7f0c2b9e
 *   pt1       the format's tag (another tag, a later format: not read)
 *   board     PT_BOARD of the board this IS (update_target_board): amoled18, round175c, watch206, square216, p4home101,
 *             tab5, p4lcd8, p4lcd7 - an answer for another board is not taken
 *   version   a.b.c or a.b.c.d, each 0..255: version.h's packing (PT_RELEASE_NUM)
 *   check     8 lowercase hex: FNV-1a 32 of "pt1 <board> <version>" - not a secret (anyone can make one), a check that
 *             a captive portal's or a wrong name server's answer, or a typo, is never read as a version
 * Exactly four fields, single spaces, nothing else. Every other answer - no answer, an error, a truncated or oversized
 * packet, another question's answer, no TXT, another board, a bad check - is NO HINT, and nothing changes but the day.
 *
 * ONLY WITH THE LOOK: the ask and the keeping are built only when PT_UPD_HINT_SHOW is on (net_port_esp.c). Off, nothing
 * would read a hint, so the question is never sent and nothing is written; this header's pure parts are still built
 * for the sim's --selftest-updhint, which drives them without the network.
 *
 * THE KEEPING (16 bytes, NVS namespace "wifi", key "hint": the board's own - not the tank's save, which never changes for
 * this; not a backup's; a tank reset leaves it. Not RTC memory: the night's power-off clears that):
 *   at    the last ask (unix s): about once a day at most - 20 h plus this tank's own 0..4 h (from its MAC)
 *   rel   the newest release a hint named (0 = none)
 *   no    the release the keeper declined (never offered again; a later one is)
 *   seen  the release whose boot line was shown (once per release)
 * Settled at every read: the running version at or past rel clears rel (updated: nothing to say), at or past no clears no.
 * Update mode's real check answers the truth: a hint ahead of the real latest is pulled back to it, and a decline ahead of
 * it is dropped (a forged high number declined can never silence the real ones). */
#ifndef POCKET_TANK_UPD_HINT_H
#define POCKET_TANK_UPD_HINT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define UH_HOST_SUFFIX   ".hint.pocketank.com"
#define UH_NAME_MAX      64
#define UH_MSG_MAX       512          /* a plain DNS answer over UDP; anything larger is not ours */
#define UH_DAY_S         (20 * 3600)
#define UH_SPREAD_S      (4 * 3600)
#define UH_WAIT_MS       500          /* one try, one resend: 1 s in all (a big screen: + up to 300 ms for its stop) */

/* THE LOOK (prepared for Strato, NOT approved: every word below is a placeholder, "TBD" says so). Off: the hint is NOT
 * asked nor kept (nothing is sent, nothing written), nothing is drawn, the pages are as they were. On (sim pictures: make EXTRA_CFLAGS=-DPT_UPD_HINT_SHOW=1):
 *   1. the boot's TIME CHECK page holds one more line once per release (no buttons: before the tank, never over play)
 *   2. the UPDATES page: a row with the mark and the release where its two quiet lines stand, and a NOT NOW on it
 *   3. the mark on the settings page's UPDATES square (the big screens: on its CHECK) */
#ifndef PT_UPD_HINT_SHOW
#define PT_UPD_HINT_SHOW 0
#endif
#define UH_W_BOOT  "TBD NEW VERSION READY"
#define UH_W_ROW   "TBD %s READY"         /* %s: "0.4.6" */
#define UH_W_NO    "TBD NO"

static inline uint32_t uh_fnv(const char *s, size_t n) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) { h ^= (uint8_t)s[i]; h *= 16777619u; }
    return h;
}
/* the name asked: "<board>.hint.pocketank.com"; false = the board's name will not do */
static inline bool uh_name(const char *board, char *out, size_t cap) {
    size_t n = strlen(board);
    if (n == 0 || n > 24 || n + sizeof UH_HOST_SUFFIX > cap) return false;
    for (size_t i = 0; i < n; i++) { char c = board[i]; if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) return false; }
    memcpy(out, board, n); memcpy(out + n, UH_HOST_SUFFIX, sizeof UH_HOST_SUFFIX);
    return true;
}
/* "a.b.c" or "a.b.c.d" (each 0..255, no leading zeros, no signs) -> version.h's packing; 0 = not a version */
static inline uint32_t uh_version(const char *s, size_t n) {
    uint32_t part[4] = { 0, 0, 0, 0 }; int k = 0; size_t i = 0;
    while (k < 4) {
        size_t j = i; uint32_t v = 0;
        while (j < n && s[j] >= '0' && s[j] <= '9') { v = v * 10 + (uint32_t)(s[j] - '0'); if (v > 255 || j - i > 2) return 0; j++; }
        if (j == i || (j - i > 1 && s[i] == '0')) return 0;
        part[k++] = v; i = j;
        if (i == n) break;
        if (s[i] != '.') return 0;
        i++;
    }
    if (i != n || k < 3) return 0;
    const uint32_t r = part[0] << 24 | part[1] << 16 | part[2] << 8 | part[3];
    return r;
}
/* one TXT string -> the release it names for this board; 0 = not a record for this board */
static inline uint32_t uh_record(const char *s, size_t n, const char *board) {
    if (n < 4 + 1 + 1 + 5 + 1 + 8 || n > 64 || memcmp(s, "pt1 ", 4)) return 0;
    const size_t bl = strlen(board);
    if (n < 4 + bl + 1 || memcmp(s + 4, board, bl) || s[4 + bl] != ' ') return 0;
    const size_t v0 = 4 + bl + 1;
    size_t v1 = v0; while (v1 < n && s[v1] != ' ') v1++;
    if (v1 + 1 + 8 != n) return 0;                                     /* the check: the last 8, nothing after it */
    const uint32_t rel = uh_version(s + v0, v1 - v0);
    if (!rel) return 0;
    const uint32_t h = uh_fnv(s, v1);
    for (int i = 0; i < 8; i++) {
        const char c = s[v1 + 1 + i]; const uint32_t want = (h >> (28 - 4 * i)) & 15;
        const uint32_t got = c >= '0' && c <= '9' ? (uint32_t)(c - '0') : c >= 'a' && c <= 'f' ? (uint32_t)(c - 'a' + 10) : 99;
        if (got != want) return 0;
    }
    return rel;
}

/* ---- the question and the answer (RFC 1035, a TXT question with recursion desired) ---- */
/* the question into q (cap >= 12 + name + 6); its length, 0 = will not do */
static inline size_t uh_query(uint8_t *q, size_t cap, const char *name, uint16_t id) {
    const size_t nl = strlen(name);
    if (nl == 0 || nl > UH_NAME_MAX || 12 + nl + 2 + 4 > cap) return 0;
    memset(q, 0, 12);
    q[0] = (uint8_t)(id >> 8); q[1] = (uint8_t)id; q[2] = 0x01; q[5] = 1;
    size_t n = 12; const char *p = name;
    while (*p) {
        const char *dot = strchr(p, '.'); const size_t l = dot ? (size_t)(dot - p) : strlen(p);
        if (l == 0 || l > 63) return 0;
        q[n++] = (uint8_t)l; memcpy(q + n, p, l); n += l; p += l;
        if (*p == '.') { p++; if (!*p) return 0; }
    }
    q[n++] = 0; q[n++] = 0; q[n++] = 16; q[n++] = 0; q[n++] = 1;
    return n;
}
static inline size_t uh_skip_name(const uint8_t *r, size_t len, size_t i) {   /* past a name (compressed or not); 0 = bad */
    for (int hops = 0; i < len && hops < 128; hops++) {
        const uint8_t l = r[i];
        if (l == 0) return i + 1;
        if ((l & 0xc0) == 0xc0) return i + 2 <= len ? i + 2 : 0;
        if (l & 0xc0) return 0;
        i += 1u + l;
    }
    return 0;
}
static inline uint8_t uh_lower(uint8_t c) { return c >= 'A' && c <= 'Z' ? (uint8_t)(c + 32) : c; }
enum { UH_SILENT = 0,      /* no answer came (the caller's) */
       UH_NONE,            /* an answer, but no hint in it: an error, NXDOMAIN, a portal's, another question's, a bad record */
       UH_GOT };           /* *rel: the release the record names for this board */
/* the answer r[0..len) to the question q[0..qn) (len > UH_MSG_MAX - 1 = a packet larger than any of ours: not read) */
static inline int uh_answer(const uint8_t *r, size_t len, const uint8_t *q, size_t qn, const char *board, uint32_t *rel) {
    *rel = 0;
    if (len < qn || len >= UH_MSG_MAX || qn < 17) return UH_NONE;
    if (r[0] != q[0] || r[1] != q[1] || !(r[2] & 0x80) || (r[2] & 0x7a) || (r[3] & 0x0f)) return UH_NONE;   /* ours, an answer, a
                                                                       plain query, not truncated (TC), no error (NXDOMAIN ...) */
    if (r[4] != 0 || r[5] != 1) return UH_NONE;                       /* our one question ... */
    for (size_t i = 12; i < qn; i++) if (uh_lower(r[i]) != uh_lower(q[i])) return UH_NONE;   /* ... asked back as asked */
    const unsigned an = (unsigned)r[6] << 8 | r[7];
    if (an == 0 || an > 8) return UH_NONE;
    size_t i = qn; uint32_t best = 0;
    for (unsigned k = 0; k < an; k++) {
        i = uh_skip_name(r, len, i); if (!i || i + 10 > len) return UH_NONE;
        const unsigned type = (unsigned)r[i] << 8 | r[i + 1], cls = (unsigned)r[i + 2] << 8 | r[i + 3], rdl = (unsigned)r[i + 8] << 8 | r[i + 9];
        i += 10; if (i + rdl > len) return UH_NONE;
        if (type == 16 && cls == 1) {                                 /* each string of a TXT record is looked at on its own */
            for (size_t j = i; j < i + rdl; ) {
                const size_t sl = r[j];
                if (j + 1 + sl > i + rdl) return UH_NONE;
                const uint32_t v = uh_record((const char *)r + j + 1, sl, board);
                if (v > best) best = v;
                j += 1 + sl;
            }
        }
        i += rdl;
    }
    if (!best) return UH_NONE;
    *rel = best;
    return UH_GOT;
}

/* ---- the keeping ---- */
typedef struct { uint32_t at, rel, no, seen; } uh_store_t;     /* 16 B: NVS wifi/hint (see the top) */
/* this tank's own spread, 0..UH_SPREAD_S, from its MAC (the same every day) */
static inline uint32_t uh_spread(const uint8_t mac[6]) { return uh_fnv((const char *)mac, 6) % UH_SPREAD_S; }
/* time to ask? now: the time just got (unix s) */
static inline bool uh_due(const uh_store_t *s, int64_t now, uint32_t spread) {
    if (now <= 0) return false;                                       /* (no time: never asked - the caller asks after the time) */
    if (s->at == 0 || now < (int64_t)s->at) return true;              /* never asked, or the clock was ahead then */
    return now - (int64_t)s->at >= UH_DAY_S + (int64_t)(spread % (UH_SPREAD_S + 1));
}
/* after an ask: the day is spent whatever came; a hint replaces the last one (a record taken back leaves the last) */
static inline void uh_asked(uh_store_t *s, int64_t now, int got, uint32_t rel) {
    s->at = (uint32_t)now;
    if (got == UH_GOT) s->rel = rel;
}
/* at every read: what the running version has reached is spent. true = changed (write it back) */
static inline bool uh_settle(uh_store_t *s, uint32_t running) {
    bool ch = false;
    if (s->rel && running >= s->rel) { s->rel = 0; ch = true; }
    if (s->no && running >= s->no) { s->no = 0; ch = true; }
    if (s->seen && running >= s->seen) { s->seen = 0; ch = true; }
    return ch;
}
/* the release to offer (0 = none): newer than this one and not declined */
static inline uint32_t uh_offer(const uh_store_t *s, uint32_t running) {
    return s->rel > running && s->rel > s->no ? s->rel : 0;
}
/* the keeper said no to it: not again for this release */
static inline void uh_decline(uh_store_t *s) { if (s->rel > s->no) s->no = s->rel; }
/* ... or to a release update mode's real check offered (NOT NOW there): that one, and the hint's if it is older */
static inline void uh_decline_to(uh_store_t *s, uint32_t rel) { if (!rel) { uh_decline(s); return; } if (rel > s->no) s->no = rel; }
/* the boot's line: once per release (true: show it now, and it is marked shown) */
static inline bool uh_boot_line(uh_store_t *s, uint32_t running) {
    const uint32_t o = uh_offer(s, running);
    if (!o || s->seen >= o) return false;
    s->seen = o; return true;
}
/* update mode's real check found `latest` (the signed channel's manifest): the hint is never ahead of it */
static inline bool uh_real(uh_store_t *s, uint32_t latest) {
    bool ch = false;
    if (!latest) return false;
    if (s->rel > latest) { s->rel = latest; ch = true; }
    if (s->no > latest) { s->no = 0; ch = true; }
    if (s->seen > latest) { s->seen = 0; ch = true; }
    return ch;
}
/* version.h's packing -> "0.4.5" (".d" only when not 0) */
static inline void uh_words(uint32_t rel, char *out, size_t cap) {
    char b[20]; int n = 0; const unsigned a = rel >> 24, m = rel >> 16 & 255, p = rel >> 8 & 255, d = rel & 255;
    unsigned v[4] = { a, m, p, d };
    for (int k = 0; k < (d ? 4 : 3); k++) {
        if (k) b[n++] = '.';
        if (v[k] >= 100) b[n++] = (char)('0' + v[k] / 100);
        if (v[k] >= 10) b[n++] = (char)('0' + v[k] / 10 % 10);
        b[n++] = (char)('0' + v[k] % 10);
    }
    b[n] = 0;
    if (cap) { size_t l = (size_t)n < cap - 1 ? (size_t)n : cap - 1; memcpy(out, b, l); out[l] = 0; }
}
#endif
