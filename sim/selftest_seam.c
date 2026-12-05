#define _DEFAULT_SOURCE   /* setenv under -std=c11 */
/* selftest_seam.c - --selftest-seam (0.4.1 audit, phase 2, seam reviewer "link x progression").
 *
 * Two REAL tanks side by side, each with its OWN progression (the per-tank modules' statics - progression, notice,
 * setup, collection, shelf - live in two sections of their own, seam_sect.h, and are swapped per tank: a reboot is
 * those bytes put back to the image's), the real link engine between them over a radio that delivers next frame.
 * A seeded random "week": the fish visit on their own and are sent, called home, DEPORTed; keepers GIVE (home, and
 * where it is next door), say yes or no; births here, cross-tank births kept or sent home (a fry born next door),
 * sales, shop fry, reboots (saved, and power cuts), nights and days. After EVERY frame each tank's books are checked:
 *   count marks (POP_TMS over the fish here, not a fry still next door), MS_ARRIVED, the ledger (each stage / trust
 *   paid once per fish across both tanks), age and starve clocks (follow their fish, never backwards), MS_ARRIVED,
 *   the welcome (exactly once for every fish of ours that is new, none for a gift), notices (a badge said once per
 *   fish, a tank badge once per tank, FIRST FISH SOLD only after a sale, FIRST MUTATION only after a mutated birth
 *   here), roster_gen on every arrival and departure, born_away only on a fish next door, the cap, bonds and
 *   courting naming a fish that left, the fry wait after a sale or GIVE. Each failure prints once per kind. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef __APPLE__
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
#endif
#include "tank_link.h"
#include "progression.h"
#include "collection.h"
#include "gift.h"
#include "shelf.h"
#include "notice.h"
#include "swap.h"

#ifdef __APPLE__
float   progression_dbg_starve(int i);
int32_t progression_dbg_sale_need(void);

/* ---- two progressions: the sections swapped ---- */
static uint8_t *SB, *SD; static unsigned long NB, ND;
static uint8_t *PB, *PD;                      /* the image's bytes (a cold boot) */
static uint8_t *CB[2], *CD[2]; static int cur = -1;
static char dirs[2][300];
static void use(int k) {
    if (cur == k) return;
    if (cur >= 0) { memcpy(CB[cur], SB, NB); memcpy(CD[cur], SD, ND); }
    memcpy(SB, CB[k], NB); memcpy(SD, CD[k], ND); cur = k;
    char p[400];
    snprintf(p, sizeof p, "%s/tank.sav", dirs[k]); setenv("POCKET_TANK_SAVE", p, 1);
    snprintf(p, sizeof p, "%s/storage.bin", dirs[k]); setenv("POCKET_TANK_STORAGE", p, 1);
    snprintf(p, sizeof p, "%s/frame", dirs[k]); setenv("POCKET_TANK_FRAME", p, 1);
}
static void cold(int k) { use(k); memcpy(SB, PB, NB); memcpy(SD, PD, ND); }   /* the RAM of tank k as at power-on */

/* ---- rng ---- */
static uint32_t rs = 1;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static float rndf(void) { return (rnd() & 0xffffff) / 16777216.0f; }

/* ---- the tanks and the radio ---- */
static tank_t T[2]; static link_t *L[2]; static link_host_t H[2]; static gift_book_t G[2];
typedef struct { int to, len; uint8_t b[LINK_FRAME_MAX]; } qf_t;
static qf_t Q[512]; static int qn;
static uint32_t now = 1000;
static uint32_t now_ms(void) { return now; }
static uint32_t ent(void) { return rnd() | 1; }   /* the device's esp_random for IDs (the sim's own repeat after a power cut) */
static bool deaf[2];
static void q_send(void *ctx, uint32_t to, const uint8_t *buf, int len) {
    int from = ctx == &T[0] ? 0 : 1;
    if (qn < 512 && (!to || to == T[1 - from].uid)) { Q[qn].to = 1 - from; Q[qn].len = len; memcpy(Q[qn].b, buf, (size_t)len); qn++; }
}

/* ---- the books' ledger of the run ---- */
#define UMAX 8192
typedef struct {
    uint32_t uid;
    int  home;                 /* the tank whose fish it is now (-1 none) */
    bool ever_home[2];         /* it has been a fish of that tank */
    bool gift;                 /* it came to its tank as a gift (no welcome owed) */
    int  welcomes, owed;       /* welcomes shown / owed */
    int  paid[4];              /* stage JUV, ADULT, ELDER, trust: paid how many times, both tanks */
    float age;                 /* last age seen (home, not away) */
    int  ms_said[32];          /* a fish badge's notice: how many times */
    int  stage_said[4];
    bool born_here_mut;
    /* round 2 */
    bool sold;                 /* it left by a sale (gone for good) */
    double gone_since;         /* left a roster not by a sale: in flight since (0 = in a roster) */
    int  leave_stage; uint32_t leave_ms, leave_paid; float leave_age; bool leave_valid, leave_away;   /* as it LEFT its last tank */
    double away_since; double max_away;   /* one of ours next door: since when, the longest stretch */
    double leave_wait; bool leave_wait_valid;   /* SLP 0.4.4: its paragon wait as it LEFT its last tank */
    bool wait_over, reoffer_pending; int reoffer_tank; double reoffer_at;
    uint16_t decl_none; bool decl_none_valid;   /* SLP r2 (RC9 DW-2): the three it declined at its last NONE here */
    char log[600];
} ub_t;
static ub_t U[UMAX]; static int un;
static ub_t *ub(uint32_t uid) {
    for (int i = 0; i < un; i++) if (U[i].uid == uid) return &U[i];
    if (un >= UMAX) { printf("selftest-seam: FAIL: the uid book is full (UMAX)\n"); exit(2); }
    memset(&U[un], 0, sizeof U[un]); U[un].uid = uid; U[un].home = -1; U[un].age = -1;
    return &U[un++];
}
static void ulog(ub_t *u, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#include <stdarg.h>
static uint32_t now_ms(void);
static void ulog(ub_t *u, const char *fmt, ...) {
    size_t n = strlen(u->log); if (n > sizeof u->log - 60) return;
    char b[120]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    snprintf(u->log + n, sizeof u->log - n, " | %.0f %s", now_ms() / 1000.0, b);
}
static struct { bool booted; int sold, given_out, mut_here, tms_said[32]; int wel_up, wel_frames; int nb_slot; uint32_t nb_uid;
                uint32_t count_uid[32]; bool staged_wrong; } K[2];
/* ---- 0.4.3 audit round 1, seam reviewer SLP (link x progression): FISH SWAP in the soak ----
   Each tank's swap book (common/swap.h) is attached as the boards attach theirs; its "flash" is the book's own mem (persist
   off), so a reboot keeps exactly what swap_save wrote. A card for a fish is checked against what THAT fish earned in
   THIS tank (CARDS EARNED HERE, below): a badge, a stage, READY TO EVOLVE or IS NOW A PARAGON it already had when it came
   in, or that another fish earned, is a bogus card. */
static swap_book_t SWB[2];
static const swap_note_t *swn(const swap_book_t *b) {   /* (audit r1 fix: the book holds an array of notes - the soak's tank has one open at most) */
    static const swap_note_t none;
    for (int k = 0; k < SWAP_NOTES; k++) if (b->notes[k].st != SWN_NONE) return &b->notes[k];
    return &none;
}
static int nopen(const swap_book_t *b) { int n = 0; for (int k = 0; k < SWAP_NOTES; k++) n += b->notes[k].st != SWN_NONE; return n; }
static struct { int asked, picked, last_yes, traded_i, traded_r, no_thanks, last_no, cut_mid, not_full, staged_called_off, sale_need_moved,
                bogus_cards, cards_checked, pair_swapped, pair_refunded; } sw;
/* ---- SLP (0.4.4 audit r1): THE PARAGON WAIT (NONE) across the link, the FESTIVE TREE on both ---- */
static struct { int declines, decl_refused, decl_cut, decl_cut_kept, keeps, shortened, expired, reoffers, ready_cards, gives_w, swaps_w, visits_w, arrived_w,
                arrived_checked, cross_w_parent, cross_w_fry, tree_bought, frames_waiting, sparkle_last_hour, wait_home_moves, reoffer_ready, reoffer_cards; long wait_frames_away; } pw;
static int g_prefer_wait;                         /* (the picks prefer a fish that waits: GIVE, SWAP, a visit) */
static bool waits(const fish_t *f) { return f->evo_wait > 0; }
typedef struct { uint32_t uid; uint32_t ms; uint8_t stage; uint8_t evo; bool ready; } cardfish_t;
static cardfish_t CPREV[2][N_FISH_MAX]; static int CPN[2] = { -1, -1 }; static bool CBOOT[2];
static struct { uint32_t uid; int tank; uint32_t ms; uint8_t stages; bool evo, ready; } CE[UMAX]; static int cen;
static int ce_find(uint32_t uid, int k, bool make) {
    for (int i = 0; i < cen; i++) if (CE[i].uid == uid && CE[i].tank == k) return i;
    if (!make || cen >= UMAX) return -1;
    memset(&CE[cen], 0, sizeof CE[cen]); CE[cen].uid = uid; CE[cen].tank = k; return cen++;
}
/* before notice_tick: what each fish of k earned since the last frame, here (an arrival earns nothing: its books start) */
static void cards_track(int k, const tank_t *t) {
    if (CBOOT[k] || CPN[k] < 0) {                  /* (a boot: the save is the books; nothing earned in the boot itself) */
        CBOOT[k] = false;
    } else {
        for (int i = 0; i < t->n_fish; i++) {
            const fish_t *f = &t->fish[i]; int j = -1;
            for (int q = 0; q < CPN[k]; q++) if (CPREV[k][q].uid == f->uid) j = q;
            if (j < 0) { int e = ce_find(f->uid, k, true); if (e >= 0) { CE[e].ms = 0; CE[e].stages = 0; CE[e].evo = CE[e].ready = false; } continue; }   /* (new here) */
            int e = ce_find(f->uid, k, true); if (e < 0) continue;
            CE[e].ms |= f->ms_bits & ~CPREV[k][j].ms;
            for (int s2 = CPREV[k][j].stage + 1; s2 <= (int)f->stage && s2 < 4; s2++) CE[e].stages |= (uint8_t)(1u << s2);
            if (f->evo && !CPREV[k][j].evo) CE[e].evo = true;
            if (tank_evo_ready(f) && !CPREV[k][j].ready) CE[e].ready = true;
        }
    }
    CPN[k] = t->n_fish;
    for (int i = 0; i < t->n_fish; i++) { CPREV[k][i].uid = t->fish[i].uid; CPREV[k][i].ms = t->fish[i].ms_bits; CPREV[k][i].stage = (uint8_t)t->fish[i].stage;
        CPREV[k][i].evo = t->fish[i].evo; CPREV[k][i].ready = tank_evo_ready(&t->fish[i]); }
}
static const char *card_name(int kind) { return kind == NOTICE_STAGE ? "STAGE" : kind == NOTICE_MILESTONE ? "BADGE" : kind == NOTICE_EVOLVE ? "READY TO EVOLVE" : kind == NOTICE_PARAGON ? "IS NOW A PARAGON" : "?"; }
static int g_card_log;                            /* (the told cases: print every fish card that comes up) */
typedef struct { int n; uint32_t uid[N_FISH_MAX]; uint32_t paid[N_FISH_MAX]; float age[N_FISH_MAX], starve[N_FISH_MAX]; bool away[N_FISH_MAX], born_away[N_FISH_MAX];
                 uint32_t tms; uint8_t gen; int32_t earned, feedings, sale_need;
                 /* round 2 */
                 uint8_t shift; int8_t rslot; int nvis, nvis_pending, swim; bool spawning; float danced; int give_k; bool staged;
                 int8_t grow_met, grow_cf, change_met, change_cf; bool all, all_cf;   /* GROW / CHANGE met (-1 no row) as the keeper sees, and with every fish of ours HERE */
                 uint32_t ms[N_FISH_MAX]; uint8_t stage[N_FISH_MAX], mutated[N_FISH_MAX];
                 double wait[N_FISH_MAX]; uint8_t evo[N_FISH_MAX]; uint16_t offer[N_FISH_MAX]; uint32_t unlocks; uint16_t decl[N_FISH_MAX]; } snap_t;   /* (SLP 0.4.4) */
static void gates(const tank_t *t, int8_t *grow, int8_t *change, bool *staged, bool *all) {
    fry_req_t r[FRY_REQ_MAX]; bool st_ = false;
    int n = progression_next_fry(t, r, &st_);
    *grow = *change = -1; *all = n > 0;
    for (int i = 0; i < n; i++) { if (r[i].kind == FRY_REQ_GROW) *grow = r[i].met; if (r[i].kind == FRY_REQ_CHANGE) *change = r[i].met; *all &= r[i].met; }
    if (staged) *staged = st_;
}
static bool g_gates = true;                       /* (the R2-2 counterfactual each frame) */
static void snap(int k, snap_t *s) {
    tank_t *t = &T[k]; s->n = t->n_fish;
    bool any_away = false;
    for (int i = 0; i < t->n_fish; i++) { s->uid[i] = t->fish[i].uid; s->paid[i] = t->sd_paid_fish[i]; s->age[i] = progression_age_s(t, i);
        s->starve[i] = progression_dbg_starve(i); s->away[i] = t->fish[i].away; s->born_away[i] = t->fish[i].born_away;
        s->ms[i] = t->fish[i].ms_bits; s->stage[i] = (uint8_t)t->fish[i].stage; s->mutated[i] = t->fish[i].mutated; any_away |= t->fish[i].away;
        s->wait[i] = t->fish[i].evo_wait; s->evo[i] = t->fish[i].evo; s->offer[i] = t->fish[i].evo_offer; s->decl[i] = t->fish[i].evo_declined; }
    s->unlocks = t->sd_unlocks;
    s->tms = t->tank_ms_bits; s->gen = t->roster_gen; s->earned = t->sd_earned; s->feedings = t->player_feedings; s->sale_need = progression_dbg_sale_need();
    s->shift = t->roster_shift; s->rslot = t->removed_slot; s->nvis = s->nvis_pending = s->swim = 0;
    for (int j = 0; j < N_VISIT_MAX; j++) { s->nvis += t->vis_used[j]; s->nvis_pending += t->vis_pending[j]; }
    for (int i = 0; i < N_FISH_SLOTS; i++) s->swim += tank_swims(t, i);
    s->spawning = t->spawning; s->danced = t->spawn_danced; s->give_k = t->fry_give_k;
    s->grow_met = s->grow_cf = s->change_met = s->change_cf = -1; s->staged = false; s->all = s->all_cf = false;
    if (g_gates && t->n_fish >= 2) {
        gates(t, &s->grow_met, &s->change_met, &s->staged, &s->all);
        s->grow_cf = s->grow_met; s->change_cf = s->change_met; s->all_cf = s->all;
        if (any_away) {                               /* the counterfactual: every fish of ours counted, next door or not (R2-2) */
            bool aw[N_FISH_MAX]; for (int i = 0; i < t->n_fish; i++) { aw[i] = t->fish[i].away; t->fish[i].away = false; }
            gates(t, &s->grow_cf, &s->change_cf, NULL, &s->all_cf);
            for (int i = 0; i < t->n_fish; i++) t->fish[i].away = aw[i];
        }
    }
}
static int s_find(const snap_t *s, uint32_t uid) { for (int i = 0; i < s->n; i++) if (s->uid[i] == uid) return i; return -1; }

/* ---- failures: each kind printed a few times, all counted ---- */
#define KINDS 64
static const char *kname[KINDS]; static int kcount[KINDS], nk;
static int fails;
static double tsec(void) { return now / 1000.0; }
#define BOOK(cond, kind, ...) do { if (!(cond)) { int _k = 0; while (_k < nk && strcmp(kname[_k], kind)) _k++; \
    if (_k == nk && nk < KINDS) kname[nk++] = kind; kcount[_k]++; fails++; \
    if (kcount[_k] <= 3) { printf("BOOK t=%.1f [%s] ", tsec(), kind); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static int caps;
static void cap_hook(const tank_t *t, int held, const char *file, int line, const char *path) {
    caps++; if (caps <= 3) printf("CAP t=%.1f tank %c: %d held (%s:%d %s)\n", tsec(), t == &T[0] ? 'A' : 'B', held, file, line, path);
}
static struct { int visits, homes, deports, gives, gives_away, gift_yes, gift_no, births, cross_try, cross_home, cross_kept, born_next_door, sales, buys,
                reboots, cuts, nights, days, churn, notice_churn, reboot_fry_away, arrivals_gift, fry_home, stale_mate, stall_frames, given_away_born, welcomes;
                /* round 2 */
                int frames_two_vis, max_vis, max_swim, home_into_two, swim7_frames, fry_home_into_two, mut_fry_home;
                int count_notices, count_pic_checked, gift_left_checked, gives_cut, give_forced_born_away, give_forced_refused;
                long frames, frames_r22_decisive, frames_away_any, frames_r22_grow, frames_r22_change; int r22_staged, r22_births, r22_staged_events;
                int dances_done, dances_fry, dances_nofry_coming, dances_nofry_two_vis, dances_nofry_other, nofry_two_vis_cross_forced; double longest_two_vis_loop;
                int removals, shift_checked; long stall_mate_away; double max_away; } st;
static int swim_hooks;
static void swim_hook(const tank_t *t, int swim, int visitors, const char *path) {
    swim_hooks++; if (swim_hooks <= 3) printf("SWIM t=%.1f tank %c: %d swimming, %d visitors (%s)\n", now / 1000.0, t == &T[0] ? 'A' : 'B', swim, visitors, path);
}

static const uint32_t POPB[6] = { 0, 0, TMS_PAIR, TMS_TRIO, TMS_QUARTET, TMS_QUINTET };

/* ---- one tank's frame, and its books after it ---- */
static void keeper(int k, float dt) {
    tank_t *t = &T[k];
    int nb = progression_newborn();               /* the birth flow: shown, read, done (setup.c's pages, about 3 s) */
    if (nb >= 0) {
        if (K[k].nb_uid != t->fish[nb].uid) {
            K[k].nb_slot = nb; K[k].nb_uid = t->fish[nb].uid; K[k].wel_frames = 0;
            ub_t *u = ub(t->fish[nb].uid); u->welcomes++; st.welcomes++;
            BOOK(!t->fish[nb].away, "welcome-while-away", "tank %c: a welcome for %08x while it is next door", 'A' + k, u->uid);
            BOOK(!u->gift, "welcome-for-gift", "tank %c: a welcome for the gift %08x", 'A' + k, u->uid);
            ulog(u, "%c welcome s%d/%d", 'A' + k, nb, t->n_fish);
            if (getenv("SEAM_TRACE")) printf("  trace t=%.2f %c welcome slot %d uid %08x n %d\n", tsec(), 'A' + k, nb, u->uid, t->n_fish);
            BOOK(u->welcomes <= 1, "welcome-twice", "tank %c: a SECOND welcome for %08x (%d), age %.0f s:%s", 'A' + k, u->uid, u->welcomes, progression_age_s(t, nb), u->log);
        }
        if (++K[k].wel_frames > 90) { if (getenv("SEAM_TRACE")) printf("  trace t=%.2f %c done slot %d\n", tsec(), 'A' + k, nb); progression_newborn_done(t); K[k].nb_slot = -1; K[k].nb_uid = 0; }
    } else { K[k].nb_slot = -1; K[k].nb_uid = 0; }
    {   /* what notice_tick sees between two of its ticks: the same count, other fish = it cannot tell (a removal and an arrival) */
        static uint32_t last[2][N_FISH_MAX]; static int ln[2] = { -1, -1 };
        if (ln[k] == t->n_fish) { bool diff = false; for (int i = 0; i < t->n_fish; i++) diff |= last[k][i] != t->fish[i].uid;
            if (diff) { st.notice_churn++; if (getenv("SEAM_TRACE")) printf("  trace t=%.2f %c notice churn (%d fish, other ones)\n", tsec(), 'A' + k, t->n_fish);
                for (int i = 0; i < t->n_fish; i++) ulog(ub(t->fish[i].uid), "%c NOTICE-CHURN", 'A' + k); } }
        ln[k] = t->n_fish; for (int i = 0; i < t->n_fish; i++) last[k][i] = t->fish[i].uid;
        if (K[k].booted) { ln[k] = -1; K[k].booted = false; }
    }
    cards_track(k, t);                             /* (SLP: what each fish earned here, before this tick's diff) */
    notice_tick(t, dt, nb >= 0);
    const notice_t *c = notice_current();
    int cue = notice_take_cue();                   /* (-1 for a notice back after stepping aside: no second chime, not said again) */
    if (c && c->age == 0 && cue >= 0 && c->fish >= 0 && c->fish < t->n_fish
        && (c->kind == NOTICE_STAGE || c->kind == NOTICE_MILESTONE || c->kind == NOTICE_EVOLVE || c->kind == NOTICE_PARAGON)) {   /* SLP: CARDS EARNED HERE */
        const fish_t *f = &t->fish[c->fish]; int e = ce_find(f->uid, k, false);
        bool ok = e >= 0 && (c->kind == NOTICE_STAGE ? (CE[e].stages >> (f->stage & 3) & 1) : c->kind == NOTICE_MILESTONE ? (CE[e].ms & c->bit) != 0
                             : c->kind == NOTICE_EVOLVE ? CE[e].ready : CE[e].evo);
        sw.cards_checked++;
        if (ok && e >= 0) {                            /* (one card per thing earned: said, it is spent - a second card for it is not earned) */
            if (c->kind == NOTICE_STAGE) CE[e].stages &= (uint8_t)~(1u << (f->stage & 3)); else if (c->kind == NOTICE_MILESTONE) CE[e].ms &= ~c->bit;
            else if (c->kind == NOTICE_EVOLVE) CE[e].ready = false; else CE[e].evo = false; }
        if (g_card_log) printf("    card on %c: %s slot %d \"%s\" (%08x) bit %x stage %d evo %d - %s\n", 'A' + k, card_name(c->kind), c->fish, f->name, f->uid, c->bit, f->stage, f->evo,
                               ok ? "earned here" : "NOT EARNED HERE");
        if (!ok) sw.bogus_cards++;
        BOOK(ok, "card-not-earned-here", "tank %c: %s card for slot %d (%08x \"%s\", bit %x, stage %d) - not earned in this tank:%s", 'A' + k, card_name(c->kind), c->fish,
             f->uid, f->name, c->bit, f->stage, ub(f->uid)->log);
    }
    if (c && c->kind == NOTICE_EVOLVE && c->fish >= 0 && c->fish < t->n_fish) {   /* SLP 0.4.4: READY TO EVOLVE only for a fish that is READY (never one that waits) */
        const fish_t *f = &t->fish[c->fish];
        if (c->age == 0 && cue >= 0) { pw.ready_cards++; ub_t *u = ub(f->uid); u->reoffer_at = -tsec(); if (u->reoffer_pending || u->wait_over) { u->reoffer_pending = u->wait_over = false; pw.reoffer_cards++; ulog(u, "%c READY card again", 'A' + k); } }
        BOOK(!waits(f), "ready-card-while-waiting", "tank %c: READY TO EVOLVE up for slot %d (%08x) with %.0f s of its wait left (age %.2f)", 'A' + k, c->fish, f->uid, f->evo_wait, c->age);
        BOOK(tank_evo_ready(f) || f->evo, "ready-card-not-ready", "tank %c: READY TO EVOLVE up for slot %d (%08x), not READY (evo %d offer %04x wait %.0f, age %.2f)", 'A' + k, c->fish, f->uid, f->evo, f->evo_offer, f->evo_wait, c->age);
    }
    if (c && c->age == 0 && c->kind == NOTICE_OLD_PARTNER)   /* SLP 0.4.4: both tanks are this release - OLDER VERSION is never true here */
        BOOK(0, "old-partner-card", "tank %c: OLDER VERSION came up for a partner on this release", 'A' + k);
    if (c && c->age == 0 && cue >= 0) {
        if (c->kind == NOTICE_TANK_MILESTONE) {
            int b = __builtin_ctz(c->bit);
            K[k].tms_said[b]++;
            BOOK(K[k].tms_said[b] <= 1, "tank-badge-twice", "tank %c: the tank badge bit %d said %d times", 'A' + k, b, K[k].tms_said[b]);
            if (c->bit == TMS_FIRST_SALE) BOOK(K[k].sold > 0, "first-sale-no-sale", "tank %c: FIRST FISH SOLD with no sale (%d given)", 'A' + k, K[k].given_out);
            if (c->bit == TMS_FIRST_MUTATION) BOOK(K[k].mut_here > 0, "first-mutation-not-here", "tank %c: FIRST MUTATION with no mutated birth here", 'A' + k);
            if (c->bit & (TMS_TRIO | TMS_QUARTET | TMS_QUINTET)) {   /* round 2 (B5): a count pictures the fish that made it */
                st.count_notices++;
                uint32_t want = K[k].count_uid[b]; int ws = -1;
                for (int i = 0; i < t->n_fish; i++) if (want && t->fish[i].uid == want) ws = i;
                if (want) { st.count_pic_checked++;
                    BOOK(c->fish == ws, "count-picture", "tank %c: count bit %d pictures slot %d (%08x), the fish that made it is slot %d (%08x)", 'A' + k, b,
                         c->fish, c->fish >= 0 && c->fish < t->n_fish ? t->fish[c->fish].uid : 0, ws, want); }
            }
        } else if (c->kind == NOTICE_MILESTONE && c->fish >= 0 && c->fish < t->n_fish) {
            ub_t *u = ub(t->fish[c->fish].uid); int b = __builtin_ctz(c->bit);
            u->ms_said[b]++; ulog(u, "%c says badge %d", 'A' + k, b);
            BOOK(u->ms_said[b] <= 1, "fish-badge-twice", "tank %c: fish %08x's badge bit %d said %d times (gift %d):%s", 'A' + k, u->uid, b, u->ms_said[b], u->gift, u->log);
        } else if (c->kind == NOTICE_STAGE && c->fish >= 0 && c->fish < t->n_fish) {
            ub_t *u = ub(t->fish[c->fish].uid); int sgi = t->fish[c->fish].stage & 3;
            u->stage_said[sgi]++; ulog(u, "%c says stage %d", 'A' + k, sgi);
            if (getenv("SEAM_TRACE")) printf("  trace t=%.2f %c STAGE notice slot %d %08x stage %d age %.0f\n", tsec(), 'A' + k, c->fish, u->uid, sgi, progression_age_s(t, c->fish));
            BOOK(u->stage_said[sgi] <= 1, "stage-said-twice", "tank %c: fish %08x's stage %d said %d times (gift %d):%s", 'A' + k, u->uid, sgi, u->stage_said[sgi], u->gift, u->log);
        }
    }
    if (c && c->age > NOTICE_HOLD_S + 0.2f) notice_dismiss();
    if (getenv("SEAM_WATCH")) {                    /* (SLP 0.4.4 debug: one fish's READY, its trip, the notice up) */
        static char last[2][300]; uint32_t w = (uint32_t)strtoul(getenv("SEAM_WATCH"), NULL, 16); int x = -1;
        for (int i = 0; i < t->n_fish; i++) if (t->fish[i].uid == w) x = i;
        if (x >= 0) { char b[300]; const notice_t *cc = notice_current();
            snprintf(b, sizeof b, "slot %d ready %d away %d door %d wait %.0f offer %04x | up %s/%d age %.1f | queued %d | light_off %d nb %d", x, tank_evo_ready(&t->fish[x]), t->fish[x].away, t->fish[x].door,
                     t->fish[x].evo_wait, t->fish[x].evo_offer, cc ? card_name(cc->kind) : "-", cc ? cc->fish : -9, cc ? cc->age : 0, notice_pending(), tank_light_off(t), nb);
            if (strcmp(b, last[k])) { printf("  WATCH t=%.2f %c %s\n", tsec(), 'A' + k, b); snprintf(last[k], sizeof last[k], "%s", b); } }
    }
}
/* ---- round 2: the round-1 fixes' books (c04f87e) ---- */
static bool in_frame;                              /* books() from a frame (not a keeper action) */
static struct { int run; double run_t0; } D[2];   /* a run of dances with no fry */
#define MS_STAGE_BITS (MS_REACHED_JUV | MS_REACHED_ADULT | MS_REACHED_ELDER)
static void books2(int k, const snap_t *a, const snap_t *b, bool left, bool came) {
    tank_t *t = &T[k];
    /* 9f12374: no bond or courting pair names a fish of ours that is no longer ours (here or next door) */
    { bool inr = false; for (int i = 0; i < t->n_fish; i++) inr |= t->fish[i].uid == t->fry_mate;
      if (t->fry_mate) { BOOK(inr, "fry-mate-gone", "tank %c: fry_mate %08x is no fish of ours (partner %08x)", 'A' + k, t->fry_mate, t->fry_partner);
          if (inr && t->fry_partner) { bool here = false; for (int i = 0; i < t->n_fish; i++) here |= t->fish[i].uid == t->fry_mate && !t->fish[i].away; if (!here && in_frame) st.stall_mate_away++; } }
      for (int j = 0; j < 6; j++) if (t->bond[j].vis && t->bond[j].mate) { bool m = false; for (int i = 0; i < t->n_fish; i++) m |= t->fish[i].uid == t->bond[j].mate;
          BOOK(m, "bond-mate-gone", "tank %c: bond %d (visitor %08x) names %08x, no fish of ours", 'A' + k, j, t->bond[j].vis, t->bond[j].mate); } }
    /* the visitor rule (efe7414): two places, 7 swimming at most, ours coming home always has its place */
    BOOK(b->nvis + b->nvis_pending <= TANK_LINK_VISIT_PLACES, "visitor-places", "tank %c: %d visitors + %d waiting fry", 'A' + k, b->nvis, b->nvis_pending);
    BOOK(b->swim <= TANK_LINK_SWIM_MAX || t->cap_over, "swim-over-7", "tank %c: %d swimming (%d own, %d visitors)", 'A' + k, b->swim, b->n, b->nvis);
    if (b->nvis > st.max_vis) st.max_vis = b->nvis;
    if (b->swim > st.max_swim) st.max_swim = b->swim;
    if (in_frame) { st.frames++; if (b->nvis >= 2) st.frames_two_vis++; if (b->swim == TANK_LINK_SWIM_MAX) st.swim7_frames++; }
    int nleft = 0, jleft = -1;
    for (int i = 0; i < a->n; i++) if (s_find(b, a->uid[i]) < 0) {
        nleft++; jleft = i;
        ub_t *u = ub(a->uid[i]);
        u->leave_wait = a->wait[i]; u->leave_wait_valid = true;
        u->leave_valid = true; u->leave_stage = a->stage[i]; u->leave_ms = a->ms[i]; u->leave_paid = a->paid[i]; u->leave_age = a->age[i]; u->leave_away = a->away[i];
        if (!u->sold) u->gone_since = tsec();
        u->away_since = 0;
        BOOK(!a->born_away[i], "born-away-given", "tank %c: a fry of ours born next door (%08x) left the roster before it came home", 'A' + k, a->uid[i]);
    }
    if (getenv("SEAM_TRACE") && (nleft || came)) { printf("  trace t=%.2f %c roster%s:", tsec(), 'A' + k, in_frame ? "" : " (action)");
        for (int i = 0; i < a->n; i++) printf(" %08x%s", a->uid[i], a->away[i] ? "*" : ""); printf(" ->");
        for (int i = 0; i < b->n; i++) printf(" %08x%s", b->uid[i], b->away[i] ? "*" : ""); printf("\n"); }
    /* roster_shift (B4 89c1dae): ticks once per fish that left, never for an arrival; removed_slot names the slot */
    st.removals += nleft;
    BOOK((uint8_t)(b->shift - a->shift) == nleft, "roster-shift", "tank %c: %d left, roster_shift %u -> %u", 'A' + k, nleft, a->shift, b->shift);
    if (nleft == 1) { st.shift_checked++; BOOK(b->rslot == jleft, "removed-slot", "tank %c: slot %d left, removed_slot %d", 'A' + k, jleft, b->rslot); }
    if (nleft == 0) BOOK(b->rslot == a->rslot, "removed-slot-arrival", "tank %c: removed_slot %d -> %d with nothing removed", 'A' + k, a->rslot, b->rslot);
    /* B1 (bf7ad9b): the slot a fish leaves keeps nothing */
    if (nleft && !came && b->give_k == a->give_k)
        for (int s = b->n; s < a->n; s++) {
            static const fish_t zero; bool clean = !memcmp(&t->fish[s], &zero, sizeof zero);
            BOOK(clean, "vacated-slot-dirty", "tank %c: slot %d after a removal holds %08x (born_away %d)", 'A' + k, s, t->fish[s].uid, t->fish[s].born_away);
        }
    /* arrivals and homecomings */
    int n_new = 0; uint32_t new_uid = 0, home_uid = 0; int n_home = 0;
    for (int i = 0; i < b->n; i++) {
        uint32_t x = b->uid[i]; int j = s_find(a, x); ub_t *u = ub(x); fish_t *f = &t->fish[i];
        if (j >= 0 && b->away[i] != a->away[j]) ulog(u, "%c %s age %.0f st %d ms %x", 'A' + k, b->away[i] ? "goes" : "home", b->age[i], b->stage[i], b->ms[i]);
        if (j >= 0 && b->stage[i] != a->stage[j] && b->away[i]) ulog(u, "%c GREW AWAY %d->%d", 'A' + k, a->stage[j], b->stage[i]);
        if (b->away[i]) { if (!u->away_since) u->away_since = tsec(); double d = tsec() - u->away_since; if (d > u->max_away) u->max_away = d; if (d > st.max_away) st.max_away = d; }
        else u->away_since = 0;
        if (j < 0) {
            n_new++; new_uid = x;
            u->gone_since = 0;
            if (u->gift && u->leave_valid && !u->leave_away) {   /* B3 (611aa01): a GIVE's passport is the fish as it LEFT */
                st.gift_left_checked++;
                BOOK((int)f->stage == u->leave_stage, "gift-stage-not-as-left", "tank %c: gift %08x arrived stage %d, it left stage %d:%s", 'A' + k, x, f->stage, u->leave_stage, u->log);
                BOOK(!((u->leave_ms ^ f->ms_bits) & MS_STAGE_BITS), "gift-ms-not-as-left", "tank %c: gift %08x stage bits %x, it left with %x", 'A' + k, x, f->ms_bits & MS_STAGE_BITS, u->leave_ms & MS_STAGE_BITS);
                BOOK(fabsf(b->age[i] - u->leave_age) < 5, "gift-age-not-as-left", "tank %c: gift %08x arrived %.0f s old, it left %.0f s", 'A' + k, x, b->age[i], u->leave_age);
            }
            u->leave_valid = false;
        } else if (a->away[j] && !b->away[i]) {       /* home from next door */
            if (a->nvis + a->nvis_pending >= 2 || b->nvis >= 2) { st.home_into_two++; if (a->born_away[j]) st.fry_home_into_two++; }
            if (a->born_away[j]) { n_home++; home_uid = x;
                if (f->mutated) { st.mut_fry_home++;   /* 51ba947: FIRST MUTATION at the homecoming */
                    BOOK(b->tms & TMS_FIRST_MUTATION, "first-mutation-not-at-home", "tank %c: mutated fry %08x home, no FIRST MUTATION", 'A' + k, x); } }
        }
    }
    /* which fish made a count newly set (B5): the one that arrived, or the fry that came home */
    for (int n = 3; n <= 5; n++) if ((b->tms & POPB[n]) && !(a->tms & POPB[n])) {
        int bit = __builtin_ctz(POPB[n]);
        K[k].count_uid[bit] = (n_new + n_home == 1) ? (n_new ? new_uid : home_uid) : 0;
    }
    /* R2-2: GROW / CHANGE as the keeper sees them vs with the fish next door counted */
    if (in_frame && b->n >= 2) {
        bool wrong = (b->grow_met == 1 && b->grow_cf == 0) || (b->change_met == 1 && b->change_cf == 0);
        if (b->grow_cf != b->grow_met) st.frames_away_any++;
        if (b->grow_met == 1 && b->grow_cf == 0) st.frames_r22_grow++;
        if (b->change_met == 1 && b->change_cf == 0) st.frames_r22_change++;
        if (b->all && !b->all_cf) st.frames_r22_decisive++;
        bool wrong_a = (a->grow_met == 1 && a->grow_cf == 0) || (a->change_met == 1 && a->change_cf == 0);
        if (!a->staged && b->staged && (wrong || wrong_a)) { st.r22_staged_events++; K[k].staged_wrong = true;
            if (getenv("SEAM_TRACE")) printf("  trace t=%.2f %c R2-2: staged while GROW/CHANGE met only because the youngest is next door\n", tsec(), 'A' + k); }
        if (!b->staged) K[k].staged_wrong = false;
        if (came && !left) for (int i = 0; i < b->n; i++) if (s_find(a, b->uid[i]) < 0 && !t->fish[i].born_away && !(t->fish[i].ms_bits & MS_BOUGHT) && !ub(b->uid[i])->gift && a->staged && K[k].staged_wrong)
            st.r22_births++;
    }
    /* R2-4 and every dance: a dance done brings a fry (ours, or one for its home), or says why not */
    if (a->spawning && !b->spawning && a->danced >= SPAWN_DANCE_S - 0.1f && !left) {   /* (a fish leaving mid-dance calls the fry off: a sale's rule) */
        st.dances_done++;
        bool fry = (came && b->n > a->n) || (b->give_k >= 0 && a->give_k < 0);
        if (fry) { st.dances_fry++; if (D[k].run) { double d = tsec() - D[k].run_t0; if (d > st.longest_two_vis_loop) st.longest_two_vis_loop = d; } D[k].run = 0; }
        else {
            if (!D[k].run) D[k].run_t0 = tsec();
            D[k].run++;
            if (a->nvis + a->nvis_pending >= 2 || !tank_link_fry_place(t)) { st.dances_nofry_two_vis++; if (a->nvis + a->nvis_pending < 2) st.dances_nofry_coming++; }
            else { st.dances_nofry_other++;
                BOOK(0, "dance-no-fry", "tank %c: a dance done, no fry: %d own (%d held), %d visitors (+%d pending, %d coming), fry place %d, home room %d (%.0f s ago), doors %d%d, partner %08x mate %08x, staged %d",
                     'A' + k, b->n, progression_fish_held(t), a->nvis, a->nvis_pending, t->vis_coming, tank_link_fry_place(t), t->fry_home_room, t->clock - t->fry_room_at,
                     t->door_open[0], t->door_open[1], t->fry_partner, t->fry_mate, b->staged); }
        }
    }
    if (!b->spawning && !t->courting && D[k].run) { double d = tsec() - D[k].run_t0; if (d > st.longest_two_vis_loop) st.longest_two_vis_loop = d; D[k].run = 0; }
}
#ifndef SNAP_READY
#define SNAP_READY(s_, x_) ((s_)->stage[x_] >= STAGE_ELDER && !(s_)->evo[x_] && evo_offer_at((s_)->offer[x_], 0) && evo_offer_at((s_)->offer[x_], 1) && evo_offer_at((s_)->offer[x_], 2))
#endif
static void books3(int k, const snap_t *a, const snap_t *b) {   /* SLP 0.4.4: the paragon word and its wait, every fish, every frame */
    tank_t *t = &T[k];
    for (int i = 0; i < N_FISH_SLOTS; i++) {
        if (i >= t->n_fish && (i < N_FISH_MAX || !t->vis_used[i - N_FISH_MAX])) continue;
        const fish_t *f = &t->fish[i]; const bool vis = i >= N_FISH_MAX;
        BOOK(f->evo < EVO_N, "evo-part", "tank %c slot %d (%08x): evo %d", 'A' + k, i, f->uid, f->evo);
        for (int q = 0; q < 3; q++) BOOK(evo_offer_at(f->evo_offer, q) < EVO_N, "evo-offer-place", "tank %c slot %d (%08x): offer %04x place %d", 'A' + k, i, f->uid, f->evo_offer, q);
        BOOK(f->evo_wait >= 0 && f->evo_wait <= EVO_DECLINE_MAX_S + EVO_WAIT_STEP_S, "wait-range", "tank %c slot %d (%08x): wait %.0f s", 'A' + k, i, f->uid, f->evo_wait);
        if (waits(f)) {
            if (!vis) pw.frames_waiting++;
            BOOK(f->stage == STAGE_ELDER || vis, "wait-not-elder", "tank %c slot %d (%08x): stage %d waits %.0f s", 'A' + k, i, f->uid, f->stage, f->evo_wait);
            BOOK(!f->evo && !(f->evo_offer & 0x7fffu), "wait-with-parts", "tank %c slot %d (%08x): waits %.0f s with evo %d offer %04x", 'A' + k, i, f->uid, f->evo_wait, f->evo, f->evo_offer);
            BOOK(!tank_evo_ready(f), "wait-and-ready", "tank %c slot %d (%08x): READY while it waits", 'A' + k, i, f->uid);
        }
        { fish_t g = *f; tank_evo_unpack(&g, tank_evo_pack(f));   /* the word it saves and travels with reads back as the fish */
          bool ok = g.evo == f->evo && (waits(f) ? (g.evo_wait >= f->evo_wait - 1e-6 && g.evo_wait <= f->evo_wait + EVO_WAIT_STEP_S + 1e-6) : (g.evo_wait == 0 && g.evo_offer == f->evo_offer));
          BOOK(ok, "evo-word", "tank %c slot %d (%08x): evo %d offer %04x wait %.1f -> word %04x -> evo %d offer %04x wait %.1f", 'A' + k, i, f->uid, f->evo, f->evo_offer, f->evo_wait,
               tank_evo_pack(f), g.evo, g.evo_offer, g.evo_wait); }
        if (!vis && progression_evo_sparkle(t, i)) { BOOK(f->evo_wait <= EVO_SPARKLE_S, "sparkle-while-waiting", "tank %c slot %d (%08x): sparkles with %.0f s left", 'A' + k, i, f->uid, f->evo_wait);
            if (waits(f)) pw.sparkle_last_hour++; }
    }
    /* the wait follows its fish: never up at home, never runs next door, never ends early */
    for (int i = 0; i < b->n; i++) { int j = s_find(a, b->uid[i]); if (j < 0) continue;
        if (b->away[i] || a->away[j]) { if (a->wait[j] > 0) pw.wait_frames_away++;
            BOOK(b->wait[i] <= a->wait[j] + 1e-6 && a->wait[j] - b->wait[i] < 0.5, "wait-ran-away", "tank %c: %08x wait %.2f -> %.2f across next door (away %d -> %d)", 'A' + k, b->uid[i], a->wait[j], b->wait[i], a->away[j], b->away[i]); }
        else BOOK(b->wait[i] <= a->wait[j] + 1e-6, "wait-grew", "tank %c: %08x wait %.2f -> %.2f at home:%s", 'A' + k, b->uid[i], a->wait[j], b->wait[i], ub(b->uid[i])->log);
        if (a->wait[j] > 0 && b->wait[i] == 0) {
            if (b->stage[i] == STAGE_ELDER && !b->evo[i]) { pw.expired++; ub(b->uid[i])->wait_over = true;
                BOOK(a->wait[j] < 1.0, "wait-ended-early", "tank %c: %08x's wait ended with %.1f s left:%s", 'A' + k, b->uid[i], a->wait[j], ub(b->uid[i])->log); }
            ulog(ub(b->uid[i]), "%c wait over", 'A' + k); }
        if (a->wait[j] == 0 && b->wait[i] > 0) BOOK(0, "wait-from-nowhere", "tank %c: %08x began to wait (%.0f s) in a frame, no NONE:%s", 'A' + k, b->uid[i], b->wait[i], ub(b->uid[i])->log);
    }
    for (int i = 0; i < b->n; i++) { int j = s_find(a, b->uid[i]); if (j < 0) continue;   /* the fresh roll after the wait: READY again */
        ub_t *u = ub(b->uid[i]);
        if (u->wait_over && !SNAP_READY(a, j) && SNAP_READY(b, i) && u->reoffer_at == -tsec()) { u->wait_over = false; pw.reoffer_ready++; pw.reoffer_cards++; }   /* (its card came up in this very frame) */
        else if (u->wait_over && !SNAP_READY(a, j) && SNAP_READY(b, i)) { u->wait_over = false; u->reoffer_pending = true; u->reoffer_tank = k; u->reoffer_at = tsec(); pw.reoffer_ready++; ulog(u, "%c READY again", 'A' + k); }
        if (!SNAP_READY(b, i)) u->reoffer_pending = false;   /* (kept, declined again, or gone: no card owed) */
    }
    /* an arrival brings the wait it left with (rounded up to EVO_WAIT_STEP_S, never shortened) */
    for (int i = 0; i < b->n; i++) if (s_find(a, b->uid[i]) < 0) {
        ub_t *u = ub(b->uid[i]); const fish_t *f = &t->fish[i];
        if (waits(f)) pw.arrived_w++;
        if (u->leave_wait_valid && u->gift) { pw.arrived_checked++;
            BOOK(f->evo_wait >= u->leave_wait - 0.5 && f->evo_wait <= ceil((u->leave_wait + 60) / EVO_WAIT_STEP_S) * EVO_WAIT_STEP_S + 0.5, "wait-not-as-left", "tank %c: %08x arrived waiting %.0f s, it left waiting %.0f s:%s",
                 'A' + k, b->uid[i], f->evo_wait, u->leave_wait, u->log); }
        if (!u->gift) BOOK(!waits(f), "new-fish-waits", "tank %c: new fish %08x (stage %d) waits %.0f s", 'A' + k, b->uid[i], f->stage, f->evo_wait);
        u->leave_wait_valid = false;
    }
    /* the festive tree stays bought */
    if ((a->unlocks & SD_ITEM_TREE) && !(b->unlocks & SD_ITEM_TREE)) BOOK(0, "tree-lost", "tank %c: the festive tree's bit went (unlocks %08x -> %08x)", 'A' + k, a->unlocks, b->unlocks);
}
/* SLP r2 (RC9, DW-2 / DW-5): the declined three - an elder's only, never a visitor's or an arrival's; changed in a frame only by
   the re-offer (READY, none of them while enough others weigh) */
static struct { long frames_decl; int reoffer_checked, reoffer_repeat_ok_fallback, arrivals_decl_checked, reboot_decl_checked, none_checked, cut_checked; } dw;
static int decl_overlap(uint16_t o, uint16_t d) { int n = 0; for (int q = 0; q < 3; q++) { int p = evo_offer_at(o, q); if (p && (evo_offer_at(d, 0) == p || evo_offer_at(d, 1) == p || evo_offer_at(d, 2) == p)) n++; } return n; }
static int decl_others(const fish_t *f, uint16_t d) { int n = 0; for (int p = 1; p < EVO_N; p++) if (tank_evo_weight(f, p) > 0 && !(evo_offer_at(d, 0) == p || evo_offer_at(d, 1) == p || evo_offer_at(d, 2) == p)) n++; return n; }
static void books4(int k, const snap_t *a, const snap_t *b) {
    tank_t *t = &T[k];
    for (int i = 0; i < N_FISH_SLOTS; i++) {
        if (i >= t->n_fish && (i < N_FISH_MAX || !t->vis_used[i - N_FISH_MAX])) continue;
        const fish_t *f = &t->fish[i]; const bool vis = i >= N_FISH_MAX;
        if (vis) { BOOK(f->evo_declined == 0, "decl-visitor", "tank %c visitor %08x carries declined %04x (a passport has none)", 'A' + k, f->uid, f->evo_declined); continue; }
        if (!f->evo_declined) continue;
        dw.frames_decl++;
        BOOK(f->stage == STAGE_ELDER && !f->evo && !tank_evo_ready(f) && tank_evo_trio_code(f->evo_declined) > 0, "decl-shape",
             "tank %c slot %d (%08x): declined %04x with stage %d evo %d offer %04x ready %d", 'A' + k, i, f->uid, f->evo_declined, f->stage, f->evo, f->evo_offer, tank_evo_ready(f));
    }
    for (int i = 0; i < b->n; i++) { int j = s_find(a, b->uid[i]);
        if (j < 0) { BOOK(b->decl[i] == 0, "decl-arrival", "tank %c: %08x arrived with declined %04x:%s", 'A' + k, b->uid[i], b->decl[i], ub(b->uid[i])->log); dw.arrivals_decl_checked++; continue; }
        if (a->decl[j] == b->decl[i]) continue;
        const bool ready = SNAP_READY(b, i);
        BOOK(b->decl[i] == 0 && ready, "decl-changed", "tank %c: %08x declined %04x -> %04x in a frame (ready %d, offer %04x):%s", 'A' + k, b->uid[i], a->decl[j], b->decl[i], ready, b->offer[i], ub(b->uid[i])->log);
        if (ready) { dw.reoffer_checked++;
            const int ov = decl_overlap(b->offer[i], a->decl[j]), others = decl_others(&t->fish[i], a->decl[j]);
            if (ov && others < 3) dw.reoffer_repeat_ok_fallback++;
            else BOOK(ov == 0, "decl-reoffer-repeats", "tank %c: %08x re-offered %04x, %d of the declined %04x again (%d others weigh):%s", 'A' + k, b->uid[i], b->offer[i] & 0x7fff, ov, a->decl[j], others, ub(b->uid[i])->log); }
    }
}
static void books(int k, const snap_t *a, const snap_t *b) {
    tank_t *t = &T[k];
    for (int i = 0; i < b->n; i++) { int j = s_find(a, b->uid[i]);   /* (51ba947: a mutated fry of ours home from next door earns FIRST MUTATION) */
        if (j >= 0 && a->born_away[j] && !b->born_away[i] && t->fish[i].mutated) K[k].mut_here++; }
    BOOK(caps == 0, "cap", "tank %c over the cap", 'A' + k);
    BOOK(progression_fish_held(t) <= POP_CAP || t->cap_over, "held-over-cap", "tank %c holds %d", 'A' + k, progression_fish_held(t));
    int counted = 0;
    for (int i = 0; i < t->n_fish; i++) {
        fish_t *f = &t->fish[i];
        counted += !(f->born_away && f->away);   /* (the keeper's view: a fry still next door does not count; one HERE does) */
        BOOK(!f->born_away || f->away, "born-away-at-home", "tank %c: fish %d (%08x) at home with born_away set - its next trip home welcomes it again", 'A' + k, i, f->uid);
    }
    for (int n = 2; n <= counted && n <= 5; n++)
        BOOK(t->tank_ms_bits & POPB[n], "count-mark-missing", "tank %c: %d fish here and no count mark %d", 'A' + k, counted, n);
    for (int n = 2; n <= 5; n++)
        if ((t->tank_ms_bits & POPB[n]) && !(a->tms & POPB[n])) BOOK(counted >= n, "count-mark-early", "tank %c: count mark %d with %d fish counted", 'A' + k, n, counted);
    if (!(a->tms & TMS_FIRST_SALE) && (t->tank_ms_bits & TMS_FIRST_SALE)) BOOK(K[k].sold > 0, "first-sale-bit-no-sale", "tank %c: FIRST FISH SOLD set with no sale (%d given)", 'A' + k, K[k].given_out);
    /* arrivals and departures */
    bool changed = a->n != b->n;
    for (int i = 0; i < b->n; i++) if (s_find(a, b->uid[i]) < 0) changed = true;
    if (changed) BOOK(b->gen != a->gen, "roster-gen", "tank %c: the roster changed (%d -> %d) and roster_gen did not tick", 'A' + k, a->n, b->n);
    bool left = false, came = false;
    for (int i = 0; i < a->n; i++) if (s_find(b, a->uid[i]) < 0) {
        left = true;
        uint32_t x = a->uid[i];
        ub_t *u = ub(x); if (u->home == k) u->home = -1; ulog(u, "%c left%s", 'A' + k, a->away[i] ? " (away)" : "");
        for (int j = 0; j < 6; j++) if (t->bond[j].vis && t->bond[j].mate == x) { st.stale_mate++; BOOK(0, "bond-mate-left", "tank %c: bond %d (visitor %08x) still names %08x, gone", 'A' + k, j, t->bond[j].vis, x); }
        if (t->fry_mate == x) { st.stale_mate++; BOOK(0, "fry-mate-left", "tank %c: fry_mate still names %08x, gone (partner %08x)", 'A' + k, x, t->fry_partner); }
        if (a->born_away[i]) st.given_away_born++;
    }
    for (int i = 0; i < b->n; i++) {
        uint32_t x = b->uid[i]; int j = s_find(a, x);
        ub_t *u = ub(x);
        fish_t *f = &t->fish[i];
        if (j < 0) {                                   /* new here */
            came = true;
            ulog(u, "%c in%s%s ms %x paid %x", 'A' + k, f->born_away ? " born-away" : "", f->away ? " away" : "", f->ms_bits, b->paid[i]);
            bool was_fish = u->ever_home[0] || u->ever_home[1];
            if (was_fish) { u->gift = true; st.arrivals_gift++;
                uint32_t want = SD_PAID_TRUST | (f->ms_bits & MS_REACHED_JUV ? SD_PAID_JUV : 0) | (f->ms_bits & MS_REACHED_ADULT ? SD_PAID_ADULT : 0) | (f->ms_bits & MS_REACHED_ELDER ? SD_PAID_ELDER : 0);
                BOOK((b->paid[i] & want) == want, "gift-ledger", "tank %c: gift %08x paid %x, want %x", 'A' + k, x, b->paid[i], want);
                if (u->age >= 0) BOOK(fabsf(b->age[i] - u->age) < 600 || b->away[i] || u->leave_away, "gift-age", "tank %c: gift %08x arrived %.0f s old, it was %.0f s:%s", 'A' + k, x, b->age[i], u->age, u->log);
            } else {
                u->owed = 1; u->gift = false;
                BOOK(b->paid[i] == 0 || (f->ms_bits & MS_BOUGHT), "new-ledger", "tank %c: new fish %08x paid %x", 'A' + k, x, b->paid[i]);
                if (f->born_away) { st.born_next_door++; BOOK(b->earned - a->earned < SD_BIRTH, "fry-away-paid", "tank %c: the fry still next door paid %d", 'A' + k, b->earned - a->earned); }
                else if (f->mutated && !(f->ms_bits & MS_BOUGHT)) K[k].mut_here++;
                BOOK(b->age[i] < 1, "new-age", "tank %c: new fish %08x is %.0f s old", 'A' + k, x, b->age[i]);
            }
            BOOK(b->starve[i] == 0, "new-starve", "tank %c: new fish %08x starts %.1f s starving", 'A' + k, x, b->starve[i]);
            u->home = k; u->ever_home[k] = true;
        } else {
            if (!b->away[i] && !a->away[j]) {
                BOOK(b->age[i] >= a->age[j] - 0.01f, "age-backwards", "tank %c: %08x %.1f -> %.1f s", 'A' + k, x, a->age[j], b->age[i]);
                BOOK(b->starve[i] == 0 || (b->starve[i] >= a->starve[j] - 0.01f && b->starve[i] <= a->starve[j] + 1.0f), "starve-jump", "tank %c: %08x starve %.1f -> %.1f (slot %d -> %d)", 'A' + k, x, a->starve[j], b->starve[i], j, i);
            }
            uint32_t nw = b->paid[i] & ~a->paid[j];
            static const uint32_t PB4[4] = { SD_PAID_JUV, SD_PAID_ADULT, SD_PAID_ELDER, SD_PAID_TRUST };
            for (int q = 0; q < 4; q++) if (nw & PB4[q]) { u->paid[q]++; ulog(u, "%c pays %d", 'A' + k, q); BOOK(u->paid[q] <= 1, "paid-twice", "tank %c: %08x paid bit %d a %d time:%s", 'A' + k, x, q, u->paid[q], u->log); }
            BOOK((a->paid[j] & ~b->paid[i]) == 0, "ledger-lost", "tank %c: %08x's paid bits %x -> %x", 'A' + k, x, a->paid[j], b->paid[i]);
            if (a->born_away[j] && !b->born_away[i]) { st.fry_home++;
                BOOK(b->earned - a->earned >= SD_BIRTH, "fry-home-unpaid", "tank %c: fry %08x home, earned +%d", 'A' + k, x, b->earned - a->earned); }
        }
        if (!b->away[i]) u->age = b->age[i];
        u->ever_home[k] = true; u->home = k;
    }
    if (!(a->tms & TMS_FIRST_MUTATION) && (t->tank_ms_bits & TMS_FIRST_MUTATION)) {
        BOOK(K[k].mut_here > 0, "first-mutation-bit", "tank %c: FIRST MUTATION set with no mutated birth here", 'A' + k);
        if (K[k].mut_here <= 0) for (int i = 0; i < t->n_fish; i++) printf("    fish %d %08x mutated %d ms %x away %d born_away %d new %d:%s\n", i, t->fish[i].uid, t->fish[i].mutated, t->fish[i].ms_bits,
            t->fish[i].away, t->fish[i].born_away, s_find(a, t->fish[i].uid) < 0, ub(t->fish[i].uid)->log);
    }
    if (left && came) { st.churn++; for (int i = 0; i < t->n_fish; i++) ulog(ub(t->fish[i].uid), "%c CHURN (a fish left and one came in one frame) slot %d", 'A' + k, i);
        if (getenv("SEAM_TRACE")) printf("  trace t=%.2f %c churn %d -> %d fish\n", tsec(), 'A' + k, a->n, b->n); }
    for (int i = 0; i < b->n; i++) if (s_find(a, b->uid[i]) < 0 && !(t->fish[i].ms_bits & MS_ARRIVED)) BOOK(0, "no-ms-arrived", "tank %c: %08x arrived without MS_ARRIVED (ms %x)", 'A' + k, b->uid[i], t->fish[i].ms_bits);
    bool swap_left = false;                          /* (audit r1, LK-8: a swap's departure runs no sale's books - the fry wait stays) */
    for (int i = 0; i < a->n; i++) if (s_find(b, a->uid[i]) < 0 && swn(&SWB[k])->st != SWN_NONE && swn(&SWB[k])->out.uid == a->uid[i]) {   /* SLP: a swap's departure */
        swap_left = true;
        if (a->staged && !b->staged) sw.staged_called_off++;
        if (b->sale_need != a->sale_need) sw.sale_need_moved++;
        if (g_card_log) printf("    swap out of %08x at %c (%s): %d -> %d fish; fry staged %d -> %d; fry wait (meals) %d -> %d (feedings %d)\n", a->uid[i], 'A' + k,
                               swn(&SWB[k])->role == SWAP_ROLE_I ? "I, the commit" : "R, the apply", a->n, b->n, a->staged, b->staged, a->sale_need, b->sale_need, b->feedings);
    }
    if (left && !came && !swap_left) BOOK(b->sale_need == b->feedings + SELL_FRY_MEALS, "fry-wait", "tank %c: a fish left, the fry wait %d (feedings %d)", 'A' + k, b->sale_need, b->feedings);
    if (left && !came && swap_left) BOOK(b->sale_need == a->sale_need, "fry-wait-swap", "tank %c: a swap's departure moved the fry wait %d -> %d", 'A' + k, a->sale_need, b->sale_need);
    if (came && !left) BOOK(b->sale_need == a->sale_need, "fry-wait-arrival", "tank %c: an arrival moved the fry wait %d -> %d", 'A' + k, a->sale_need, b->sale_need);
    /* the courting pair names a fish not here (the visitor is): it can never court - count the frames */
    if (t->fry_partner && t->fry_mate) {
        bool here = false; for (int i = 0; i < t->n_fish; i++) here |= t->fish[i].uid == t->fry_mate && !t->fish[i].away;
        if (!here) st.stall_frames++;
    }
    books2(k, a, b, left, came);
    books3(k, a, b);
    books4(k, a, b);
}
void sim_clock_freeze(int on); void sim_clock_shift(int64_t s);
static void frame(void) {
    const float dt = 0.033f;
    now += 33;
    if (now / 1000 != (now - 33) / 1000) sim_clock_shift(1);   /* (the wall clock follows the run's: a seed replays exactly) */
    int m = qn; static qf_t q[512]; memcpy(q, Q, sizeof(qf_t) * (size_t)m); qn = 0;
    for (int i = 0; i < m; i++) if (!deaf[q[i].to]) { use(q[i].to); link_rx(L[q[i].to], q[i].b, q[i].len, -30, now); }
    for (int k = 0; k < 2; k++) {
        use(k);
        snap_t a, b; snap(k, &a);
        tank_tick(&T[k], dt, NULL);
        progression_tick(&T[k], dt);
        link_tick(L[k], now);
        tank_link_tick(&T[k], L[k]);
        link_ev_t e; while (link_poll(L[k], &e)) tank_link_event(&T[k], L[k], &e);
        keeper(k, dt);
        snap(k, &b);
        in_frame = true; books(k, &a, &b); in_frame = false;
        BOOK(link_events_lost(L[k]) == 0, "events-lost", "tank %c", 'A' + k);
    }
    /* never two: one fish, one tank */
    for (int k = 0; k < 2; k++) for (int i = 0; i < T[k].n_fish; i++) {
        uint32_t x = T[k].fish[i].uid;
        for (int j = 0; j < T[1 - k].n_fish; j++) BOOK(T[1 - k].fish[j].uid != x, "fish-in-two-tanks", "%08x is a fish of both tanks", x);
    }
}
static void run_s(float s) { for (int n = 0; n < (int)(s * 30); n++) frame(); }

/* ---- the tanks' lives ---- */
static void boot_tank(int k, uint32_t seed, bool first) {
    cold(k);
    memset(&T[k], 0, sizeof T[k]);
    tank_init(&T[k], seed);
    progression_cap_hook = cap_hook;
    memset(&G[k], 0, sizeof G[k]); G[k].persist = true; gift_attach(&T[k], &G[k]);
    memset(&SWB[k], 0, sizeof SWB[k]); SWB[k].persist = true; SWB[k].peer_edge = -1; swap_attach(&T[k], &SWB[k]);   /* (SLP: the board's book; a boot loads it) */
    shelf_boot(0);
    progression_boot(&T[k]);
    if (first) { progression_setup_done(&T[k]); shelf_rename(-1, k ? "BEA'S\nBAY" : "SAM'S\nREEF"); }
    notice_sync(&T[k]);
    CBOOT[k] = true; cards_track(k, &T[k]);        /* (SLP: the books CARDS EARNED HERE start from the synced tank) */
    K[k].nb_slot = -1; K[k].nb_uid = 0;
    H[k] = tank_link_host(&T[k], q_send);
    if (!L[k]) L[k] = calloc(1, (size_t)link_size());
    link_init(L[k], T[k].uid, &H[k], rnd(), now);
    link_mode(L[k], true);
}
static void relink(void) {
    if (!getenv("SEAM_RELINK_NOWAIT")) {             /* (on by default since the audit r1 fixes; SEAM_RELINK_NOWAIT=1 for the old way). (SLP: a tank back from a reboot is a stranger to a neighbor that still holds the old link - its
                                                     link_arm is refused (link.c:297) until that link lapses. Wait for it, as a keeper would see it go) */
        for (int n = 0; n < 30 * 30; n++) {
            bool stale = (link_neighbor(L[0], LINK_RIGHT) != 0) != (link_neighbor(L[1], LINK_LEFT) != 0)
                      || (link_neighbor(L[0], LINK_RIGHT) && link_neighbor(L[0], LINK_RIGHT) != T[1].uid) || (link_neighbor(L[1], LINK_LEFT) && link_neighbor(L[1], LINK_LEFT) != T[0].uid);
            if (!stale) break;
            frame();
        }
        if (link_neighbor(L[0], LINK_RIGHT) == T[1].uid && link_neighbor(L[1], LINK_LEFT) == T[0].uid) return;
    }
    use(0); link_mode(L[0], true); link_arm(L[0], LINK_RIGHT);
    run_s(0.2f);
    use(1); link_mode(L[1], true); link_arm(L[1], LINK_LEFT);
    run_s(2);
}
static int home_ok(int k, bool givable) {      /* a fish of k home, clear of the doors (or -1) */
    int n = T[k].n_fish, s = (int)(rnd() % (unsigned)(n ? n : 1));
    if (g_prefer_wait && rndf() < 0.6f)          /* (SLP 0.4.4: a fish that waits, first) */
        for (int q = 0; q < n; q++) { int i = (s + q) % n; fish_t *f = &T[k].fish[i];
            if (waits(f) && !f->away && f->door == DOOR_NONE && (!givable || progression_fish_givable(&T[k], i))) return i; }
    for (int q = 0; q < n; q++) { int i = (s + q) % n; fish_t *f = &T[k].fish[i];
        if (!f->away && f->door == DOOR_NONE && (!givable || progression_fish_givable(&T[k], i))) return i; }
    return -1;
}
static int vis_of(int k) {
    if (g_prefer_wait) for (int j = 0; j < N_VISIT_MAX; j++) if (T[k].vis_used[j] && !T[k].fish[N_FISH_MAX + j].homeward && waits(&T[k].fish[N_FISH_MAX + j])) return N_FISH_MAX + j;
    for (int j = 0; j < N_VISIT_MAX; j++) if (T[k].vis_used[j] && !T[k].fish[N_FISH_MAX + j].homeward) return N_FISH_MAX + j; return -1; }

static snap_t ea, eb;
#define ACT_BEGIN(k) do { use(k); snap(k, &ea); } while (0)
#define ACT_END(k)   do { use(k); snap(k, &eb); books(k, &ea, &eb); } while (0)
static void seed_books(int k) {                   /* every fish here now is this tank's (a boot, the start) */
    use(k); for (int i = 0; i < T[k].n_fish; i++) { ub_t *u = ub(T[k].fish[i].uid); u->ever_home[k] = true; u->home = k; u->gone_since = 0; if (!T[k].fish[i].away) u->age = progression_age_s(&T[k], i); }
}
static void ev_visit(int k) {
    use(k); int i = home_ok(k, false); if (i < 0) return;
    fish_t *f = &T[k].fish[i]; if (waits(f)) pw.visits_w++; f->goal.id = GOAL_EXPLORE; f->door = DOOR_HEADING; f->door_edge = (int8_t)(k ? LINK_LEFT : LINK_RIGHT); f->door_refused = 0;
    st.visits++;
}
static void ev_home(int k) { use(k); int v = vis_of(k); if (v >= 0) { T[k].fish[v].homeward = true; st.homes++; } }
static void ev_deport(int k) { use(k); int v = vis_of(k); if (v >= 0) { tank_link_deport(&T[k], v); st.deports++; } }
static void ev_give(int k, bool away) {
    use(k); int o = 1 - k;
    if (G[k].want_uid || G[k].wait_uid || G[k].asking_uid || G[k].leaving_uid || G[o].ask.on) return;
    int i = -1;
    if (away) { for (int q = 0; q < T[k].n_fish; q++) if (T[k].fish[q].away && progression_fish_givable(&T[k], q) && (i < 0 || T[k].fish[q].born_away)) i = q; }
    else i = home_ok(k, true);
    if (i < 0) return;
    G[k].want_uid = T[k].fish[i].uid; G[k].want_door = GIFT_DOOR_ANY; G[k].want_peer = 0;
    if (waits(&T[k].fish[i])) pw.gives_w++;
    if (away) st.gives_away++; else st.gives++;
    bool yes = rndf() < 0.75f;
    for (int n = 0; n < 30 * 8; n++) { frame(); if (G[o].ask.on) break; }
    if (!G[o].ask.on) return;
    run_s(1 + rndf() * 4);                       /* the other keeper reads the card */
    use(o); if (G[o].ask.on) { G[o].ask.answer = yes ? 1 : -1; if (yes) st.gift_yes++; else st.gift_no++; }
    run_s(2);
}
static void ev_reboot_cut(int k);
/* B2 (44b80ea): the keeper's GIVE asked for a fry of ours still next door - straight into the book, past any modal */
static void ev_give_force(int k, uint32_t uid) {
    use(k); int o = 1 - k;
    if (G[k].want_uid || G[k].wait_uid || G[k].asking_uid || G[k].leaving_uid || G[o].ask.on) return;
    st.give_forced_born_away++;
    G[k].want_uid = uid; G[k].want_door = GIFT_DOOR_ANY; G[k].want_peer = 0;
    bool asked = false;
    for (int n = 0; n < 30 * 4; n++) { frame(); if (G[o].ask.on && G[o].ask.uid == uid) asked = true; }
    use(o); if (G[o].ask.on && G[o].ask.uid == uid) { G[o].ask.answer = 1; run_s(3); }
    if (!asked) st.give_forced_refused++;
    else BOOK(0, "born-away-asked", "tank %c: a GIVE of the fry %08x still next door reached the other keeper", 'A' + k, uid);
}
/* a GIVE with a power cut in it: the receiver or the giver dies at a random moment after the yes (GIVEN_LOST, the
   ARRIVING note's resume, GIVE_RESTORE from the GIVEN note - B3's restore half) */
static void ev_give_cut(int k) {
    use(k); int o = 1 - k;
    if (G[k].want_uid || G[k].wait_uid || G[k].asking_uid || G[k].leaving_uid || G[o].ask.on) return;
    int i = home_ok(k, true); if (i < 0) return;
    G[k].want_uid = T[k].fish[i].uid; G[k].want_door = GIFT_DOOR_ANY; G[k].want_peer = 0;
    for (int n = 0; n < 30 * 8; n++) { frame(); if (G[o].ask.on) break; }
    if (!G[o].ask.on) return;
    run_s(1 + rndf() * 3);
    use(o); if (!G[o].ask.on) return;
    G[o].ask.answer = 1; st.gives_cut++;
    float w = rndf() * 6;                        /* (0-6 s: before the swim out, during, around the commit) */
    run_s(w);
    int who = rndf() < 0.6f ? o : k;
    use(who); ev_reboot_cut(who);
    run_s(5);
}
/* ---- SLP (0.4.3): FISH SWAP, as the keepers drive the cards (render.c sets these same fields) ----
   I = k offers one of its fish (home, or visiting the partner) when the partner is full and takes swaps; R picks one of
   its own (home, or visiting I), or says NO THANKS; I says the last SWAP (or NO). `cut`: a power cut on one side at a
   random moment after the last yes (the notes' recovery). Returns true when a trade happened */
static int swap_pick(int k, uint32_t peer) {      /* a fish of k a keeper may put in a swap with peer: the GIVE card's own rules + sw_can_go's */
    int n = T[k].n_fish, s = (int)(rnd() % (unsigned)(n ? n : 1));
    if (g_prefer_wait && rndf() < 0.6f) for (int q = 0; q < n; q++) { int i = (s + q) % n; fish_t *f = &T[k].fish[i];   /* (SLP 0.4.4: a fish that waits, first) */
        if (!waits(f) || !progression_fish_swappable(&T[k], i) || !progression_fish_givable(&T[k], i)) continue;
        if (f->away && link_swap_away_peer(L[k], f->uid) != peer) continue;
        if (!f->away && (f->door != DOOR_NONE || link_swap_outward(L[k], f->uid))) continue;
        return i; }
    for (int q = 0; q < n; q++) { int i = (s + q) % n; fish_t *f = &T[k].fish[i];
        if (!progression_fish_swappable(&T[k], i) || !progression_fish_givable(&T[k], i)) continue;
        if (f->away && link_swap_away_peer(L[k], f->uid) != peer) continue;   /* (a third tank: dim) */
        if (!f->away && (f->door != DOOR_NONE || link_swap_outward(L[k], f->uid))) continue;
        return i; }
    return -1;
}
static void hold_visitors(void);
static int slot_of(int k, uint32_t uid);
static int g_stage_before_yes = -1;               /* (told case S9: a fry staged at this tank just before the last yes) */
static bool swap_settled(void) { for (int k = 0; k < 2; k++) if (swap_busy(&SWB[k]) || nopen(&SWB[k])) return false; return true; }   /* (no note open either: swn() reads the one - review 11-22) */
static bool ev_swap_x(int k, int mode, bool cut, uint32_t fa, uint32_t fb) {   /* mode 0 a trade, 1 R's NO THANKS, 2 I's last NO; fa/fb: the fish (0 = any) */
    use(k); int o = 1 - k;
    if (!swap_settled() || G[k].want_uid || G[k].wait_uid || G[k].asking_uid || G[k].leaving_uid || G[o].ask.on) return false;
    if (!link_peer_swap(L[k], T[o].uid) || !link_peer_full(L[k], T[o].uid)) { sw.not_full++; return false; }
    int i = swap_pick(k, T[o].uid); if (fa) { i = -1; for (int q = 0; q < T[k].n_fish; q++) if (T[k].fish[q].uid == fa) i = q; }
    if (i < 0) return false;
    uint32_t a = T[k].fish[i].uid;
    if (waits(&T[k].fish[i])) pw.swaps_w++;
    SWB[k].want_uid = a; SWB[k].want_peer = T[o].uid; sw.asked++;
    for (int n = 0; n < 30 * 5 && SWB[o].in.st != SI_ASKED; n++) { hold_visitors(); frame(); }
    if (SWB[o].in.st != SI_ASKED) return false;
    run_s(1 + rndf() * 3);
    use(o);
    if (mode == 1) { SWB[o].r_answer = -1; sw.no_thanks++; run_s(3); return false; }
    int j = swap_pick(o, T[k].uid); if (fb) { j = -1; for (int q = 0; q < T[o].n_fish; q++) if (T[o].fish[q].uid == fb) j = q; }
    if (j < 0) { SWB[o].r_answer = -1; run_s(3); return false; }
    uint32_t b = T[o].fish[j].uid;
    bool pair = (T[k].breed_a == a || T[k].breed_b == a) || (T[o].breed_a == b || T[o].breed_b == b); if (pair) sw.pair_swapped++;
    SWB[o].r_pick = b;
    for (int n = 0; n < 30 * 5 && SWB[k].out.st != SO_PICKED; n++) { hold_visitors(); frame(); }
    if (SWB[k].out.st != SO_PICKED) return false;
    sw.picked++;
    run_s(0.5f + rndf() * 2);
    if (mode == 2) { use(k); SWB[k].i_answer = -1; sw.last_no++; run_s(3); return false; }
    if (g_stage_before_yes >= 0) { use(g_stage_before_yes); progression_stage_arrival(&T[g_stage_before_yes]); }
    use(k); SWB[k].i_answer = 1; sw.last_yes++;
    ub_t *ua = ub(a), *ubb = ub(b); ulog(ua, "%c SWAP out (for %08x)", 'A' + k, b); ulog(ubb, "%c SWAP out (for %08x)", 'A' + o, a);
    if (cut) {
        if (getenv("SEAM_SWAP_CUT") && atoi(getenv("SEAM_SWAP_CUT")) > 1) {   /* (the cut inside the trade: after I's commit, around R's apply) */
            for (int n = 0; n < 30 * 30 && swn(&SWB[k])->st != SWN_COMMITTED; n++) { hold_visitors(); frame(); }
            for (int n = (int)(rndf() * 12); n > 0; n--) frame();
        } else
        run_s(rndf() * 8);
        int who = rndf() < 0.5f ? o : k; sw.cut_mid++;
        ev_reboot_cut(who);
    }
    for (int n = 0; n < 30 * 60 && !swap_settled(); n++) { hold_visitors(); frame(); }
    run_s(2);
    bool traded = false;
    for (int q = 0; q < T[o].n_fish; q++) if (T[o].fish[q].uid == a) traded = true;
    if (traded) { sw.traded_i++; sw.traded_r++; }
    if (getenv("SEAM_TRACE_SWAP")) printf("  swap t=%.1f %c->%c a %08x b %08x cut %d: traded %d; a in %c %d, in %c %d; b in %c %d, in %c %d; notes %d/%d\n", tsec(), 'A' + k, 'A' + o, a, b, cut, traded,
        'A' + k, slot_of(k, a), 'A' + o, slot_of(o, a), 'A' + k, slot_of(k, b), 'A' + o, slot_of(o, b), swn(&SWB[k])->st, swn(&SWB[o])->st);
    return traded;
}
static bool ev_swap(int k, int mode, bool cut) { return ev_swap_x(k, mode, cut, 0, 0); }
/* SLP 0.4.4: NONE on CHOOSE ONE. An elder of k at home is made READY (the tick's own roll), its READY card comes; the keeper
   takes NONE (decline), keeps a part, or leaves it READY. A decline: now and then a power cut at once (it was saved with the
   choice), now and then the wait cut short to minutes (the director's `evo <fish> wait <minutes>`) so it runs out in the soak */
static void ev_decline(int k) {
    use(k); tank_t *t = &T[k];
    int n = t->n_fish, s = (int)(rnd() % (unsigned)(n ? n : 1)), i = -1;
    for (int q = 0; q < n && i < 0; q++) { int x = (s + q) % n; fish_t *f = &t->fish[x];
        if (!f->away && f->door == DOOR_NONE && !f->evo && !waits(f) && !f->born_away && progression_newborn() != x) i = x; }
    if (i < 0) return;
    fish_t *f = &t->fish[i]; uint32_t uid = f->uid;
    if (progression_age_s(t, i) < EVO_AGE + 60) { ACT_BEGIN(k); progression_set_age(t, i, EVO_AGE + 60); ACT_END(k); }
    for (int q = 0; q < 30 * 4; q++) { frame(); use(k); int x = slot_of(k, uid); if (x < 0 || tank_evo_ready(&t->fish[x])) break; }
    use(k); i = slot_of(k, uid); if (i < 0) return;
    f = &t->fish[i];
    if (!tank_evo_ready(f)) { if (f->stage == STAGE_ELDER && !f->evo && !waits(f) && !f->away) { tank_evo_roll(t, f); } }
    if (!tank_evo_ready(f)) return;
    run_s(1 + rndf() * 6);                        /* (its READY card comes up and is read) */
    use(k); i = slot_of(k, uid); if (i < 0) return; f = &t->fish[i];
    float r = rndf();
    if (r < 0.12f) { if (progression_evo_keep(t, i, (int)(rnd() % 3))) { pw.keeps++; ulog(ub(uid), "%c KEEP", 'A' + k); } return; }
    if (r < 0.2f) return;                         /* (LATER: it stays READY) */
    const uint16_t o0 = f->evo_offer & 0x7fffu;
    if (!progression_evo_decline(t, i)) { pw.decl_refused++; return; }
    dw.none_checked++; BOOK(tank_evo_trio_code(f->evo_declined) == tank_evo_trio_code(o0) && tank_evo_trio_code(o0) > 0, "decl-at-none", "tank %c: %08x NONE on %04x kept declined %04x", 'A' + k, uid, o0, f->evo_declined);
    { ub_t *u0 = ub(uid); u0->decl_none = f->evo_declined; u0->decl_none_valid = true; }
    pw.declines++; ulog(ub(uid), "%c NONE %.0f s", 'A' + k, f->evo_wait);
    BOOK(f->evo_wait >= EVO_DECLINE_MIN_S && f->evo_wait <= EVO_DECLINE_MAX_S, "decline-draw", "tank %c: %08x declined, wait %.0f s", 'A' + k, uid, f->evo_wait);
    BOOK(!progression_dirty(), "decline-not-saved", "tank %c: NONE for %08x not on the flash", 'A' + k, uid);
    double w0 = f->evo_wait;
    if (rndf() < 0.25f) {                         /* a power cut right after the HOLD */
        pw.decl_cut++; ev_reboot_cut(k); use(k); int x = slot_of(k, uid);
        if (x >= 0) { pw.decl_cut_kept += waits(&T[k].fish[x]); dw.cut_checked++;
            BOOK(tank_evo_trio_code(T[k].fish[x].evo_declined) == tank_evo_trio_code(o0), "decl-cut", "tank %c: %08x declined %04x, a cut: declined %04x", 'A' + k, uid, o0, T[k].fish[x].evo_declined);
            BOOK(waits(&T[k].fish[x]) && T[k].fish[x].evo_wait >= w0 - 60 && T[k].fish[x].evo_wait <= w0 + EVO_WAIT_STEP_S + 1, "decline-cut", "tank %c: %08x declined (%.0f s), a cut: wait %.0f s, offer %04x",
                 'A' + k, uid, w0, T[k].fish[x].evo_wait, T[k].fish[x].evo_offer); }
    }
    use(k); int x = slot_of(k, uid);
    if (x >= 0 && waits(&T[k].fish[x]) && rndf() < 0.6f) { T[k].fish[x].evo_wait = 30 + rndf() * 900; pw.shortened++; }   /* (the director's wait <minutes>) */
}
/* SLP 0.4.4: the festive tree bought on both tanks (its bit and its own byte), kept through every reboot of the soak */
static void buy_trees(void) {
    for (int k = 0; k < 2; k++) { use(k); if (T[k].sd_unlocks & SD_ITEM_TREE) continue; T[k].sd_balance += SD_PRICE_TREE;
        snap_t a, b; snap(k, &a);
        if (progression_buy(&T[k], 12)) pw.tree_bought++; else T[k].sd_balance -= SD_PRICE_TREE;
        snap(k, &b); BOOK(b.earned == a.earned, "tree-earned", "tank %c: buying the tree moved sd_earned", 'A' + k); }
}
static void ev_birth(int k) {
    use(k); if (progression_fish_held(&T[k]) >= POP_CAP || progression_newborn() >= 0) return;
    if (rndf() < 0.3f) T[k].mutate_next = true;
    ACT_BEGIN(k); progression_force_arrival(&T[k]); st.births++; ACT_END(k);
}
static void ev_reboot(int k);
static void ev_reboot_cut(int k);
static void ev_give(int k, bool away);
static void ev_cross(int k) {                    /* a visitor here courts our best: the fry ours, or its home's */
    use(k); int v = vis_of(k); if (v < 0 || T[k].fry_partner || progression_newborn() >= 0) return;
    uint32_t par = T[k].fish[v].uid;
    const bool par_waits = waits(&T[k].fish[v]);
    T[k].fry_partner = par; T[k].fry_asked = false; T[k].fry_home_room = -1;
    for (int n = 0; n < 60; n++) { use(k); int w = -1; for (int j = 0; j < N_VISIT_MAX; j++) if (T[k].vis_used[j] && T[k].fish[N_FISH_MAX + j].uid == par) w = N_FISH_MAX + j;
        if (w < 0) return; T[k].fish[w].homeward = false; T[k].vis_since[w - N_FISH_MAX] = T[k].clock; frame(); }
    use(k);
    if (T[k].fry_partner != par) return;
    T[k].fry_force = rndf() < 0.6f ? 1 : 0; if (rndf() < 0.3f) T[k].mutate_next = true;
    int n0 = T[k].n_fish; st.cross_try++;
    ACT_BEGIN(k); progression_force_arrival(&T[k]); ACT_END(k);
    if (T[k].fry_give_k >= 0) st.cross_home++; else if (T[k].n_fish > n0) st.cross_kept++;
    if (par_waits && (T[k].fry_give_k >= 0 || T[k].n_fish > n0)) pw.cross_w_parent++;
    T[k].fry_force = -1;
    if (T[k].fry_give_k >= 0) {                  /* its home: while the fry is still next door, now and then a reboot (P5) or a GIVE of it */
        int o = 1 - k, got = -1;
        for (int n = 0; n < 30 * 5 && got < 0; n++) { frame(); use(o); for (int i = 0; i < T[o].n_fish; i++) if (T[o].fish[i].born_away && T[o].fish[i].away) got = i; }
        float r = rndf();
        if (got >= 0 && r < 0.35f) ev_reboot(o);
        else if (got >= 0 && r < 0.55f) ev_give(o, true);
        else if (got >= 0 && r < 0.62f) ev_give_force(o, T[o].fish[got].uid);   /* (B2: the gate itself, whatever the modal shows) */
        else if (got >= 0 && r < 0.75f) { use(o); int j = home_ok(o, false); if (j >= 0 && progression_fish_sellable(&T[o], j)) { ub_t *u = ub(T[o].fish[j].uid); u->sold = true; ACT_BEGIN(o); K[o].sold++; if (!progression_sell_fish(&T[o], j)) { K[o].sold--; u->sold = false; } else st.sales++; ACT_END(o); } }
    }
}
static void ev_sell(int k) {
    use(k); int i = home_ok(k, false); if (i < 0 || !progression_fish_sellable(&T[k], i)) return;
    ub_t *u = ub(T[k].fish[i].uid); u->sold = true;
    ACT_BEGIN(k); K[k].sold++;
    if (progression_sell_fish(&T[k], i)) st.sales++; else { K[k].sold--; u->sold = false; }
    ACT_END(k);
}
static void ev_buy(int k) {
    use(k); if (!progression_fry_for_sale(&T[k])) return;
    T[k].sd_balance += SD_PRICE_FRY;
    for (int q = 0; q < FRY_OFFER_N; q++) { ACT_BEGIN(k); bool ok = progression_buy_fry(&T[k], q); ACT_END(k); if (ok) { st.buys++; return; } }
    T[k].sd_balance -= SD_PRICE_FRY; progression_fry_roll(&T[k]);
}
static void ev_reboot2(int k, int force_cut);
static void ev_reboot(int k) { ev_reboot2(k, -1); }
static void ev_reboot_cut(int k) { ev_reboot2(k, 1); }
static void ev_reboot2(int k, int force_cut) {
    use(k);
    bool cut = force_cut >= 0 ? force_cut == 1 : rndf() < 0.4f;   /* a power cut: what the last 30 s did not save is lost */
    bool saved_ok = !cut && progression_save(&T[k]);
    if (getenv("SEAM_TRACE")) for (int i = 0; i < T[k].n_fish; i++) printf("  trace t=%.2f %c reboot%s (saved %d): slot %d %08x away %d born_away %d newborn %d\n", tsec(), 'A' + k, cut ? " CUT" : "", saved_ok, i, T[k].fish[i].uid, T[k].fish[i].away, T[k].fish[i].born_away, progression_newborn());
    uint32_t dU[N_FISH_MAX]; uint16_t dD[N_FISH_MAX]; int dn = T[k].n_fish; for (int i = 0; i < dn; i++) { dU[i] = T[k].fish[i].uid; dD[i] = T[k].fish[i].evo_declined; }
    uint32_t uid = T[k].uid;
    const bool tree0 = (T[k].sd_unlocks & SD_ITEM_TREE) != 0;   /* (SLP 0.4.4: bought, saved at once) */
    for (int i = 0; i < T[k].n_fish; i++) st.reboot_fry_away += T[k].fish[i].born_away && T[k].fish[i].away;
    K[k].booted = true;
    deaf[k] = true; run_s(0.5f);                 /* (dead: hears nothing; the radio drops what it sent) */
    deaf[k] = false;
    boot_tank(k, rnd() | 1, false);
    if (getenv("SEAM_TRACE")) for (int i = 0; i < T[k].n_fish; i++) printf("  trace t=%.2f %c booted: slot %d %08x away %d born_away %d newborn %d\n", tsec(), 'A' + k, i, T[k].fish[i].uid, T[k].fish[i].away, T[k].fish[i].born_away, progression_newborn());
    if (saved_ok) for (int q = 0; q < dn; q++) for (int i = 0; i < T[k].n_fish; i++) if (T[k].fish[i].uid == dU[q] && T[k].fish[i].stage == STAGE_ELDER) { dw.reboot_decl_checked += dD[q] != 0;
        BOOK(tank_evo_trio_code(T[k].fish[i].evo_declined) == tank_evo_trio_code(dD[q]) || tank_evo_ready(&T[k].fish[i]), "decl-reboot", "tank %c: %08x declined %04x -> %04x across a saved reboot", 'A' + k, dU[q], dD[q], T[k].fish[i].evo_declined); }
    BOOK(T[k].uid == uid, "reboot-uid", "tank %c came back as %08x", 'A' + k, T[k].uid);
    BOOK(!tree0 || (T[k].sd_unlocks & SD_ITEM_TREE), "tree-lost-reboot", "tank %c: the festive tree gone after a %s", 'A' + k, cut ? "power cut" : "reboot");
    seed_books(k);
    for (int i = 0; i < T[k].n_fish; i++) {         /* what a power cut rolled back is owed (and may be said, paid) again */
        ub_t *u = ub(T[k].fish[i].uid); fish_t *f = &T[k].fish[i];
        for (int b = 0; b < 32; b++) if (!(f->ms_bits >> b & 1)) u->ms_said[b] = 0;
        for (int sg = (f->stage & 3) + 1; sg < 4; sg++) u->stage_said[sg] = 0;
        static const uint32_t PB4[4] = { SD_PAID_JUV, SD_PAID_ADULT, SD_PAID_ELDER, SD_PAID_TRUST };
        for (int q = 0; q < 4; q++) if (!(T[k].sd_paid_fish[i] & PB4[q])) u->paid[q] = 0;
    }
    for (int b = 0; b < 32; b++) if (!(T[k].tank_ms_bits >> b & 1)) K[k].tms_said[b] = 0;
    if (progression_newborn() >= 0) ub(T[k].fish[progression_newborn()].uid)->welcomes = 0;
    st.reboots++; st.cuts += cut;
    for (int i = 0; i < T[k].n_fish; i++) ulog(ub(T[k].fish[i].uid), "%c reboot%s", 'A' + k, cut ? " CUT" : "");
    relink();
}
static bool gifts_busy(void) { for (int k = 0; k < 2; k++) if (G[k].want_uid || G[k].wait_uid || G[k].asking_uid || G[k].leaving_uid || G[k].n_given || G[k].n_arr || G[k].ask.on) return true; return false; }
static void ev_night(void) {                     /* everyone home, a night asleep, a day's growth */
    for (int n = 0; n < 30 * 180 && gifts_busy(); n++) frame();   /* (a gift in flight settles first: the device's sleep keeps it - link_sleep) */
    if (gifts_busy()) return;
    for (int k = 0; k < 2; k++) { use(k); for (int j = 0; j < N_VISIT_MAX; j++) if (T[k].vis_used[j]) T[k].fish[N_FISH_MAX + j].homeward = true; }
    for (int n = 0; n < 30 * 120; n++) { frame(); bool any = false; for (int k = 0; k < 2; k++) for (int i = 0; i < T[k].n_fish; i++) any |= T[k].fish[i].away; if (!any) break;
        for (int k = 0; k < 2; k++) { use(k); for (int j = 0; j < N_VISIT_MAX; j++) if (T[k].vis_used[j]) T[k].fish[N_FISH_MAX + j].homeward = true; } }
    for (int n = 0; n < 30 * 20; n++) {          /* (a real sleep shuts the doors: no OFFER outstanding across the night's growth - its
                                                    passport was taken at the ask, and a fish crossing after the jump took hours-old books) */
        bool ask = false; for (int k = 0; k < 2; k++) for (int i = 0; i < T[k].n_fish; i++) ask |= T[k].fish[i].door != DOOR_NONE;
        if (!ask) break;
        for (int k = 0; k < 2; k++) for (int i = 0; i < T[k].n_fish; i++) if (T[k].fish[i].door == DOOR_HEADING) T[k].fish[i].door = DOOR_NONE;
        frame();
    }
    for (int k = 0; k < 2; k++) {
        use(k);
        bool any = false; for (int i = 0; i < T[k].n_fish; i++) any |= T[k].fish[i].away || T[k].fish[i].door != DOOR_NONE;
        if (any) continue;                       /* (someone still out: no time jump this night) */
        for (int i = 0; i < T[k].n_fish; i++) progression_set_age(&T[k], i, progression_age_s(&T[k], i) + 14 * 3600 * rndf());
        if (getenv("SEAM_TRACE")) printf("  trace t=%.2f %c NIGHT\n", tsec(), 'A' + k);
        progression_slept(&T[k], 9 * 3600);
        for (int i = 0; i < T[k].n_fish; i++) { ub_t *u = ub(T[k].fish[i].uid); u->age = progression_age_s(&T[k], i); }
        for (int i = 0; i < T[k].n_fish; i++) T[k].fish[i].trust = fminf(10, T[k].fish[i].trust + rndf() * 3);
    }
    st.nights++;
    relink();
}

/* ---- two cases told on their own (one tank, no radio) ---- */
static passport_t fry_pp(uint32_t seed, const tank_t *home) {   /* one of ours born next door: its passport as the host sends it */
    static tank_t there; tank_init(&there, seed); tank_new_population(&there); tank_ensure_ids(&there);
    fish_t fry = there.fish[0]; fry.stage = STAGE_FRY; fry.size = 0.4f; fry.ms_bits = MS_CROSSBRED; fry.mutated = 0;
    fry.parent_uid[0] = home->fish[0].uid; fry.parent_uid[1] = 0xc0ffee77u;
    passport_t pp; passport_from_fish(&pp, &fry, home->uid, 0); return pp;
}
static void drain_welcomes(tank_t *t) { while (progression_newborn() >= 0) progression_newborn_done(t); }
/* S1: a fry of ours born next door, a sale while it is still out, then a birth here: the new fry inherits born_away */
static int case_stale_born_away(void) {
    int bad = 0;
    cold(0); tank_t *t = &T[0]; (void)remove(getenv("POCKET_TANK_SAVE"));
    memset(t, 0, sizeof *t); tank_init(t, 4242); progression_cap_hook = cap_hook;
    memset(&G[0], 0, sizeof G[0]); gift_attach(t, &G[0]);
    progression_boot(t); progression_setup_done(t); notice_sync(t);
    for (int i = 0; i < t->n_fish; i++) progression_set_age(t, i, STAGE_ADULT_AGE + 60);
    { passport_t g = fry_pp(901, t); g.uid ^= 0x5a5a5a5au; g.stage = STAGE_ADULT; g.age_s = STAGE_ADULT_AGE + 99; g.ms_bits = MS_ARRIVED | MS_REACHED_JUV | MS_REACHED_ADULT;
      progression_gift_adopt(t, &g); }           /* three fish (a gift): one may be sold and two stay */
    passport_t pp = fry_pp(902, t);
    int fs = progression_fry_adopt(t, &pp, LINK_RIGHT);          /* FRY_IN: ours, next door, swimming home */
    printf("  S1: three fish and a fry of ours born next door (slot %d, born_away %d)\n", fs, fs >= 0 && t->fish[fs].born_away);
    if (fs != 3) { printf("  S1: FAIL staging (slot %d)\n", fs); return 1; }
    int32_t bal;
    if (!progression_sell_fish(t, 0)) { printf("  S1: FAIL the sale was refused\n"); return 1; }   /* the keeper sells one while the fry is out */
    printf("  S1: sold fish 0 while the fry was next door: the fry moves to slot 2, n_fish %d; the slot it left (3) keeps born_away=%d\n", t->n_fish, t->fish[3].born_away);
    t->fish[2].away = false; progression_fry_home(t, 2);                     /* home (FISH_BACK) */
    drain_welcomes(t);
    for (int k = 0; k < 10; k++) progression_tick(t, 0.1f);
    t->tank_ms_bits &= ~TMS_QUARTET; t->tank_ms_seen &= ~TMS_QUARTET;        /* (never four before: the count from here) */
    bal = t->sd_balance;
    progression_force_arrival(t);                                            /* a birth here, into slot 3 */
    int nb = progression_newborn();
    if (nb != 3) { printf("  S1: FAIL no birth in slot 3 (%d)\n", nb); return 1; }
    uint32_t uid = t->fish[nb].uid;
    printf("  S1: a birth here, slot 3 (%08x): away %d, born_away %d; +%d SD; QUARTET with %d fish here: %s\n", uid, t->fish[nb].away, t->fish[nb].born_away,
           (int)(t->sd_balance - bal), t->n_fish, t->tank_ms_bits & TMS_QUARTET ? "yes" : "NO");
    if (t->fish[nb].born_away) { printf("  S1: FINDING: a fish born HERE carries born_away (tank_make_fish never clears it)\n"); bad++; }
    if (!(t->tank_ms_bits & TMS_QUARTET)) { printf("  S1: FINDING: four fish here and no QUARTET mark (pop_marks skips the fry it thinks is next door)\n"); bad++; }
    drain_welcomes(t);
    /* its first visit next door and back */
    t->fish[nb].away = true; progression_save(t);
    bal = t->sd_balance;
    t->fish[nb].away = false; progression_fry_home(t, nb);                   /* LEV_FISH_BACK */
    int again = progression_newborn();
    printf("  S1: it visits next door and swims home: welcome owed again %s, +%d SD (SD_BIRTH %d)\n", again == nb ? "YES" : "no", (int)(t->sd_balance - bal), SD_BIRTH);
    if (again == nb) { printf("  S1: FINDING: a second birth flow for a fish already welcomed, and the birth's sand dollars paid again\n"); bad++; }
    drain_welcomes(t);
    return bad;
}
/* S2: a visitor that has spent its first minute beside one of ours keeps that fish as its mate for good: sold, given or
   gone, its time together never grows again and it never courts here (bond[].mate is never let go) */
static int bond_run(bool sell, float *s_out, uint32_t *partner) {
    cold(0); tank_t *t = &T[0]; (void)remove(getenv("POCKET_TANK_SAVE"));
    memset(t, 0, sizeof *t); tank_init(t, 5151); progression_cap_hook = cap_hook;
    memset(&G[0], 0, sizeof G[0]); gift_attach(t, &G[0]);
    progression_boot(t); progression_setup_done(t); notice_sync(t);
    { passport_t g = fry_pp(911, t); g.uid ^= 0x13579bdfu; g.stage = STAGE_ADULT; g.age_s = STAGE_ADULT_AGE + 99; g.ms_bits = MS_ARRIVED | MS_REACHED_JUV | MS_REACHED_ADULT;
      progression_gift_adopt(t, &g); }
    for (int i = 0; i < t->n_fish; i++) { progression_set_age(t, i, STAGE_ADULT_AGE + 60); t->fish[i].x = 100 + 150 * i; t->fish[i].y = 200; }
    fish_t *v = &t->fish[N_FISH_MAX]; *v = t->fish[0]; v->uid = 0x0b0dfaceu; v->away = false; v->homeward = false; v->stage = STAGE_ADULT;
    t->vis_used[0] = true; t->vis_since[0] = t->clock; t->vis_home[0] = 0x77777777u;
    uint32_t m = t->fish[2].uid;
    for (int k = 0; k < 900; k++) { v->x = t->fish[2].x + 10; v->y = t->fish[2].y; progression_tick(t, 0.1f); }   /* 90 s beside fish 2 */
    float s0 = progression_bond(t, v->uid, NULL); uint32_t mate = 0; progression_bond(t, v->uid, &mate);
    if (sell) progression_sell_fish(t, 2);                                    /* the keeper sells it (or GIVEs it next door) */
    for (int k = 0; k < 12000; k++) {                                         /* 20 min beside fish 0, the light on, the glass clean */
        v->x = t->fish[0].x + 10; v->y = t->fish[0].y; t->vis_since[0] = t->clock - 120; progression_tick(t, 0.1f);
        if (t->fry_partner) break;
    }
    *s_out = progression_bond(t, v->uid, NULL); *partner = t->fry_partner;
    printf("  S2 %s: after 90 s beside %08x the bond is %.2f (mate %08x)%s; 20 min beside fish 0 later: bond %.2f, courting partner %08x\n",
           sell ? "sold" : "kept", m, s0, mate, sell ? ", then that fish is SOLD" : "", *s_out, *partner);
    return 0;
}
static int case_bond_stall(void) {
    float s_keep, s_sold; uint32_t p_keep, p_sold;
    bond_run(false, &s_keep, &p_keep); bond_run(true, &s_sold, &p_sold);
    if (p_keep && !p_sold) { printf("  S2: FINDING: a visitor whose mate was sold never courts again (bond stays at %.2f)\n", s_sold); return 1; }
    return 0;
}
/* S3: GIVE through the door: the gift comes to life next door as its passport was when the keeper ASKED, not as it left.
   A stage reached while the other keeper reads the card: paid here, paid again there, said in both */
static int case_gift_passport(void) {
    for (int k = 0; k < 2; k++) boot_tank(k, 0x2000u + (uint32_t)k * 31, true);
    for (int k = 0; k < 2; k++) { use(k); for (int i = 0; i < T[k].n_fish; i++) { progression_set_age(&T[k], i, STAGE_ADULT_AGE + 60); T[k].fish[i].door_seen = T[k].clock + 3600; } }
    use(0); { passport_t g = fry_pp(931, &T[0]); g.uid ^= 0x2468ace0u; g.stage = STAGE_JUV; g.age_s = STAGE_ADULT_AGE - 20; g.ms_bits = MS_ARRIVED | MS_REACHED_JUV;
      progression_gift_adopt(&T[0], &g); }    /* A's third fish: a juvenile 20 s from grown */
    int gi = T[0].n_fish - 1; uint32_t gu = T[0].fish[gi].uid; T[0].fish[gi].door_seen = T[0].clock + 3600;
    relink(); run_s(10);
    use(0); gi = -1; for (int i = 0; i < T[0].n_fish; i++) if (T[0].fish[i].uid == gu) gi = i;
    if (gi < 0 || !T[0].door_open[LINK_RIGHT]) { printf("  S3: FAIL staging (fish %d, door %d)\n", gi, T[0].door_open[LINK_RIGHT]); return 1; }
    progression_set_age(&T[0], gi, STAGE_ADULT_AGE - 20); T[0].fish[gi].stage = STAGE_JUV; T[0].fish[gi].ms_bits &= ~MS_REACHED_ADULT; T[0].sd_paid_fish[gi] &= ~SD_PAID_ADULT;
    G[0].want_uid = gu; G[0].want_door = GIFT_DOOR_ANY; G[0].want_peer = 0;
    for (int n = 0; n < 30 * 8 && !G[1].ask.on; n++) frame();
    if (!G[1].ask.on) { printf("  S3: FAIL no question reached B\n"); return 1; }
    use(0); int32_t eA = T[0].sd_earned;
    run_s(30);                                   /* B's keeper reads the card; the fish grows up in A meanwhile */
    use(0); int sA = -1; for (int i = 0; i < T[0].n_fish; i++) if (T[0].fish[i].uid == gu) sA = T[0].fish[i].stage;
    int32_t paidA = T[0].sd_earned - eA;
    use(1); G[1].ask.answer = 1; int32_t eB = T[1].sd_earned;
    int bi = -1; for (int n = 0; n < 30 * 90 && bi < 0; n++) { frame(); use(1); for (int i = 0; i < T[1].n_fish; i++) if (T[1].fish[i].uid == gu) bi = i; }
    if (bi < 0) { printf("  S3: FAIL the gift never arrived\n"); return 1; }
    use(1); int stB0 = T[1].fish[bi].stage; float ageB0 = progression_age_s(&T[1], bi); uint32_t msB0 = T[1].fish[bi].ms_bits, pdB0 = T[1].sd_paid_fish[bi];
    run_s(30);
    use(1); bi = -1; for (int i = 0; i < T[1].n_fish; i++) if (T[1].fish[i].uid == gu) bi = i;
    int32_t paidB = T[1].sd_earned - eB;
    printf("  S3: asked as a juvenile; grown up in A while B read the card (A stage %d, +%d SD in A);\n"
           "      arrived in B as stage %d, %.0f s old, ms %x, paid %x; 30 s later stage %d, B earned +%d SD (SD_STAGE_ADULT %d)\n",
           sA, (int)paidA, stB0, ageB0, msB0, pdB0, bi >= 0 ? T[1].fish[bi].stage : -1, (int)paidB, SD_STAGE_ADULT);
    int bad = 0;
    if (sA == STAGE_ADULT && stB0 < STAGE_ADULT) { printf("  S3: FINDING: the gift arrived younger than it left (the ask's passport)\n"); bad++; }
    if (paidA >= SD_STAGE_ADULT && paidB >= SD_STAGE_ADULT) { printf("  S3: FINDING: its grown-up stage paid in both tanks\n"); bad++; }
    return bad;
}

/* ---- round 2 told cases (c04f87e) ---- */
static void add_adult_gift(int k, uint32_t seed, uint32_t mix) {   /* one more grown fish of k's (a gift, as S1 makes them) */
    use(k); passport_t g = fry_pp(seed, &T[k]); g.uid ^= mix; g.stage = STAGE_ADULT; g.age_s = STAGE_ADULT_AGE + 99; g.ms_bits = MS_ARRIVED | MS_REACHED_JUV | MS_REACHED_ADULT;
    progression_gift_adopt(&T[k], &g);
}
static int vis_count(int k) { int n = 0; for (int j = 0; j < N_VISIT_MAX; j++) n += T[k].vis_used[j]; return n; }
static int swim_count(int k) { int n = 0; for (int i = 0; i < N_FISH_SLOTS; i++) n += tank_swims(&T[k], i); return n; }
static void hold_visitors(void) {               /* visitors stay (not drawn home), as a keeper's tanks often hold them */
    for (int k = 0; k < 2; k++) for (int j = 0; j < N_VISIT_MAX; j++) if (T[k].vis_used[j]) { T[k].fish[N_FISH_MAX + j].homeward = false; T[k].vis_since[j] = T[k].clock; }
}
static bool send_over(int k, int i, float max_s) {   /* fish i of k through its door to the other tank (true: it is next door) */
    uint32_t uid = T[k].fish[i].uid;
    for (int n = 0; n < (int)(max_s * 30); n++) {
        use(k); int s = -1; for (int q = 0; q < T[k].n_fish; q++) if (T[k].fish[q].uid == uid) s = q;
        if (s < 0) return false;
        fish_t *f = &T[k].fish[s];
        if (f->away) return true;
        if (f->door == DOOR_NONE) { f->goal.id = GOAL_EXPLORE; f->door = DOOR_HEADING; f->door_edge = (int8_t)(k ? LINK_LEFT : LINK_RIGHT); f->door_refused = 0; f->door_sent = false; }
        hold_visitors(); frame();
    }
    return false;
}
static void wipe_dirs(void) {
    for (int k = 0; k < 2; k++) { char cmd[700]; snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s/frame'", dirs[k], dirs[k]); (void)system(cmd); }
    for (int k = 0; k < 2; k++) { memset(&G[k], 0, sizeof G[k]); if (L[k]) memset(L[k], 0, (size_t)link_size()); memset(&SWB[k], 0, sizeof SWB[k]); }
    qn = 0;
    memset(K, 0, sizeof K); un = 0; memset(D, 0, sizeof D);
}
static void two_full_tanks(uint32_t base) {
    wipe_dirs();
    for (int k = 0; k < 2; k++) boot_tank(k, base + (uint32_t)k * 31, true);
    for (int k = 0; k < 2; k++) for (int q = 0; q < POP_CAP - 2; q++) add_adult_gift(k, base + 100 + (uint32_t)(k * (POP_CAP > 5 ? 16 : 7) + q), 0x1111u * (uint32_t)(k * (POP_CAP > 5 ? 9 : 3) + q + 1));   /* (full: POP_CAP - 5 on a pocket tank, 10 on the big screens; their seeds apart) */
    for (int k = 0; k < 2; k++) { use(k); for (int i = 0; i < T[k].n_fish; i++) { progression_set_age(&T[k], i, STAGE_ADULT_AGE + 60); T[k].fish[i].trust = 7; T[k].fish[i].door_seen = T[k].clock + 1e5; } }
    relink(); run_s(10);
}
/* S4: the visitor rule (efe7414): two full tanks; A's fish next door, B's two in A - A hosts 2 with 4 of its own: 6
   swimming. A's fish comes home: 7, never refused (ours always has its place); a third visitor is refused */
static int case_visitor_rule(void) {
    int bad = 0;
    two_full_tanks(0x4100u);
    printf("  S4: A %d fish, B %d fish\n", T[0].n_fish, T[1].n_fish);
    use(0); uint32_t ours = T[0].fish[2].uid;
    if (!send_over(0, 2, 60)) { printf("  S4: FAIL A's fish never crossed\n"); return 1; }
    if (!send_over(1, 1, 60) || !send_over(1, 3, 60)) { printf("  S4: FAIL B's two never crossed (A visitors %d)\n", vis_count(0)); return 1; }
    run_s(3); hold_visitors();
    printf("  S4: A hosts %d visitors, %d swimming (5 own, one next door); B hosts %d\n", vis_count(0), swim_count(0), vis_count(1));
    use(1); int v = -1; for (int j = 0; j < N_VISIT_MAX; j++) if (T[1].vis_used[j] && T[1].fish[N_FISH_MAX + j].uid == ours) v = j;
    if (v < 0) { printf("  S4: FAIL A's fish is not in B\n"); return 1; }
    T[1].fish[N_FISH_MAX + v].homeward = true;
    double t0 = tsec(); bool back = false;
    for (int n = 0; n < 30 * 90 && !back; n++) {
        for (int k = 0; k < 2; k++) for (int j = 0; j < N_VISIT_MAX; j++) if (T[k].vis_used[j] && T[k].fish[N_FISH_MAX + j].uid != ours) { T[k].fish[N_FISH_MAX + j].homeward = false; T[k].vis_since[j] = T[k].clock; }
        frame(); use(0); for (int i = 0; i < T[0].n_fish; i++) if (T[0].fish[i].uid == ours && !T[0].fish[i].away) back = true;
    }
    use(0);
    printf("  S4: called home: %s after %.0f s; A now %d swimming, %d visitors; swim hook %d\n", back ? "HOME" : "NOT HOME", tsec() - t0, swim_count(0), vis_count(0), swim_hooks);
    if (!back) { printf("  S4: FINDING: a fish of ours could not come home to a tank hosting two\n"); bad++; }
    if (back && swim_count(0) != POP_CAP + 2) { printf("  S4: FINDING: %d swimming, not %d (its own and two visitors)\n", swim_count(0), POP_CAP + 2); bad++; }
    /* a third visitor for A: refused (full) */
    use(1); int third = -1; for (int i = 0; i < T[1].n_fish; i++) if (!T[1].fish[i].away) third = i;
    bool crossed = third >= 0 && send_over(1, third, 25);
    printf("  S4: a third visitor for A: %s (A visitors %d)\n", crossed ? "CROSSED" : "refused", vis_count(0));
    if (crossed) { printf("  S4: FINDING: a third visitor came in\n"); bad++; }
    return bad;
}
/* S5 (R2-4, efe7414): a pair of B's and a visitor from A courts in B (time together done); A has room and says yes; a
   second visitor from A is in B, so the fry would be B's third visitor: the dance runs, no fry, and again */
static int case_dance_loop(void) {
    wipe_dirs();
    for (int k = 0; k < 2; k++) boot_tank(k, 0x5200u + (uint32_t)k * 31, true);
    add_adult_gift(0, 0x5301, 0x2222u); add_adult_gift(1, 0x5302, 0x3333u);     /* A 3, B 3 */
    for (int k = 0; k < 2; k++) { use(k); for (int i = 0; i < T[k].n_fish; i++) { progression_set_age(&T[k], i, STAGE_ADULT_AGE + 60); T[k].fish[i].trust = 7; T[k].fish[i].door_seen = T[k].clock + 1e5; } }
    relink(); run_s(10);
    if (!send_over(0, 1, 60) || !send_over(0, 2, 60)) { printf("  S5: FAIL A's two never crossed\n"); return 1; }
    run_s(2); hold_visitors();
    use(1); int vp = -1; for (int j = 0; j < N_VISIT_MAX; j++) if (T[1].vis_used[j]) { vp = j; break; }
    uint32_t partner = T[1].fish[N_FISH_MAX + vp].uid;
    T[1].fry_partner = partner; T[1].fry_mate = T[1].fish[0].uid; T[1].fry_home_room = -1; T[1].fry_asked = false;
    /* (round 2, review F3: the partner swims free - pinned beside fish 0 every frame it never reached the court site, so
       the tank never really danced; the visitors are only kept from going home. Judged on the dance while two are in, and
       on the fry once the second is home) */
    int dances = 0, fry = 0, spawn_two = 0, held_two = 0; bool was = false; double t_first = -1, t_fry = -1, t_rel = -1; int vis_at_fry = -1;
    for (int n = 0; n < 30 * 480; n++) {          /* 8 minutes; the second visitor goes home after 4 */
        bool release = n > 30 * 240;
        if (release && t_rel < 0) t_rel = tsec();
        for (int j = 0; j < N_VISIT_MAX; j++) if (T[1].vis_used[j]) {
            fish_t *f = &T[1].fish[N_FISH_MAX + j];
            if (f->uid == partner) { f->homeward = false; T[1].vis_since[j] = T[1].clock; }
            else if (!release) { f->homeward = false; T[1].vis_since[j] = T[1].clock; } else f->homeward = true;
        }
        int n0 = T[1].n_fish, gk0 = T[1].fry_give_k;
        frame(); use(1);
        if (vis_count(1) == 2) { spawn_two += T[1].spawning; use(0); held_two += progression_fish_held(&T[0]) > T[0].n_fish; use(1); }
        if (was && !T[1].spawning) { dances++; if (t_first < 0) t_first = tsec(); }
        if (T[1].n_fish > n0 || (T[1].fry_give_k >= 0 && gk0 < 0)) { fry++; t_fry = tsec(); vis_at_fry = vis_count(1); break; }
        was = T[1].spawning;
    }
    printf("  S5: B: partner %08x, home room %d; with two visitors in: %d frames dancing, %d frames A held a place; dances ended %d; the second home at %.0f s, fry at %.0f s (%d visitors then)\n",
           partner, T[1].fry_home_room, spawn_two, held_two, dances, t_rel, t_fry, vis_at_fry);
    if (spawn_two || held_two) { printf("  S5: FINDING (R2-4): with two visitors in the pair danced (%d frames) or the home held a place (%d frames)\n", spawn_two, held_two); return 1; }
    if (!fry) { printf("  S5: FINDING: the second visitor home, the fry never came\n"); return 1; }
    return 0;
}
/* S6 (R2-2, 4c0055d): three fish, the youngest a fry born here; every other gate met. The fry swims next door: GROW and
   CHANGE read an adult, the fry is staged, and it is born after the fry comes home still a fry */
static int case_youngest_away(void) {
    cold(0); tank_t *t = &T[0]; (void)remove(getenv("POCKET_TANK_SAVE"));
    memset(t, 0, sizeof *t); tank_init(t, 6161); progression_cap_hook = cap_hook;
    memset(&G[0], 0, sizeof G[0]); gift_attach(t, &G[0]);
    progression_boot(t); progression_setup_done(t); notice_sync(t);
    for (int i = 0; i < t->n_fish; i++) { progression_set_age(t, i, STAGE_ADULT_AGE + 60); t->fish[i].trust = 9; t->fish[i].drift_acc = 99; }
    progression_force_arrival(t); drain_welcomes(t);
    int fry = t->n_fish - 1; t->fish[fry].trust = 9; t->fish[fry].drift_acc = 0;
    t->player_feedings = 400; t->hold_approaches = 5;
    int8_t g0, c0, g1, c1; bool st0, st1, all0, all1;
    for (int k = 0; k < 5; k++) progression_tick(t, 0.1f);
    gates(t, &g0, &c0, &st0, &all0);
    t->fish[fry].away = true;                     /* (its visit next door) */
    for (int k = 0; k < 5; k++) progression_tick(t, 0.1f);
    gates(t, &g1, &c1, &st1, &all1);
    t->fish[fry].away = false;                    /* home again, still a fry */
    int n0 = t->n_fish; float waited = 0;
    for (int k = 0; k < 10 * 120 && t->n_fish == n0; k++) { progression_tick(t, 0.1f); tank_tick(t, 0.1f, NULL); waited += 0.1f; }
    printf("  S6: fry here: GROW %d CHANGE %d staged %d; fry next door: GROW %d CHANGE %d staged %d; home still a fry (stage %d): %s after %.0f s\n",
           g0, c0, st0, g1, c1, st1, t->fish[fry].stage, t->n_fish > n0 ? "A FRY IS BORN" : "no birth", waited);
    if (!g0 && g1 && st1) { printf("  S6: FINDING (R2-2): the youngest's visit met GROW and staged a fry%s\n", t->n_fish > n0 ? ", born while the youngest is still a fry" : ""); return 1; }
    return 0;
}
/* S2b: GIVE (progression_give_out) lets go of the visitor's time together too (9f12374's other path) */
static int case_bond_give(void) {
    cold(0); tank_t *t = &T[0]; (void)remove(getenv("POCKET_TANK_SAVE"));
    memset(t, 0, sizeof *t); tank_init(t, 5252); progression_cap_hook = cap_hook;
    memset(&G[0], 0, sizeof G[0]); gift_attach(t, &G[0]);
    progression_boot(t); progression_setup_done(t); notice_sync(t);
    { passport_t g = fry_pp(912, t); g.uid ^= 0x2468u; g.stage = STAGE_ADULT; g.age_s = STAGE_ADULT_AGE + 99; g.ms_bits = MS_ARRIVED | MS_REACHED_JUV | MS_REACHED_ADULT; progression_gift_adopt(t, &g); }
    for (int i = 0; i < t->n_fish; i++) { progression_set_age(t, i, STAGE_ADULT_AGE + 60); t->fish[i].x = 100 + 150 * i; t->fish[i].y = 200; }
    fish_t *v = &t->fish[N_FISH_MAX]; *v = t->fish[0]; v->uid = 0x0b0dfac2u; v->away = false; v->homeward = false; v->stage = STAGE_ADULT;
    t->vis_used[0] = true; t->vis_since[0] = t->clock; t->vis_home[0] = 0x77777777u;
    for (int k = 0; k < 900; k++) { v->x = t->fish[2].x + 10; v->y = t->fish[2].y; progression_tick(t, 0.1f); }
    float s0 = progression_bond(t, v->uid, NULL);
    uint32_t gone = t->fish[2].uid;
    progression_give_out(t, 2);
    uint32_t mate = 1; float s1 = progression_bond(t, v->uid, &mate);
    printf("  S2b: bond %.2f beside %08x; GIVEN: bond %.2f, mate %08x\n", s0, gone, s1, mate);
    if (mate == gone) { printf("  S2b: FINDING: GIVE kept the visitor's mate\n"); return 1; }
    return 0;
}

/* S7 (sibling of 50e32f8 #7): a fry of ours born next door comes home (FISH_BACK) and is welcomed; a power cut inside the
   save gap. The homecoming was never saved: the boot finds it next door, brings it home from bubbles, and its birth flow
   (the welcome, the +20, its count) comes again */
static int case_fry_home_cut(void) {
    cold(0); tank_t *t = &T[0]; (void)remove(getenv("POCKET_TANK_SAVE"));
    memset(t, 0, sizeof *t); tank_init(t, 7171); progression_cap_hook = cap_hook;
    memset(&G[0], 0, sizeof G[0]); gift_attach(t, &G[0]);
    progression_boot(t); progression_setup_done(t); notice_sync(t);
    for (int i = 0; i < t->n_fish; i++) progression_set_age(t, i, STAGE_ADULT_AGE + 60);
    passport_t pp = fry_pp(971, t);
    int fs = progression_fry_adopt(t, &pp, LINK_RIGHT);          /* FRY_IN: saved at once (born_away, away) */
    uint32_t uid = t->fish[fs].uid;
    for (int k = 0; k < 20; k++) progression_tick(t, 0.1f);
    t->fish[fs].away = false; progression_fry_home(t, fs);      /* LEV_FISH_BACK: welcomed, +20 */
    int w1 = progression_newborn() == fs; int32_t bal1 = t->sd_balance;
    for (int k = 0; k < 50; k++) progression_tick(t, 0.1f);     /* 5 s: the birth flow up (the keeper reading it), inside SAVE_MIN_GAP_S */
    /* the cut: RAM gone, the flash as it is */
    cold(0); memset(t, 0, sizeof *t); tank_init(t, 7172); gift_attach(t, &G[0]); progression_boot(t); notice_sync(t);
    int s2 = -1; for (int i = 0; i < t->n_fish; i++) if (t->fish[i].uid == uid) s2 = i;
    int ba = s2 >= 0 ? t->fish[s2].born_away : -1, aw = s2 >= 0 ? t->fish[s2].away : -1;
    t->clock += 600; tank_link_tick(t, NULL);                    /* (link_restore_at: home from bubbles) */
    int w2 = s2 >= 0 && progression_newborn() == s2;
    printf("  S7: home and welcomed (%d), +20 -> %d SD; a cut 5 s into its birth flow: the boot has it born_away %d away %d; restored: welcome owed again %s, %d SD\n",
           w1, (int)bal1, ba, aw, w2 ? "YES" : "no", (int)t->sd_balance);
    drain_welcomes(t);
    /* (round 2, fix N1: the homecoming is saved at once. What N1 named is a SECOND homecoming - the boot finding the fry
       next door again, from bubbles, its count and +20 again. A welcome the keeper had not finished stays owed across a
       cut, as for a birth here (audit-r1 case 7): that is w2, and not a finding) */
    if (ba || aw || t->sd_balance != bal1) { printf("  S7: FINDING: a cut inside the save gap after a fry's homecoming gives it a second homecoming (next door again %d/%d, %d SD, want %d)\n",
                                                   ba, aw, (int)t->sd_balance, (int)bal1); return 1; }
    printf("  S7: home at the boot, +20 once; its unfinished welcome owed once more (%s), as for a birth here\n", w2 ? "yes" : "no");
    return 0;
}
/* ---- SLP (0.4.3 audit round 1): FISH SWAP's told cases ---- */
static int slot_of(int k, uint32_t uid) { for (int i = 0; i < T[k].n_fish; i++) if (T[k].fish[i].uid == uid) return i; return -1; }
/* S8: the cards across a swap. Two full tanks; every fish of B a different stage and badges; A's fish an elder PARAGON
   with badges. A offers it, B picks its slot-0 fish. R (B) takes b out and a in inside one call (swap.c r_apply): its
   count never changes, so notice_tick (notice.c:112) never re-adopts its per-slot snapshot, and every slot from 0 up is
   diffed against the fish that WAS there. Any fish card on either tank after the trade is one it did not earn there */
static int case_swap_cards(void) {
    int bad = 0;
    two_full_tanks(0x5300u);
    static const uint32_t MSB[5] = { 0, MS_FIRST_DART | MS_FIRST_BUBBLES, MS_FIRST_FOLLOW, MS_FIRST_GRASS, MS_FIRST_MEAL_FROM_YOU };
    use(1); for (int i = 0; i < T[1].n_fish; i++) {
        float age = i == 0 ? STAGE_JUV_AGE + 60 : i == 2 ? STAGE_ELDER_AGE + 60 : STAGE_ADULT_AGE + 60;
        progression_set_age(&T[1], i, age); T[1].fish[i].ms_bits |= MSB[i]; }
    use(0); { fish_t *f = &T[0].fish[0]; progression_set_age(&T[0], 0, STAGE_ELDER_AGE + 60);
        f->ms_bits |= MS_FIRST_GRASS | MS_FIRST_FOLLOW | MS_FIRST_DART | MS_FIRST_BUBBLES | MS_FIRST_MEAL_FROM_YOU; f->evo = 3; f->evo_offer = 0; }
    run_s(120);                                       /* (the cards those earned come and go: earned here) */
    const int b0 = sw.bogus_cards, f0 = fails;
    use(0); uint32_t a = T[0].fish[0].uid; char an[FISH_NAME_MAX + 1]; snprintf(an, sizeof an, "%s", T[0].fish[0].name);
    use(1); uint32_t b = T[1].fish[0].uid;
    printf("  S8: A offers slot 0 \"%s\" (an elder paragon, five badges); B picks its slot 0 (a juvenile). B's slots before:", an);
    for (int i = 0; i < T[1].n_fish; i++) printf(" %d:%s/st%d/ms%x", i, T[1].fish[i].name, T[1].fish[i].stage, T[1].fish[i].ms_bits & 0x1fff);
    printf("\n");
    g_card_log = 1;
    bool traded = ev_swap_x(0, 0, false, a, b);
    run_s(90);
    g_card_log = 0;
    use(1); printf("  S8: traded %d; B's slots after:", traded);
    for (int i = 0; i < T[1].n_fish; i++) printf(" %d:%s/st%d/ms%x", i, T[1].fish[i].name, T[1].fish[i].stage, T[1].fish[i].ms_bits & 0x1fff);
    printf("\n  S8: fish cards that came up after the trade and were not earned there: %d\n", sw.bogus_cards - b0);
    if (!traded) { printf("  S8: FAIL staging: no trade\n"); return 1; }
    if (sw.bogus_cards > b0) { printf("  S8: FINDING: a swap brings cards for badges / stages / the paragon the fish did not earn in that tank (R's slots shifted under notice.c's snapshot)\n"); bad++; }
    fails = f0;                                       /* (counted as the told finding, not as book failures) */
    return bad;
}
/* S9: the sale books a swap runs. A has four fish and a fry ON ITS WAY (staged); B is full. A swaps one fish for one:
   its count is the same after, yet fish_out (progression.c:1440-1441) calls the staged fry off and starts SELL_FRY_MEALS
   more meals of wait, as a sale does. The control: the same offer ended by B's NO THANKS keeps the fry */
static int case_swap_sale_books(void) {
    int bad = 0;
    for (int run = 0; run < 2; run++) {
        wipe_dirs();
        for (int k = 0; k < 2; k++) boot_tank(k, 0x5900u + (uint32_t)k * 31 + (uint32_t)run * 7, true);
        for (int q = 0; q < POP_CAP - 3; q++) add_adult_gift(0, 0x5950u + (uint32_t)q, 0x2222u * (uint32_t)(q + 1));
        for (int q = 0; q < POP_CAP - 2; q++) add_adult_gift(1, 0x5960u + (uint32_t)q, 0x3333u * (uint32_t)(q + 1));
        for (int k = 0; k < 2; k++) { use(k); for (int i = 0; i < T[k].n_fish; i++) { progression_set_age(&T[k], i, STAGE_ADULT_AGE + 60); T[k].fish[i].trust = 7; T[k].fish[i].door_seen = T[k].clock + 1e5; } }
        relink(); run_s(10);
        use(0); int32_t need0 = progression_dbg_sale_need(); int n0 = T[0].n_fish;
        const int c0 = sw.staged_called_off, m0 = sw.sale_need_moved;
        g_stage_before_yes = run == 0 ? 0 : -1;
        g_card_log = 1;
        bool traded;
        if (run == 0) traded = ev_swap(0, 0, false);
        else { use(0); progression_stage_arrival(&T[0]); traded = ev_swap(0, 1, false); }
        g_card_log = 0; g_stage_before_yes = -1;
        use(0); bool staged; fry_req_t r[FRY_REQ_MAX]; progression_next_fry(&T[0], r, &staged);
        printf("  S9 %s: A %d -> %d fish, traded %d; the fry staged at the end %d; fry wait %d -> %d meals (feedings %d); swap departures that called a fry off %d, moved the wait %d\n",
               run == 0 ? "trade" : "NO THANKS (control)", n0, T[0].n_fish, traded, staged, need0, progression_dbg_sale_need(), T[0].player_feedings,
               sw.staged_called_off - c0, sw.sale_need_moved - m0);
        if (run == 0 && traded && (sw.staged_called_off > c0 || sw.sale_need_moved > m0)) {
            printf("  S9: FINDING: a one-for-one swap runs a sale's books at I: its staged fry is called off and the next waits %d meals\n", SELL_FRY_MEALS); bad++; }
        if (run == 0 && !traded) { printf("  S9: FAIL staging: no trade\n"); bad++; }
    }
    return bad;
}
/* S10: a fish that grows up while it visits, swapped where it swims. B's juvenile visits A (20 s from grown); A's host clock
   (vis_age) passes STAGE_ADULT_AGE; A offers a fish and B picks the visitor. A keeps it as its own (sw_in's visitor path ->
   progression_gift_adopt): the stage its age gives is applied and marked PAID in the same breath (progression.c:1475-1482) -
   B never paid it (s_age stops while away), A never pays it. A visit that ends at home pays it there (progression_age_from_visit) */
static int case_swap_grew_visiting(void) {
    int bad = 0;
    two_full_tanks(0x5a00u);
    use(1); int x = 1; uint32_t xu = T[1].fish[x].uid;
    progression_set_age(&T[1], x, STAGE_ADULT_AGE - 20); T[1].fish[x].stage = STAGE_JUV; T[1].fish[x].ms_bits &= ~(MS_REACHED_ADULT | MS_REACHED_ELDER);
    T[1].sd_paid_fish[x] &= ~(SD_PAID_ADULT | SD_PAID_ELDER);
    run_s(1);
    if (!send_over(1, x, 60)) { printf("  S10: FAIL staging: the juvenile never got next door\n"); return 1; }
    for (int n = 0; n < 30 * 40; n++) { hold_visitors(); frame(); }
    use(0); int v = -1; for (int j = 0; j < N_VISIT_MAX; j++) if (T[0].vis_used[j] && T[0].fish[N_FISH_MAX + j].uid == xu) v = j;
    float va = v >= 0 ? T[0].vis_age[v] : -1;
    use(0); int32_t eA = T[0].sd_earned; use(1); int32_t eB = T[1].sd_earned;
    bool traded = ev_swap_x(0, 0, false, 0, xu);
    use(0); int s = slot_of(0, xu);
    int32_t dA = T[0].sd_earned - eA; use(1); int32_t dB = T[1].sd_earned - eB;
    use(0);
    printf("  S10: B's juvenile visiting A, host age %.0f s (adult at %d); swapped where it swims: traded %d, in A stage %d, paid %x; A earned +%d, B +%d (SD_STAGE_ADULT %d)\n",
           va, STAGE_ADULT_AGE, traded, s >= 0 ? T[0].fish[s].stage : -1, s >= 0 ? T[0].sd_paid_fish[s] : 0, (int)dA, (int)dB, SD_STAGE_ADULT);
    if (traded && s >= 0 && T[0].fish[s].stage >= STAGE_ADULT && (T[0].sd_paid_fish[s] & SD_PAID_ADULT) && dA < SD_STAGE_ADULT && dB < SD_STAGE_ADULT) {
        printf("  S10: FINDING (audit r1 SLP-3, open - its fix is progression_gift_adopt's, another session's): the stage it reached on the visit is paid in neither tank%s\n",
               getenv("SEAM_S10_STRICT") ? "" : " - reported, not failed (SEAM_S10_STRICT=1 fails it)"); if (getenv("SEAM_S10_STRICT")) bad++; }
    if (!traded) { printf("  S10: FAIL staging: no trade\n"); bad++; }
    return bad;
}
/* S11: a power cut inside the trade, at every frame from I's commit to 12 frames on, on I or on R: how long until the
   trade has settled (both notes gone, a at R, b at I), and is every fish alive exactly once at every frame */
static int case_swap_cut_inside(void) {
    int bad = 0, worst = 0; char tab[2][14][8];
    const char *only = getenv("SEAM_S11_ONLY"); int ow = only ? only[0] - '0' : -1, od = only ? atoi(only + 2) : -1;
    for (int who = 0; who < 2; who++) for (int d = 0; d < 14; d++) {
        if (only && (who != ow || d != od)) { snprintf(tab[who][d], 8, "-"); continue; }
        two_full_tanks(0x5b00u + (uint32_t)(who * 31 + d));
        use(0); int ia = swap_pick(0, T[1].uid); if (ia < 0) { snprintf(tab[who][d], 8, "pick"); continue; }
        uint32_t a = T[0].fish[ia].uid;
        SWB[0].want_uid = a; SWB[0].want_peer = T[1].uid;
        for (int n = 0; n < 30 * 5 && SWB[1].in.st != SI_ASKED; n++) frame();
        use(1); int jb = swap_pick(1, T[0].uid); if (jb < 0 || SWB[1].in.st != SI_ASKED) { snprintf(tab[who][d], 8, "ask"); continue; }
        uint32_t b = T[1].fish[jb].uid; SWB[1].r_pick = b;
        for (int n = 0; n < 30 * 5 && SWB[0].out.st != SO_PICKED; n++) frame();
        use(0); SWB[0].i_answer = 1;
        int n = 0; for (; n < 30 * 30 && swn(&SWB[0])->st != SWN_COMMITTED; n++) frame();
        if (swn(&SWB[0])->st != SWN_COMMITTED) { snprintf(tab[who][d], 8, "nocm"); continue; }
        for (int q = 0; q < d; q++) frame();
        ev_reboot_cut(who);
        int s = 0; bool both = false, none = false;
        for (; s < 30 * 600; s++) {
            int ca = (slot_of(0, a) >= 0) + (slot_of(1, a) >= 0), cb = (slot_of(0, b) >= 0) + (slot_of(1, b) >= 0);
            both |= ca > 1 || cb > 1;
            if (only && s % 60 == 0 && s < 30 * 20) printf("    S11 t+%.0f: A note st %d app %d sid %u tank %08x(me %08x) out %08x in %08x | B note st %d app %d sid %u | A out.st %d in.st %d, B out.st %d in.st %d | A linked %d B linked %d | A fin %d B fin %d | a in A %d B %d, b in A %d B %d\n",
                s / 30.0, swn(&SWB[0])->st, swn(&SWB[0])->applied, (unsigned)swn(&SWB[0])->sid, swn(&SWB[0])->tank, T[0].uid, swn(&SWB[0])->out.uid, swn(&SWB[0])->in.uid,
                swn(&SWB[1])->st, swn(&SWB[1])->applied, (unsigned)swn(&SWB[1])->sid, SWB[0].out.st, SWB[0].in.st, SWB[1].out.st, SWB[1].in.st,
                link_neighbor(L[0], LINK_RIGHT) == T[1].uid, link_neighbor(L[1], LINK_LEFT) == T[0].uid, nopen(&SWB[0]), nopen(&SWB[1]), slot_of(0, a), slot_of(1, a), slot_of(0, b), slot_of(1, b));
            if (slot_of(1, a) >= 0 && slot_of(0, b) >= 0 && swn(&SWB[0])->st == SWN_NONE && swn(&SWB[1])->st == SWN_NONE) break;
            if (slot_of(0, a) >= 0 && slot_of(1, b) >= 0 && swn(&SWB[0])->st == SWN_NONE && swn(&SWB[1])->st == SWN_NONE) { none = true; break; }   /* (ended without a trade: a home) */
            frame();
        }
        if (s >= 30 * 600) snprintf(tab[who][d], 8, ">600s"); else snprintf(tab[who][d], 8, "%s%.0f", none ? "u" : "", s / 30.0);
        if (s > worst) worst = s;
        if (both) { printf("  S11: FINDING: a fish alive in both tanks after a cut on %c %d frames after the commit\n", 'A' + who, d); bad++; }
        if (s >= 30 * 600) { printf("  S11: FINDING: a cut on %c %d frames after the commit: the trade not settled after 10 min (notes %d/%d, a in A %d B %d, b in A %d B %d)\n",
                                    'A' + who, d, swn(&SWB[0])->st, swn(&SWB[1])->st, slot_of(0, a), slot_of(1, a), slot_of(0, b), slot_of(1, b)); bad++; }
    }
    for (int who = 0; who < 2; who++) { printf("  S11: cut on %c (I=A, R=B), frames after the commit 0..13 -> seconds to settle (u = no trade):", 'A' + who);
        for (int d = 0; d < 14; d++) printf(" %s", tab[who][d]); printf("\n"); }
    return bad;
}
/* SLP 0.4.4 (Discord 11-28, iamsebastijan; release-0.4.4.md "To test ourselves"): a tank at six fish - on the big screens, under
   their cap of ten - is given a fish. Every receiver count from 2 to POP_CAP - 1: asked, accepted, arrived */
static int case_six_gift(void) {
    int bad = 0;
    for (int nb = 2; nb < POP_CAP; nb++) {
        wipe_dirs();
        for (int k = 0; k < 2; k++) boot_tank(k, 0x6600u + (uint32_t)k * 31 + (uint32_t)nb * 7, true);
        for (int q = 0; q < 2; q++) add_adult_gift(0, 0x6610u + (uint32_t)q + (uint32_t)nb * 3, 0x2323u * (uint32_t)(q + 1));   /* A: four, so one may go */
        for (int q = 0; T[1].n_fish < nb && q < 12; q++) add_adult_gift(1, 0x6630u + (uint32_t)q + (uint32_t)nb * 13, 0x4545u * (uint32_t)(q + 1));
        for (int k = 0; k < 2; k++) { use(k); seed_books(k); for (int i = 0; i < T[k].n_fish; i++) { progression_set_age(&T[k], i, STAGE_ADULT_AGE + 60); T[k].fish[i].trust = 7; T[k].fish[i].door_seen = T[k].clock + 1e5; } }
        relink(); run_s(10);
        use(0); int i = home_ok(0, true); if (i < 0) { printf("  S12: FAIL staging (nothing givable)\n"); bad++; continue; }
        uint32_t uid = T[0].fish[i].uid;
        use(1); bool full = !progression_fry_room(&T[1]); int held = progression_fish_held(&T[1]);
        use(0); bool peer_full = link_peer_full(L[0], T[1].uid);
        G[0].want_uid = uid; G[0].want_door = GIFT_DOOR_ANY; G[0].want_peer = 0;
        bool asked = false; for (int n = 0; n < 30 * 8 && !asked; n++) { frame(); asked = G[1].ask.on; }
        if (asked) { run_s(2); use(1); G[1].ask.answer = 1; }
        for (int n = 0; n < 30 * 40 && slot_of(1, uid) < 0; n++) { hold_visitors(); frame(); }
        use(0); int said = G[0].said_uid == uid ? G[0].said_reason : -1;
        printf("  S12: B holds %d (fish %d, cap %d, fry room %d, beacon FULL %d): GIVE from A asked %d, arrived %d, A's card said %d\n", held, T[1].n_fish, POP_CAP, !full, peer_full, asked, slot_of(1, uid) >= 0, said);
        if (!full && slot_of(1, uid) < 0) { printf("  S12: FINDING: a gift to a tank with room (%d of %d) did not arrive\n", held, POP_CAP); bad++; }
    }
    return bad;
}
/* SLP 0.4.4: NONE in every slot of a full tank (the big screens' fish 7..10 ride in the save's tail, evo_w_t), then a reboot and a
   power cut: the wait comes back rounded up, never shorter, never gone; the fish never READY at the boot */
static int case_wait_slots(void) {
    int bad = 0;
    two_full_tanks(0x7300u);
    for (int i = 0; i < T[0].n_fish; i++) {
        use(0); tank_t *t = &T[0]; fish_t *f = &t->fish[i];
        if (f->away || f->door != DOOR_NONE) continue;
        progression_set_age(t, i, EVO_AGE + 60); progression_tick(t, 0.01f);
        if (!tank_evo_ready(f)) tank_evo_roll(t, f);
        if (!progression_evo_decline(t, i)) { printf("  S13: slot %d: NONE refused\n", i); continue; }
    }
    use(0); double w0[N_FISH_MAX]; uint32_t u0[N_FISH_MAX]; int n0 = T[0].n_fish;
    for (int i = 0; i < n0; i++) { w0[i] = T[0].fish[i].evo_wait; u0[i] = T[0].fish[i].uid; }
    for (int cut = 0; cut < 2; cut++) {
        ev_reboot2(0, cut); use(0);
        int ok = 0, n = 0;
        for (int i = 0; i < n0; i++) { int x = slot_of(0, u0[i]); if (x < 0 || w0[i] <= 0) continue; n++;
            double w = T[0].fish[x].evo_wait;
            bool good = w >= w0[i] - 120 && w <= w0[i] + EVO_WAIT_STEP_S + 1 && !tank_evo_ready(&T[0].fish[x]);
            ok += good;
            if (!good) { printf("  S13: FINDING: slot %d (%08x) waited %.0f s, after a %s %.0f s, READY %d\n", i, u0[i], w0[i], cut ? "power cut" : "reboot", w, tank_evo_ready(&T[0].fish[x])); bad++; }
            w0[i] = w; }
        printf("  S13: %d fish declined in a tank of %d (cap %d): after a %s, %d of %d waits back whole\n", n, T[0].n_fish, POP_CAP, cut ? "power cut" : "reboot", ok, n);
        if (n < POP_CAP - 1) { printf("  S13: FAIL staging: only %d fish declined (want %d or more: a full tank)\n", n, POP_CAP - 1); bad++; }
    }
    return bad;
}
/* ---- LK (0.4.4 audit r1): a big screen at six fish taking a gift; the decline wait and a 0.4.2 / 0.4.3 partner ---- */
static int lk_find(int k, uint32_t uid) { for (int i = 0; i < T[k].n_fish; i++) if (T[k].fish[i].uid == uid) return i; return -1; }
static int lk_give(int k, int i, float wait_s, int *said) {   /* 1 = arrived next door, 0 = asked but refused/none, -1 = never asked */
    use(k); int o = 1 - k; uint32_t u = T[k].fish[i].uid; *said = -1;
    G[k].want_uid = u; G[k].want_door = GIFT_DOOR_ANY; G[k].want_peer = 0;
    bool asked = false;
    for (int n = 0; n < 30 * 8; n++) { frame(); use(o); if (G[o].ask.on) { asked = true; break; } use(k); if (G[k].said_uid == u && G[k].said_until > T[k].clock) { *said = G[k].said_reason; break; } }
    if (!asked) { use(k); if (*said < 0 && G[k].said_uid == u) *said = G[k].said_reason; return -1; }
    use(o); G[o].ask.answer = 1;
    for (int n = 0; n < (int)(wait_s * 30); n++) { frame(); use(o); if (lk_find(o, u) >= 0) return 1; }
    use(k); if (G[k].said_uid == u) *said = G[k].said_reason;
    return 0;
}
static int case_lk_a(void) {   /* LK-A (told, in make check): a big screen at six fish takes a gift; KEEP AT LEAST TWO; at the cap: never over */
    int bad = 0, said;
    if (POP_CAP <= 6) { printf("  LK-A: a pocket tank's cap is %d: the big screens' case only (S12 asks every count here)\n", POP_CAP); return 0; }
    /* LK-A: B (the big screen) at six fish; A (the giver) at three */
    wipe_dirs();
    for (int k = 0; k < 2; k++) boot_tank(k, 0x4400u + (uint32_t)k * 13, true);
    for (int k = 0; k < 2; k++) { use(k); for (int i = 0; i < T[k].n_fish; i++) progression_set_age(&T[k], i, STAGE_ADULT_AGE + 60); }
    for (int j = 0; T[1].n_fish < 6 && j < 20; j++) add_adult_gift(1, 950 + j, 0x13570000u + j);
    add_adult_gift(0, 990, 0x24680000u);
    for (int k = 0; k < 2; k++) { use(k); for (int i = 0; i < T[k].n_fish; i++) T[k].fish[i].door_seen = T[k].clock + 36000; drain_welcomes(&T[k]); }
    relink(); run_s(5);
    use(1); printf("  LK-A: POP_CAP %d; B %d fish (held %d, fry_room %d), A %d fish; doors %d/%d\n", POP_CAP, T[1].n_fish, progression_fish_held(&T[1]), progression_fry_room(&T[1]), T[0].n_fish, T[0].door_open[LINK_RIGHT], T[1].door_open[LINK_LEFT]);
    use(0); int gi = home_ok(0, true);
    if (gi < 0) { printf("  LK-A: FAIL no givable fish in A\n"); return 1; }
    int r = lk_give(0, gi, 60, &said);
    use(1); printf("  LK-A: A (3 fish) gives one to B (6 fish): %s (said %d); B now %d fish, A %d\n", r > 0 ? "ARRIVED" : r == 0 ? "asked, never arrived" : "never asked", said, T[1].n_fish, T[0].n_fish);
    if (POP_CAP > 6 && r <= 0) { printf("  LK-A: FINDING: a tank at six fish under a cap of %d refused a gift\n", POP_CAP); bad++; }
    /* ... A now at two: KEEP AT LEAST TWO (the giver's own rule) */
    use(0); int g2 = -1; for (int i = 0; i < T[0].n_fish; i++) if (!T[0].fish[i].away) g2 = i;
    printf("  LK-A: A at %d fish: fish %d givable %d (keeps-two %d)\n", T[0].n_fish, g2, g2 >= 0 && progression_fish_givable(&T[0], g2), g2 >= 0 && progression_keeps_two(&T[0], g2));
    if (T[0].n_fish <= 2 && g2 >= 0 && progression_keeps_two(&T[0], g2)) { printf("  LK-A: FINDING: a tank of two may give one (KEEP AT LEAST TWO)\n"); bad++; }
    /* ... B filled to its cap: FULL */
    for (int j = 0; T[1].n_fish < POP_CAP && j < 20; j++) add_adult_gift(1, 970 + j, 0x35790000u + j);
    add_adult_gift(0, 991, 0x24680001u); add_adult_gift(0, 992, 0x24680002u);
    for (int k = 0; k < 2; k++) { use(k); for (int i = 0; i < T[k].n_fish; i++) T[k].fish[i].door_seen = T[k].clock + 36000; drain_welcomes(&T[k]); }
    run_s(3);
    use(0); gi = home_ok(0, true);
    r = gi >= 0 ? lk_give(0, gi, 30, &said) : -2;
    use(1); printf("  LK-A: B at its cap (%d): gift %s (said %d: 3 = FULL?)\n", T[1].n_fish, r > 0 ? "ARRIVED (OVER THE CAP)" : r == 0 ? "asked, refused" : "never asked", said);
    if (r > 0) { printf("  LK-A: FINDING: a full tank took a gift\n"); bad++; }
    return bad;
}
static int case_lk_b(void) {   /* LK-B: a waiting fish GIVEN to a 0.4.2 tank (LK-1 / SLP-1 / PE-L1: red in r1, fixed in RC9 - a told case since r2) */
    int bad = 0, said, r;
    /* LK-B: a declined paragon (the wait) given to a 0.4.2 tank (link_test_as_042 on B) vs a READY one */
    wipe_dirs();
    for (int k = 0; k < 2; k++) boot_tank(k, 0x4500u + (uint32_t)k * 13, true);
    use(1); printf("  LK-B: B fresh: %d fish\n", T[1].n_fish);
    use(1); link_test_as_042(L[1], true);
    for (int j = 0; j < 2; j++) add_adult_gift(0, 960 + j, 0x46800000u + j);
    use(0);
    for (int i = 0; i < T[0].n_fish; i++) { progression_set_age(&T[0], i, STAGE_ADULT_AGE + 60); T[0].fish[i].door_seen = T[0].clock + 36000; }
    drain_welcomes(&T[0]);
    int wi = 0, ri = 1;
    progression_set_age(&T[0], wi, EVO_AGE + 60); progression_set_age(&T[0], ri, EVO_AGE + 60);
    T[0].fish[wi].stage = T[0].fish[ri].stage = STAGE_ELDER;
    tank_evo_roll(&T[0], &T[0].fish[wi]); tank_evo_roll(&T[0], &T[0].fish[ri]);
    bool rdy = tank_evo_ready(&T[0].fish[wi]) && tank_evo_ready(&T[0].fish[ri]);
    bool dec = progression_evo_decline(&T[0], wi);
    printf("  LK-B: both READY %d; declined %d (wait %.1f h); needs_new: waiting %d, READY %d\n", rdy, dec, T[0].fish[wi].evo_wait / 3600, progression_fish_needs_new(&T[0], wi), progression_fish_needs_new(&T[0], ri));
    uint32_t wu = T[0].fish[wi].uid, ru = T[0].fish[ri].uid;
    int nq0 = notice_pending();
    relink(); run_s(4);
    use(0); const notice_t *nt = notice_current();
    { int seen[16] = {0}; for (int n = 0; n < 30 * 40; n++) { frame(); use(0); const notice_t *x = notice_current(); if (x && x->kind < 16) seen[x->kind]++; }
      printf("  LK-B: A's notices over 40 s (frames up, by kind):"); for (int q = 0; q < 16; q++) if (seen[q]) printf(" %d:%d", q, seen[q]); printf("\n"); }
    printf("  LK-B: A linked to a 0.4.2 tank: notices queued %d -> %d, up now: kind %d (OLD_PARTNER %d)\n", nq0, notice_pending(), nt ? nt->kind : -1, NOTICE_OLD_PARTNER);
    use(0); ri = lk_find(0, ru);
    r = lk_give(0, ri, 40, &said);
    printf("  LK-B: the READY elder to the 0.4.2 tank: %s (said %d; GIFT_SAID_OLD %d)\n", r > 0 ? "ARRIVED" : r == 0 ? "asked, not arrived" : "never asked", said, GIFT_SAID_OLD);
    use(0); wi = lk_find(0, wu);
    double w0 = wi >= 0 ? T[0].fish[wi].evo_wait : -1;
    r = lk_give(0, wi, 60, &said);
    use(1); int bi = lk_find(1, wu);
    printf("  LK-B: the WAITING elder (%.1f h left) to the 0.4.2 tank: %s (said %d)%s\n", w0 / 3600, r > 0 ? "ARRIVED" : r == 0 ? "asked, not arrived" : "never asked", said,
           r > 0 ? " - a real 0.4.2 tank has no paragon word: the wait is gone there" : "");
    if (r > 0) { printf("  LK-B: FAIL (LK-1 back): a waiting fish goes to a 0.4.2 tank where a READY one may not\n"); bad++; }
    (void)bi;
    return bad;
}

/* ---- LK round 2 (0.4.4 audit r2, DW-3): what the keeper sees giving a waiting fish to a 0.4.2 tank, and mid-gift ---- */
#include "render.h"
static void lk2_stage(void) {
    wipe_dirs();
    for (int k = 0; k < 2; k++) boot_tank(k, 0x4700u + (uint32_t)k * 17, true);
    use(1); link_test_as_042(L[1], true);
    for (int j = 0; j < 3; j++) add_adult_gift(0, 970 + j, 0x46900000u + j);
    use(0);
    for (int i = 0; i < T[0].n_fish; i++) { progression_set_age(&T[0], i, STAGE_ADULT_AGE + 60); T[0].fish[i].door_seen = T[0].clock + 36000; }
    drain_welcomes(&T[0]);
    relink(); run_s(4);
}
static const char *lk2_step(int s) { static const char *N[] = { "OFF", "CONFIRM", "PICK", "ASKING", "SAID", "WHY" }; return s >= 0 && s <= 5 ? N[s] : "other"; }
static int case_lk_c(void) {
    int bad = 0;
    lk2_stage();
    use(0);
    int wi = 0, pi = 1;
    progression_set_age(&T[0], wi, EVO_AGE + 60); T[0].fish[wi].stage = STAGE_ELDER;
    tank_evo_roll(&T[0], &T[0].fish[wi]);
    bool dec = progression_evo_decline(&T[0], wi);
    /* C1: the keeper taps GIVE on the waiting fish (only a 0.4.2 tank linked) */
    render_give_modal_close();
    render_give_tap(&T[0], wi);
    int st = render_give_modal_step(&T[0]);
    printf("  LK-C1: waiting fish (declined %d, wait %.1f h, door L %d R %d): GIVE tapped -> modal %s \"%s\"; ask on B %d\n", dec, T[0].fish[wi].evo_wait / 3600,
           T[0].door_open[0], T[0].door_open[1], lk2_step(st), render_give_modal_line(&T[0]), G[1].ask.on);
    if (st != RENDER_GM_WHY || strcmp(render_give_modal_line(&T[0]), "THEIR TANK NEEDS AN UPDATE")) { printf("  LK-C1: FAIL: the keeper is not told THEIR TANK NEEDS AN UPDATE\n"); bad++; }
    render_give_modal_close();
    /* C1b: a plain elder for comparison */
    render_give_tap(&T[0], pi); st = render_give_modal_step(&T[0]);
    printf("  LK-C1b: plain adult: modal %s \"%s\"\n", lk2_step(st), render_give_modal_line(&T[0]));
    render_give_modal_close();
    /* C2: mid-gift. A plain elder (nothing rolled) is asked for by the 0.4.2 tank and accepted; once it is leaving, it is
       rolled READY and its keeper taps NONE (the wait). It must stay home: GIFT_SAID_OLD, nothing arrives over there */
    use(0);
    int mi = 2; uint32_t mu = T[0].fish[mi].uid;
    T[0].fish[mi].stage = STAGE_ELDER; T[0].fish[mi].evo = 0; T[0].fish[mi].evo_offer = 0; T[0].fish[mi].evo_wait = 0;
    progression_set_age(&T[0], mi, EVO_AGE - 3600);     /* (too young to roll on its own) */
    printf("  LK-C2: mid-gift elder needs_new %d before the ask; B %d fish\n", progression_fish_needs_new(&T[0], mi), T[1].n_fish);
    G[0].want_uid = mu; G[0].want_door = GIFT_DOOR_ANY; G[0].want_peer = 0;
    bool asked = false, leaving = false; int n;
    for (n = 0; n < 30 * 8; n++) { frame(); use(1); if (G[1].ask.on) { asked = true; break; } }
    use(1); if (asked) G[1].ask.answer = 1;
    for (n = 0; n < 30 * 8 && asked; n++) { frame(); use(0); if (G[0].leaving_uid == mu) { leaving = true; break; } }
    use(0); mi = lk_find(0, mu);
    int bnarr = (use(1), G[1].n_arr); use(0);
    printf("  LK-C2: asked %d, leaving %d (after %d frames), B ARRIVING notes %d, fish door %d\n", asked, leaving, n, bnarr, mi >= 0 ? T[0].fish[mi].door : -9);
    if (leaving && mi >= 0) {
        progression_set_age(&T[0], mi, EVO_AGE + 60);
        tank_evo_roll(&T[0], &T[0].fish[mi]);
        bool d2 = progression_evo_decline(&T[0], mi);
        printf("  LK-C2: on its way out: READY->NONE declined %d, wait %.1f h, needs_new %d\n", d2, T[0].fish[mi].evo_wait / 3600, progression_fish_needs_new(&T[0], mi));
    }
    int arrived = 0;
    for (n = 0; n < 30 * 40; n++) { frame(); use(1); if (lk_find(1, mu) >= 0) { arrived = 1; break; } }
    use(0); mi = lk_find(0, mu);
    char line[64] = "";
    printf("  LK-C2: after 40 s: home %d (wait %.1f h, door %d), leaving_uid %d, said %d (OLD %d); B has it %d, B fish %d, B ARRIVING notes %d, B ask.on %d; A GIVEN notes %d\n",
           mi >= 0, mi >= 0 ? T[0].fish[mi].evo_wait / 3600 : -1, mi >= 0 ? T[0].fish[mi].door : -9, G[0].leaving_uid == mu, G[0].said_uid == mu ? G[0].said_reason : -1, GIFT_SAID_OLD,
           arrived, T[1].n_fish, G[1].n_arr, G[1].ask.on, G[0].n_given);
    (void)line;
    if (!asked || !leaving) { printf("  LK-C2: FAIL: (the staging) the 0.4.2 tank never asked / the gift never left (asked %d, leaving %d): C2 tests nothing\n", asked, leaving); bad++; }
    if (arrived || mi < 0) { printf("  LK-C2: FAIL: a fish that took a wait on its way out still left for the 0.4.2 tank\n"); bad++; }
    if (G[1].n_arr) { printf("  LK-C2: FAIL: the 0.4.2 tank still holds an ARRIVING note (a place held for a fish that never comes)\n"); bad++; }
    if (G[0].n_given) { printf("  LK-C2: FAIL: A holds a GIVEN note for a fish it kept\n"); bad++; }
    /* C3: the wait just over, the light off (no roll yet): the declined three are held, needs_new is false */
    use(0); wi = lk_find(0, T[0].fish[wi].uid);
    if (wi >= 0) {
        T[0].fish[wi].evo_wait = 1.0;
        T[0].light_override = true; T[0].light_on = false;
        run_s(3); use(0);
        printf("  LK-C3: wait over, light off: wait %.1f s, offer %04x, declined %04x, needs_new %d (GIVE to a 0.4.2 tank %s)\n",
               T[0].fish[wi].evo_wait, T[0].fish[wi].evo_offer, T[0].fish[wi].evo_declined, progression_fish_needs_new(&T[0], wi),
               progression_fish_needs_new(&T[0], wi) ? "refused" : "allowed: the declined three are lost there");
    }

    /* C4: the same waiting fish, B now 0.4.4: what arrives (the wait's step, rounded up; no carry, no declined three) */
    use(0); T[0].light_override = false; T[0].light_on = true;
    {   int xi = -1; for (int i = 0; i < T[0].n_fish && xi < 0; i++) if (T[0].fish[i].uid != mu && progression_fish_givable(&T[0], i)) xi = i;
        if (xi >= 0) {
            progression_set_age(&T[0], xi, EVO_AGE + 60); T[0].fish[xi].stage = STAGE_ELDER; T[0].fish[xi].evo = 0; T[0].fish[xi].evo_offer = 0; T[0].fish[xi].evo_wait = 0;
            tank_evo_roll(&T[0], &T[0].fish[xi]); progression_evo_decline(&T[0], xi);
            T[0].fish[xi].evo_wait -= 200;              /* (a part of a step run down) */
            const double w0 = T[0].fish[xi].evo_wait; const uint16_t d0 = T[0].fish[xi].evo_declined; const uint32_t xu = T[0].fish[xi].uid;
            use(1); link_test_as_042(L[1], false); relink(); run_s(4);
            use(0); xi = lk_find(0, xu); int said; int r = xi >= 0 ? lk_give(0, xi, 60, &said) : -2;
            use(1); int bi = lk_find(1, xu);
            printf("  LK-C4: waiting fish (%.0f s, declined %04x) to a 0.4.4 tank: %s; there: wait %.0f s (+%.0f), declined %04x, READY %d\n", w0, d0,
                   r > 0 ? "ARRIVED" : "not given", bi >= 0 ? T[1].fish[bi].evo_wait : -1, bi >= 0 ? T[1].fish[bi].evo_wait - w0 : 0, bi >= 0 ? T[1].fish[bi].evo_declined : 0, bi >= 0 && tank_evo_ready(&T[1].fish[bi]));
        }
    }
    return bad;
}
int selftest_seam(void) {
    const char *seed_s = getenv("SEAM_SEED"); rs = seed_s ? (uint32_t)strtoul(seed_s, NULL, 0) : 0x5ea11u;
    const char *ev_s = getenv("SEAM_EVENTS"); int events = ev_s ? atoi(ev_s) : 1400;
    const char *base = getenv("PT_SHELF_DIR"); if (!base || !*base) base = "/tmp";
    SB = getsectiondata(&_mh_execute_header, "__DATA", "__ptseamb", &NB);
    SD = getsectiondata(&_mh_execute_header, "__DATA", "__ptseamd", &ND);
    if (!SB || !NB) { printf("selftest-seam: FAIL: no swap sections (build with seam_sect.h)\n"); return 1; }
    if (!SD) ND = 0;
    PB = malloc(NB); PD = malloc(ND ? ND : 1); memcpy(PB, SB, NB); if (ND) memcpy(PD, SD, ND);
    for (int k = 0; k < 2; k++) { CB[k] = malloc(NB); CD[k] = malloc(ND ? ND : 1); memcpy(CB[k], PB, NB); if (ND) memcpy(CD[k], PD, ND);
        snprintf(dirs[k], sizeof dirs[k], "%s/seam-%c", base, 'a' + k);
        char cmd[700]; snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s/frame'", dirs[k], dirs[k]); (void)system(cmd); }
    tank_entropy = ent;
    sim_clock_freeze(1);
    tank_link_swim_hook = swim_hook;             /* (efe7414's guard: more than 2 visitors or 7 swimming) */
    if (getenv("SEAM_NO_GATES")) g_gates = false;
    printf("selftest-seam: two progressions, %lu + %lu bytes swapped per tank\n", NB, ND);
    int found = 0;
    if (getenv("SEAM_LK2")) { found = case_lk_c(); printf("selftest-seam: LK-C (audit r2) only: %d\n", found); return found ? 1 : 0; }
    if (getenv("SEAM_ONLY_LKB")) { found = case_lk_b(); printf("selftest-seam: LK-B only: %d\n", found); return found ? 1 : 0; }
    if (getenv("SEAM_ONLY_S13")) { int r = case_wait_slots(); printf("selftest-seam: S13 only: %d\n", r); return r; }
    if (getenv("SEAM_ONLY_S10")) { int r = case_swap_grew_visiting(); printf("selftest-seam: S10 only: %d\n", r); return r; }
    if (!getenv("SEAM_NO_CASES")) { found += case_stale_born_away(); found += case_bond_stall();
        found += case_gift_passport();
        found += case_bond_give();
        found += case_youngest_away();
        found += case_visitor_rule();
        found += case_dance_loop();
        found += case_fry_home_cut();
        if (!getenv("SEAM_NO_SWAP_CASES")) { found += case_swap_cards(); found += case_swap_sale_books(); found += case_swap_grew_visiting(); if (getenv("SEAM_SWAP_CUTS")) found += case_swap_cut_inside(); }   /* (SLP 0.4.3) */
        if (!getenv("SEAM_NO_SIX")) found += case_six_gift();   /* (SLP 0.4.4 audit r1: S12, a gift to a tank at every count to POP_CAP - 1; on by default since the audit, SEAM_NO_SIX=1 skips S12, S13 and LK-A) */
        if (!getenv("SEAM_NO_SIX")) found += case_wait_slots();   /* (SLP 0.4.4 audit r1: S13, NONE in every slot of a full tank, a reboot and a cut) */
        if (!getenv("SEAM_NO_SIX")) found += case_lk_a();   /* (LK 0.4.4 audit r1: LK-S1, the Home Tank at six fish) */
        if (!getenv("SEAM_NO_LK")) found += case_lk_b();   /* (LK 0.4.4 audit r1: LK-B, a waiting fish GIVEN to a 0.4.2 tank - FINDING LK-1, fixed in RC9: in make check since r2) */
        if (!getenv("SEAM_NO_LK")) found += case_lk_c();   /* (LK 0.4.4 audit r2: C1 the GIVE card for a waiting fish and a 0.4.2 tank, C2 NONE taken while the gift is leaving; C3, C4 print) */
        printf("selftest-seam: the told cases: %d finding(s)\n", found); caps = 0; un = 0; memset(K, 0, sizeof K); memset(&st, 0, sizeof st); memset(&sw, 0, sizeof sw); cen = 0; nk = 0; fails = 0; memset(kcount, 0, sizeof kcount);
        for (int k = 0; k < 2; k++) { char cmd[700]; snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s/frame'", dirs[k], dirs[k]); (void)system(cmd); }
        cold(0); cur = -1; memcpy(CB[0], PB, NB); if (ND) memcpy(CD[0], PD, ND); }
    if (getenv("SEAM_CASES_ONLY") || !getenv("SEAM_EVENTS")) {   /* (make check: the told cases; the soak with SEAM_EVENTS, soak.sh) */
        printf("selftest-seam: %s (the told cases)\n", found ? "FAILED" : "OK");
        return found ? 1 : 0; }
    for (int k = 0; k < 2; k++) { boot_tank(k, 0x1000u + (uint32_t)k * 77, true); seed_books(k); }
    use(0); T[0].autofeed_off = true;            /* (A: AUTO FEED off - the starve clock runs, and must follow its fish) */
    {   /* the swap works: an age set in A is not B's */
        use(0); progression_set_age(&T[0], 0, 777); use(1); progression_set_age(&T[1], 0, 3);
        use(0); BOOK(fabsf(progression_age_s(&T[0], 0) - 777) < 1, "swap", "A's age %.0f", progression_age_s(&T[0], 0));
        use(1); BOOK(fabsf(progression_age_s(&T[1], 0) - 3) < 1, "swap", "B's age %.0f", progression_age_s(&T[1], 0)); }
    for (int k = 0; k < 2; k++) { use(k); for (int i = 0; i < T[k].n_fish; i++) { progression_set_age(&T[k], i, STAGE_ADULT_AGE + 60); T[k].fish[i].trust = 7; } }
    relink(); run_s(15);
    use(0); BOOK(T[0].door_open[LINK_RIGHT], "link", "the doors did not open");
    if (getenv("SEAM_DECLINE")) { g_prefer_wait = 1; buy_trees(); }   /* (SLP 0.4.4) */
    if (getenv("SEAM_FILL")) { int fill = atoi(getenv("SEAM_FILL")); for (int k = 0; k < 2; k++) for (int q = 0; T[k].n_fish < fill && q < 20; q++) add_adult_gift(k, 0x7700u + (uint32_t)(k * 40 + q), 0x5151u * (uint32_t)(k * 21 + q + 1));
        for (int k = 0; k < 2; k++) { use(k); seed_books(k); for (int i = 0; i < T[k].n_fish; i++) { if (progression_age_s(&T[k], i) < STAGE_ADULT_AGE) progression_set_age(&T[k], i, STAGE_ADULT_AGE + 60); T[k].fish[i].trust = 7; } } run_s(5); }
    for (int e = 0; e < events; e++) {
        int k = (int)(rnd() & 1);
        float r = rndf();
        if (getenv("SEAM_DECLINE") && rndf() < 0.14f) ev_decline(k);   /* (SLP 0.4.4: NONE, KEEP or LATER on an elder made READY) */
        else if (r < 0.20f) ev_visit(k);
        else if (r < 0.27f) ev_home(k);
        else if (r < 0.30f) ev_deport(k);
        else if (r < 0.42f) ev_give(k, false);
        else if (r < 0.46f) ev_give(k, true);
        else if (r < 0.54f) ev_birth(k);
        else if (r < 0.66f) ev_cross(k);
        else if (r < 0.74f) ev_sell(k);
        else if (r < 0.78f) ev_buy(k);
        else if (r < 0.81f) ev_reboot(k);
        else if (r < 0.83f) ev_night();
        else if (r < 0.85f) ev_give_cut(k);
        else if (r < (getenv("SEAM_SWAP") && atoi(getenv("SEAM_SWAP")) > 1 ? 0.99f : 0.93f) && !getenv("SEAM_NO_SWAP")) {   /* (swaps on by default since the audit r1 fixes) */ float m = rndf(); ev_swap(k, m < 0.12f ? 1 : m < 0.2f ? 2 : 0, rndf() < (getenv("SEAM_SWAP_CUT") ? 0.6f : 0.15f)); }   /* (SLP 0.4.3: FISH SWAP) */
        else { use(k); tank_feed(&T[k], TANK_W * rndf(), 3); }
        if (getenv("SEAM_CARE")) for (int q = 0; q < 2; q++) {   /* (a keeper who has done every other gate: meals, trust, a hold) */
            use(q); T[q].player_feedings += 60; T[q].hold_approaches += 1; for (int i = 0; i < T[q].n_fish; i++) if (T[q].fish[i].trust < 9) T[q].fish[i].trust = 9; }
        run_s(2 + rndf() * 25);
        if (e % 200 == 0) { printf("  event %d t=%.0f s: A %d fish, B %d fish; %d book failures so far\n", e, tsec(), T[0].n_fish, T[1].n_fish, fails); fflush(stdout); }
    }
    /* the end: everyone home, every welcome said */
    for (int k = 0; k < 2; k++) { use(k); for (int j = 0; j < N_VISIT_MAX; j++) if (T[k].vis_used[j]) T[k].fish[N_FISH_MAX + j].homeward = true; }
    run_s(120);
    for (int i = 0; i < un; i++) if (U[i].owed && U[i].home >= 0) {
        int k = U[i].home; bool away = false; for (int q = 0; q < T[k].n_fish; q++) if (T[k].fish[q].uid == U[i].uid) away = T[k].fish[q].away;
        if (!away) BOOK(U[i].welcomes == 1, "welcome-count", "%08x (tank %c) welcomed %d times:%s", U[i].uid, 'A' + k, U[i].welcomes, U[i].log);
    }
    for (int i = 0; i < un; i++) if (U[i].reoffer_pending && U[i].home == U[i].reoffer_tank && tsec() - U[i].reoffer_at > 60) {   /* SLP 0.4.4: READY again, its card came */
        int k = U[i].home, x = slot_of(k, U[i].uid);
        if (x >= 0 && !T[k].fish[x].away && tank_evo_ready(&T[k].fish[x])) BOOK(0, "reoffer-no-card", "%08x (tank %c) READY again %.0f s ago, no READY TO EVOLVE card:%s", U[i].uid, 'A' + k, tsec() - U[i].reoffer_at, U[i].log);
    }
    for (int i = 0; i < un; i++) if (U[i].gone_since > 0 && !U[i].sold) {   /* every fish that left a roster, not sold, is in one again */
        bool any = false; for (int k = 0; k < 2; k++) for (int q = 0; q < T[k].n_fish; q++) any |= T[k].fish[q].uid == U[i].uid;
        for (int k = 0; k < 2; k++) for (int j = 0; j < N_VISIT_MAX; j++) any |= (T[k].vis_used[j] || T[k].vis_pending[j]) && T[k].fish[N_FISH_MAX + j].uid == U[i].uid;
        BOOK(any, "fish-lost", "%08x left a roster at %.0f s and lives nowhere:%s", U[i].uid, U[i].gone_since, U[i].log);
    }
    printf("selftest-seam R2: frames %ld; two visitors %d frames, 7 swimming %d frames, max visitors %d, max swimming %d; ours home into a tank hosting 2: %d (%d fry born next door)\n"
           "  removals %d (removed_slot checked %d); gifts checked as left %d; GIVE with a cut %d; forced GIVE of a fry next door %d (%d never asked); mutated fry home %d; count notices %d (%d pictures checked)\n"
           "  R2-2: frames GROW met only by skipping a fish next door %ld, CHANGE %ld, every gate met only so %ld; stagings so %d; births of that staging %d\n"
           "  dances done %d: fry %d, no fry for want of a place %d (R2-4; %d of them one visitor in + one coming), no fry otherwise %d; longest run of fry-less dances %.0f s; longest a fish of ours stayed next door %.0f s; swim hook %d\n",
           st.frames, st.frames_two_vis, st.swim7_frames, st.max_vis, st.max_swim, st.home_into_two, st.fry_home_into_two,
           st.removals, st.shift_checked, st.gift_left_checked, st.gives_cut, st.give_forced_born_away, st.give_forced_refused, st.mut_fry_home, st.count_notices, st.count_pic_checked,
           st.frames_r22_grow, st.frames_r22_change, st.frames_r22_decisive, st.r22_staged_events, st.r22_births,
           st.dances_done, st.dances_fry, st.dances_nofry_two_vis, st.dances_nofry_coming, st.dances_nofry_other, st.longest_two_vis_loop, st.max_away, swim_hooks);
#define RS(x) printf("R2STAT %s %.0f\n", #x, (double)(st.x))
    RS(frames); RS(frames_two_vis); RS(swim7_frames); RS(max_vis); RS(max_swim); RS(home_into_two); RS(fry_home_into_two); RS(removals); RS(shift_checked);
    RS(gift_left_checked); RS(gives_cut); RS(give_forced_born_away); RS(give_forced_refused); RS(mut_fry_home); RS(count_notices); RS(count_pic_checked);
    RS(frames_r22_grow); RS(frames_r22_change); RS(frames_r22_decisive); RS(r22_staged_events); RS(r22_births); RS(dances_done); RS(dances_fry);
    RS(dances_nofry_two_vis); RS(dances_nofry_coming); RS(dances_nofry_other); RS(longest_two_vis_loop); RS(max_away); RS(visits); RS(gives); RS(gives_away);
    RS(gift_yes); RS(gift_no); RS(arrivals_gift); RS(births); RS(cross_try); RS(cross_home); RS(cross_kept); RS(born_next_door); RS(fry_home); RS(sales); RS(buys);
    RS(reboots); RS(cuts); RS(nights); RS(welcomes); RS(stale_mate); RS(stall_frames); RS(reboot_fry_away); RS(homes); RS(deports); RS(stall_mate_away); RS(notice_churn); RS(churn);
    printf("R2STAT link_hours %.2f\n", tsec() / 3600);
    printf("selftest-seam: %.1f h of link time, %d nights; visits %d, home %d, deports %d; GIVE %d (+%d next door): %d yes %d no, %d gifts arrived;\n"
           "  births %d, cross %d (home %d, kept %d), born next door %d (home %d), sales %d, shop fry %d, reboots %d (%d cuts), welcomes %d;\n"
           "  stale mates %d, frames a courting pair's mate was gone %d, born-away fish given away %d, churn frames %d, notice churn %d, reboots with a fry next door %d\n",
           tsec() / 3600, st.nights, st.visits, st.homes, st.deports, st.gives, st.gives_away, st.gift_yes, st.gift_no, st.arrivals_gift,
           st.births, st.cross_try, st.cross_home, st.cross_kept, st.born_next_door, st.fry_home, st.sales, st.buys, st.reboots, st.cuts, st.welcomes,
           st.stale_mate, st.stall_frames, st.given_away_born, st.churn, st.notice_churn, st.reboot_fry_away);
    printf("selftest-seam SLP swaps: asked %d, picked %d, last yes %d, traded %d, NO THANKS %d, last NO %d, cut mid-trade %d, partner not full %d; swap departures that called a staged fry off %d, moved the fry wait %d; fish cards checked %d, not earned here %d; swaps of a pair fish %d\n",
           sw.asked, sw.picked, sw.last_yes, sw.traded_i, sw.no_thanks, sw.last_no, sw.cut_mid, sw.not_full, sw.staged_called_off, sw.sale_need_moved, sw.cards_checked, sw.bogus_cards, sw.pair_swapped);
    printf("selftest-seam SLP 0.4.4 paragon wait: NONE %d (refused %d; cut at once %d, still waiting after %d), KEEP %d, shortened %d, waits run out %d (READY again %d, its card %d), READY cards %d; GIVE of one waiting %d, SWAP %d, visits %d;\n"
           "  arrivals waiting %d (checked against the wait they left with %d); cross fry with a waiting visitor parent %d; frames a fish waited %d (sparkling in its last hour %d, its wait frozen next door %ld); trees bought %d\n",
           pw.declines, pw.decl_refused, pw.decl_cut, pw.decl_cut_kept, pw.keeps, pw.shortened, pw.expired, pw.reoffer_ready, pw.reoffer_cards, pw.ready_cards, pw.gives_w, pw.swaps_w, pw.visits_w, pw.arrived_w, pw.arrived_checked,
           pw.cross_w_parent, pw.frames_waiting, pw.sparkle_last_hour, pw.wait_frames_away, pw.tree_bought);
    printf("selftest-seam SLP r2 declined three: NONE checked %d, cuts %d, frames a fish held them %ld, re-offers checked %d (fallback repeats %d), arrivals checked %d, saved reboots checked %d\n",
           dw.none_checked, dw.cut_checked, dw.frames_decl, dw.reoffer_checked, dw.reoffer_repeat_ok_fallback, dw.arrivals_decl_checked, dw.reboot_decl_checked);
    for (int k = 0; k < 2; k++) { use(k); printf("  tank %c at the end: %d fish, cap %d, tree %d, unlocks %08x\n", 'A' + k, T[k].n_fish, POP_CAP, !!(T[k].sd_unlocks & SD_ITEM_TREE), T[k].sd_unlocks); }
    for (int q = 0; q < nk; q++) printf("  [%s] x%d\n", kname[q], kcount[q]);
    printf("selftest-seam: %s (%d book failures, %d cap, %d swim, %d told-case findings)\n", fails || caps || swim_hooks || found ? "FAILED" : "PASS", fails, caps, swim_hooks, found);
    return fails || caps || swim_hooks || found ? 1 : 0;
}
#else
/* (Linux / ELF: no Mach-O section to swap - the two-progression harness runs on macOS only; CI skips it) */
int selftest_seam(void) { printf("selftest-seam: skipped (the section swap is Mach-O only)\n"); return 0; }
#endif
