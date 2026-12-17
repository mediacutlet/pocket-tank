/* pt_inflate.c - a raw-deflate (RFC 1951) decoder for the SIM (0.4.5, THE APP'S ROOM: common/bg_thumbs_big_z.inc).
 *
 * The boards unpack with the chip ROM's own inflater (tinfl); the sim has no ROM, so it has this one, written plainly
 * after the RFC. --selftest-bgt-pack checks that what either unpacks equals bg_thumbs_big.inc byte for byte, and the
 * board's boot checks its own result against BGT_RAW_HASH. Output must fit out_n exactly; anything malformed
 * (a bad block type, a code past its table, a distance before the start, running out of input or of room) returns false. */
#include "pt_inflate.h"
#include <string.h>

typedef struct { const uint8_t *in; size_t n, pos; uint32_t bits; int cnt; bool bad; } br_t;

static int bit(br_t *b) {
    if (!b->cnt) {
        if (b->pos >= b->n) { b->bad = true; return 0; }
        b->bits = b->in[b->pos++]; b->cnt = 8;
    }
    const int v = b->bits & 1; b->bits >>= 1; b->cnt--;
    return v;
}
static unsigned bits(br_t *b, int k) { unsigned v = 0; for (int i = 0; i < k; i++) v |= (unsigned)bit(b) << i; return v; }

typedef struct { uint16_t count[16]; uint16_t sym[320]; } huff_t;   /* canonical: how many codes of each length, the symbols in order */

static bool build(huff_t *h, const uint8_t *len, int n) {
    uint16_t offs[16];
    memset(h->count, 0, sizeof h->count);
    for (int i = 0; i < n; i++) h->count[len[i]]++;
    h->count[0] = 0;
    int left = 1;
    for (int l = 1; l < 16; l++) { left <<= 1; left -= h->count[l]; if (left < 0) return false; }   /* over-subscribed */
    offs[1] = 0;
    for (int l = 1; l < 15; l++) offs[l + 1] = offs[l] + h->count[l];
    for (int i = 0; i < n; i++) if (len[i]) h->sym[offs[len[i]]++] = (uint16_t)i;
    return true;
}
static int decode(br_t *b, const huff_t *h) {
    int code = 0, first = 0, index = 0;
    for (int l = 1; l < 16; l++) {
        code |= bit(b);
        const int c = h->count[l];
        if (code - c < first) return h->sym[index + (code - first)];
        index += c; first += c; first <<= 1; code <<= 1;
        if (b->bad) return -1;
    }
    return -1;
}

static const uint16_t LBASE[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
static const uint8_t  LEXT[29]  = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
static const uint16_t DBASE[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
static const uint8_t  DEXT[30]  = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };

static bool codes(br_t *b, const huff_t *lit, const huff_t *dist, uint8_t *out, size_t out_n, size_t *op) {
    for (;;) {
        const int s = decode(b, lit);
        if (s < 0 || b->bad) return false;
        if (s < 256) { if (*op >= out_n) return false; out[(*op)++] = (uint8_t)s; continue; }
        if (s == 256) return true;
        if (s > 285) return false;
        const size_t len = LBASE[s - 257] + bits(b, LEXT[s - 257]);
        const int ds = decode(b, dist);
        if (ds < 0 || ds > 29 || b->bad) return false;
        const size_t d = DBASE[ds] + bits(b, DEXT[ds]);
        if (d > *op || *op + len > out_n) return false;
        for (size_t i = 0; i < len; i++, (*op)++) out[*op] = out[*op - d];
    }
}

bool pt_inflate_raw(const uint8_t *in, size_t in_n, uint8_t *out, size_t out_n) {
    br_t b = { in, in_n, 0, 0, 0, false };
    static huff_t lit, dist;   /* (the sim: one caller at a time) */
    size_t op = 0; int last;
    do {
        last = bit(&b);
        const unsigned type = bits(&b, 2);
        if (b.bad) return false;
        if (type == 0) {                                   /* stored */
            b.cnt = 0;
            if (b.pos + 4 > b.n) return false;
            const unsigned len = b.in[b.pos] | b.in[b.pos + 1] << 8, nlen = b.in[b.pos + 2] | b.in[b.pos + 3] << 8;
            b.pos += 4;
            if ((len ^ 0xffffu) != nlen || b.pos + len > b.n || op + len > out_n) return false;
            memcpy(out + op, b.in + b.pos, len); b.pos += len; op += len;
        } else if (type == 1) {                            /* fixed codes */
            uint8_t l[288];
            int i = 0;
            for (; i < 144; i++) l[i] = 8;
            for (; i < 256; i++) l[i] = 9;
            for (; i < 280; i++) l[i] = 7;
            for (; i < 288; i++) l[i] = 8;
            build(&lit, l, 288);
            for (i = 0; i < 30; i++) l[i] = 5;
            build(&dist, l, 30);
            if (!codes(&b, &lit, &dist, out, out_n, &op)) return false;
        } else if (type == 2) {                            /* dynamic codes */
            static const uint8_t ORD[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
            const int nlen = bits(&b, 5) + 257, ndist = bits(&b, 5) + 1, ncode = bits(&b, 4) + 4;
            if (nlen > 286 || ndist > 30) return false;
            uint8_t l[320] = { 0 };
            for (int i = 0; i < ncode; i++) l[ORD[i]] = (uint8_t)bits(&b, 3);
            huff_t cl;
            if (b.bad || !build(&cl, l, 19)) return false;
            memset(l, 0, sizeof l);
            for (int i = 0; i < nlen + ndist;) {
                const int s = decode(&b, &cl);
                if (s < 0 || b.bad) return false;
                if (s < 16) { l[i++] = (uint8_t)s; continue; }
                int rep; uint8_t v = 0;
                if (s == 16) { if (!i) return false; v = l[i - 1]; rep = 3 + bits(&b, 2); }
                else if (s == 17) rep = 3 + bits(&b, 3);
                else rep = 11 + bits(&b, 7);
                if (i + rep > nlen + ndist) return false;
                while (rep--) l[i++] = v;
            }
            if (!l[256]) return false;                     /* no end-of-block code */
            if (!build(&lit, l, nlen) || !build(&dist, l + nlen, ndist)) return false;
            if (!codes(&b, &lit, &dist, out, out_n, &op)) return false;
        } else return false;
    } while (!last);
    return op == out_n;
}
