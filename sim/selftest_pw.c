#define _DEFAULT_SOURCE
/* selftest_pw.c - --selftest-pw (0.4.3 audit round 1, reviewer PW: power, time and OTA). NOT a release test yet: a harness.
 *   A  THE OCTOPUS'S NEXT FIND across boots: a tank slept often (each sleep past the grace is a deep sleep = a boot on the
 *      boards) against one never slept; the crab beside it as the control (its wait is saved: cr_find_wait 1936)
 *   B  a coin held up at a deep sleep: the crab's is due again at the wake (its rule), the octopus's?
 *   C  THE PARAGON's KEEP, then the power cut before the next save (progression_evo_keep only marks dirty)
 *   D  THE FISH LAB: the unlock and a pour, the power cut at every write: paid and the fish, or neither
 *   E  THE OCTOPUS bought / THE CASTLE upgraded: the power cut at every write
 *   F  the sparkle hour and the roll across a night (sleep counts at a quarter): ready at the first lit tick
 *   N  DECLINED (0.4.4): NONE saved at once, the cut at every write; its wait across restarts and a deep sleep
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "tank.h"
#include "advisor.h"
#include "progression.h"
#include "render.h"
#include "octopus.h"
#include "shelf.h"
#include "notice.h"
#include "setup.h"
#include "swap.h"
#include "link.h"
#include "tank_link.h"
#include "passport.h"

const char *sim_shelf_dir(void);
goal_t advisor_rules(const tank_t *t, int fish_idx, bool request);
void sim_clock_shift(int64_t s);
int shelf_port_sim_cut(int writes);
int64_t clock_port_now_unix(void);

static tank_t T;
static char s_dir[700];
static int s_boots, fails;
#define PW_FAIL(...) do { printf("FAIL: pw: "); printf(__VA_ARGS__); printf("\n"); fails++; } while (0)
enum { I_CASTLE = 2, I_CRAB = 10, I_OCTO = 11 };

static void board(const char *name) {
    char p[800], cmd[1700];
    snprintf(s_dir, sizeof s_dir, "%s/pw-%s-%dx%d", sim_shelf_dir(), name, TANK_W, TANK_H);
    snprintf(cmd, sizeof cmd, "rm -rf '%s' && mkdir -p '%s/frame'", s_dir, s_dir); (void)system(cmd);
    snprintf(p, sizeof p, "%s/tank.sav", s_dir); setenv("POCKET_TANK_SAVE", p, 1);
    snprintf(p, sizeof p, "%s/storage.bin", s_dir); setenv("POCKET_TANK_STORAGE", p, 1);
    snprintf(p, sizeof p, "%s/frame", s_dir); setenv("POCKET_TANK_FRAME", p, 1);
}
static void boot(void) {                              /* main.c's order: the shelf, the tank, a swap's carry, the cards */
    if (setup_active()) setup_cancel(&T);
    shelf_boot(clock_port_now_unix());
    memset(&T, 0, sizeof T);
    tank_init(&T, 5 + (getenv("PW_SEED") ? (uint32_t)atoi(getenv("PW_SEED")) * 7919u : 0) + 104729u * ++s_boots);
    progression_set_jelly(false);
    progression_boot(&T);
    progression_shelf_settle(&T);
    progression_swap_carry(&T);
    notice_sync(&T);
}
/* awake for `secs`, the keeper about (handled), the light on; every coin taken the moment it is up. dt 0.1 s */
static void awake(float secs, int *oc_coins, int *cr_coins) {
    const float dt = 0.1f;
    for (float s = 0; s < secs; s += dt) {
        progression_tick(&T, dt);
        tank_tick(&T, dt, advisor_rules); tank_handled(&T);
        if (octopus_find_left() > 0 && tank_octopus_collect(&T)) (*oc_coins)++;
        if (T.cr_find > 0) { tank_crab_tap(&T, T.cr_x); (*cr_coins)++; }
    }
}
static void deep_sleep(int64_t secs) { progression_save(&T); sim_clock_shift(secs); boot(); }   /* the save, RAM gone, the boot lives the span */

static void case_a(void) {
    int pat[2][2] = { { 0, 0 }, { 0, 0 } };
    for (int p = 0; p < 2; p++) {
        board(p ? "a-often" : "a-never");
        boot(); progression_setup_done(&T); T.sd_balance = 100000;
        progression_buy(&T, I_CASTLE); progression_buy(&T, I_CRAB); progression_buy(&T, I_OCTO);
        T.light_override = true; T.light_on = true;
        for (int i = 0; i < T.n_fish; i++) T.fish[i].hunger = 2;
        int oc = 0, cr = 0;
        awake(2 * 3600.0f, &oc, &cr);                  /* the first finds (45..90 min) */
        int oc0 = oc, cr0 = cr;
        /* 24 h by the wall clock: never slept; or 40 min awake, 40 min asleep (18 times) */
        if (!p) awake(24 * 3600.0f, &oc, &cr);
        else for (int k = 0; k < 18; k++) { awake(40 * 60.0f, &oc, &cr); deep_sleep(40 * 60); T.light_override = true; T.light_on = true; for (int i = 0; i < T.n_fish; i++) T.fish[i].hunger = 2; }
        pat[p][0] = oc - oc0; pat[p][1] = cr - cr0;
        printf("pw A: %s: in the 24 h after the first finds - octopus %d coins, crab %d (finds so far %u / %u, paid %u / %u)\n",
               p ? "40 min awake / 40 min asleep" : "never slept", oc - oc0, cr - cr0, T.oc_found, T.cr_found, T.oc_found_paid, T.cr_found_paid);
    }
    if (pat[1][0] * 2 < pat[0][0] && pat[1][1] * 2 >= pat[0][1])
        PW_FAIL("A: the octopus slept often found %d in 24 h (fewer than half) (never slept: %d); the crab slept often %d (never slept %d) - its next find's wait is not saved, every boot starts a fresh one", pat[1][0], pat[0][0], pat[1][1], pat[0][1]);
}
static void case_b(void) {
    board("b");
    boot(); progression_setup_done(&T); T.sd_balance = 100000;
    progression_buy(&T, I_CASTLE); progression_buy(&T, I_CRAB); progression_buy(&T, I_OCTO);
    T.light_override = true; T.light_on = true;
    for (int i = 0; i < T.n_fish; i++) T.fish[i].hunger = 2;
    const float dt = 0.1f; int got = 0;
    for (float s = 0; s < 6 * 3600.0f; s += dt) {   /* until each holds a coin up at the same time... or one, then the other */
        progression_tick(&T, dt); tank_tick(&T, dt, advisor_rules); tank_handled(&T);
        if (octopus_find_left() > 0) got |= 1;
        if (T.cr_find > 0) got |= 2;
        if ((got & 1) && !(octopus_find_left() > 0)) got &= ~1;
        if ((got & 2) && !(T.cr_find > 0)) got &= ~2;
        if (got == 1 && s > 5 * 3600.0f) break;
        if (got & 1) break;
    }
    const int oc_up = octopus_find_left() > 0, cr_up = T.cr_find > 0;
    printf("pw B: (octopus in %d live %d, crab in %d, found %u/%u, clock %.0f)\n", tank_crit_in(&T, SD_ITEM_OCTOPUS), tank_octopus_live(&T), tank_crit_in(&T, SD_ITEM_CRAB), T.oc_found, T.cr_found, T.clock);
    deep_sleep(60);                                     /* a minute's deep sleep (past the grace): a boot */
    T.light_override = true; T.light_on = true;
    tank_tick(&T, 0.1f, advisor_rules);
    const float ow = octopus_find_wait();
    printf("pw B: a coin up at the sleep (octopus %d, crab %d): after a minute's deep sleep the octopus's next find is %.0f s off, the crab's %.0f s\n",
           oc_up, cr_up, (double)ow, (double)T.cr_find_cool);
    if (oc_up && ow > 600) PW_FAIL("B: the octopus held a coin up at the sleep; after the boot its next find is %.0f s off (the crab's rule: due again at once)", (double)ow);
}
static void case_c(void) {
    board("c");
    boot(); progression_setup_done(&T);
    T.light_override = true; T.light_on = true;
    for (int i = 0; i < T.n_fish; i++) T.fish[i].hunger = 2;
    progression_set_age(&T, 0, EVO_AGE + 5);
    progression_tick(&T, 1.0f); tank_tick(&T, 0.04f, advisor_rules);
    if (!tank_evo_ready(&T.fish[0])) { PW_FAIL("C: no ready fish to test (stage %d)", T.fish[0].stage); return; }
    notice_sync(&T);                                    /* (the elder card and the READY card said: adopted, as a keeper who saw them) */
    for (int k = 0; k < 2000; k++) { progression_tick(&T, 0.04f); tank_tick(&T, 0.04f, advisor_rules); notice_tick(&T, 0.04f, false); }
    progression_save(&T);                               /* the three on the flash (the heartbeat) */
    const uint32_t uid = T.fish[0].uid;
    for (int k = 0; k < 200; k++) { progression_tick(&T, 0.04f); tank_tick(&T, 0.04f, advisor_rules); }   /* 8 s: nothing saves */
    extern int g_sim_tank_saves; const int sv0 = g_sim_tank_saves;
    if (!progression_evo_keep(&T, 0, 1)) { PW_FAIL("C: KEEP refused"); return; }
    const int part = T.fish[0].evo;
    printf("pw C: ready before KEEP was on the flash; saves from the pre-KEEP save to KEEP: %d\n", g_sim_tank_saves - sv0);
    for (int k = 0; k < 250; k++) { int s0 = g_sim_tank_saves; progression_tick(&T, 0.04f); if (g_sim_tank_saves != s0) printf("pw C: a save at tick %d after KEEP (notice up %d)\n", k, notice_current() ? notice_current()->kind : -1); tank_tick(&T, 0.04f, advisor_rules); notice_tick(&T, 0.04f, false); }   /* 10 s: IS NOW A PARAGON up */
    printf("pw C: saves between KEEP and the cut: %d\n", g_sim_tank_saves - sv0);
    sim_clock_shift(15); boot();                         /* the cable pulled 10 s after KEEP (no save since) */
    int i = -1; for (int j = 0; j < T.n_fish; j++) if (T.fish[j].uid == uid) i = j;
    printf("pw C: KEEP (part %d), 10 s later the power cut: after the boot the fish has part %d, ready again %d\n", part, i >= 0 ? T.fish[i].evo : -1, i >= 0 && tank_evo_ready(&T.fish[i]));
    if (i < 0 || T.fish[i].evo != part) PW_FAIL("C: the kept part (%d) is gone after a power cut 10 s after KEEP (fish has %d, offered the three again: %d) - KEEP is not saved at once as a rename, a sale, a shelve are",
                                                part, i >= 0 ? T.fish[i].evo : -1, i >= 0 && tank_evo_ready(&T.fish[i]));
}
static int fish_live(void) { return T.n_fish; }
static void case_d(void) {
    /* the unlock */
    int n_ok = 0, n_none = 0, n_bad = 0;
    for (int cut = 0; cut < 12; cut++) {
        board("d-buy"); boot(); progression_setup_done(&T); T.sd_balance = 2000; progression_save(&T);
        const int32_t b0 = T.sd_balance;
        shelf_port_sim_cut(cut);
        bool did = progression_lab_buy(&T);
        const int left = shelf_port_sim_cut(-1);
        boot();
        const bool owned = progression_lab_owned(&T);
        if (owned && T.sd_balance == b0 - SD_PRICE_LAB) n_ok++; else if (!owned && T.sd_balance == b0) n_none++; else { n_bad++; PW_FAIL("D: LAB buy cut at write %d: owned %d, balance %d (was %d)", cut, owned, (int)T.sd_balance, (int)b0); }
        if (left > 0 && did) break;
    }
    printf("pw D: LAB unlock cut at every write: %d whole, %d nothing, %d split\n", n_ok, n_none, n_bad);
    n_ok = n_none = n_bad = 0;
    for (int cut = 0; cut < 12; cut++) {
        board("d-pour"); boot(); progression_setup_done(&T); T.sd_balance = 3000; progression_lab_buy(&T); progression_save(&T);
        const int32_t b0 = T.sd_balance; const int n0 = fish_live();
        fish_t r = T.fish[0]; r.name[0] = 0; memcpy(r.name, "LABBY", 6); r.body[0] = 200; r.body[1] = 90;
        shelf_port_sim_cut(cut);
        int slot = progression_lab_pour(&T, &r);
        const int left = shelf_port_sim_cut(-1);
        boot();
        int lab = 0; for (int i = 0; i < T.n_fish; i++) lab += progression_from_lab(&T, i);
        if (fish_live() == n0 + 1 && lab == 1 && T.sd_balance == b0 - SD_PRICE_LAB_FRY) n_ok++;
        else if (fish_live() == n0 && !lab && T.sd_balance == b0) n_none++;
        else { n_bad++; PW_FAIL("D: pour cut at write %d: fish %d (was %d), lab fish %d, balance %d (was %d)", cut, fish_live(), n0, lab, (int)T.sd_balance, (int)b0); }
        if (left > 0 && slot >= 0) break;
    }
    printf("pw D: LAB pour cut at every write: %d whole, %d nothing, %d split\n", n_ok, n_none, n_bad);
}
static void case_e(void) {
    int n_ok = 0, n_none = 0, n_bad = 0;
    for (int cut = 0; cut < 12; cut++) {
        board("e-oc"); boot(); progression_setup_done(&T); T.sd_balance = 1000; progression_save(&T);
        const int32_t b0 = T.sd_balance;
        shelf_port_sim_cut(cut);
        bool did = progression_buy(&T, I_OCTO);
        const int left = shelf_port_sim_cut(-1);
        boot();
        const bool own = (T.sd_unlocks & SD_ITEM_OCTOPUS) != 0;
        if (own && T.sd_balance == b0 - SD_PRICE_OCTOPUS) n_ok++; else if (!own && T.sd_balance == b0) n_none++;
        else { n_bad++; PW_FAIL("E: octopus buy cut at write %d: owned %d balance %d (was %d)", cut, own, (int)T.sd_balance, (int)b0); }
        if (left > 0 && did) break;
    }
    printf("pw E: octopus buy cut at every write: %d whole, %d nothing, %d split\n", n_ok, n_none, n_bad);
    n_ok = n_none = n_bad = 0;
    for (int cut = 0; cut < 12; cut++) {
        board("e-castle"); boot(); progression_setup_done(&T); T.sd_balance = 1000; progression_buy(&T, I_CASTLE); progression_save(&T);
        const int32_t b0 = T.sd_balance; const int st0 = T.castle_stage;
        shelf_port_sim_cut(cut);
        bool did = progression_buy(&T, I_CASTLE);
        const int left = shelf_port_sim_cut(-1);
        boot();
        if (T.castle_stage == st0 + 1 && T.sd_balance == b0 - SD_PRICE_CASTLE_2) n_ok++; else if (T.castle_stage == st0 && T.sd_balance == b0) n_none++;
        else { n_bad++; PW_FAIL("E: castle upgrade cut at write %d: stage %d (was %d) balance %d (was %d)", cut, T.castle_stage, st0, (int)T.sd_balance, (int)b0); }
        if (left > 0 && did) break;
    }
    printf("pw E: castle upgrade cut at every write: %d whole, %d nothing, %d split\n", n_ok, n_none, n_bad);
}
static void case_f(void) {
    board("f");
    boot(); progression_setup_done(&T);
    T.light_override = true; T.light_on = true;
    for (int i = 0; i < T.n_fish; i++) T.fish[i].hunger = 2;
    progression_set_age(&T, 0, EVO_AGE - 1800);          /* half an hour before: sparkling */
    progression_tick(&T, 1.0f); tank_tick(&T, 0.04f, advisor_rules);
    const int sp0 = progression_evo_sparkle(&T, 0);
    const uint32_t uid = T.fish[0].uid;
    deep_sleep(8 * 3600);                                /* a night: 2 h of age at a quarter */
    T.light_override = true; T.light_on = true;
    int i = -1; for (int j = 0; j < T.n_fish; j++) if (T.fish[j].uid == uid) i = j;
    if (i < 0) { PW_FAIL("F: the fish is gone"); return; }
    const float hung = T.fish[i].hunger;
    const int ready_dark = tank_evo_ready(&T.fish[i]);
    T.fish[i].hunger = 2;
    progression_tick(&T, 0.04f); tank_tick(&T, 0.04f, advisor_rules);
    printf("pw F: sparkling %d before a night; at the morning boot ready %d (hunger %.1f), after one lit fed tick ready %d, sparkle %d\n",
           sp0, ready_dark, (double)hung, tank_evo_ready(&T.fish[i]), progression_evo_sparkle(&T, i));
    if (!sp0 || !tank_evo_ready(&T.fish[i])) PW_FAIL("F: the night did not bring it to its roll (sparkle %d, ready %d)", sp0, tank_evo_ready(&T.fish[i]));
}

/* ===================== audit r2 (0.4.3), reviewer PW: the fixes' new writes, the swap's awake-only day ===================== */
static swap_book_t PB;                                /* this tank's swap book, on the "flash" (its own blob file beside the save) */
#define PEER 0xB0B0B0B1u
static int slot_of(uint32_t u) { for (int i = 0; i < T.n_fish; i++) if (T.fish[i].uid == u) return i; return -1; }
static int n_notes(void) { int n = 0; for (int k = 0; k < SWAP_NOTES; k++) n += PB.notes[k].st != SWN_NONE; return n; }
static swap_note_t *note1(void) { for (int k = 0; k < SWAP_NOTES; k++) if (PB.notes[k].st) return &PB.notes[k]; return NULL; }
static void attach_book(void) { memset(&PB, 0, sizeof PB); PB.persist = true; PB.peer_edge = -1; swap_attach(&T, &PB); }
static passport_t foreign(uint32_t uid, const char *name) {      /* a fish of the tank next door: one of ours, re-badged */
    passport_t p; passport_from_fish(&p, &T.fish[1], PEER, progression_age_s(&T, 1));
    p.uid = uid; p.home_tank = PEER; snprintf(p.name, sizeof p.name, "%s", name);
    return p;
}
static void rx(int kind, uint32_t sid, uint32_t uid, const passport_t *pp) {
    link_ev_t e; memset(&e, 0, sizeof e);
    e.type = LEV_SWAP; e.peer = PEER; e.reason = (uint8_t)kind; e.nonce = sid; e.uid = uid;
    if (pp) { e.pp = *pp; e.ms_left = 1; }
    tank_link_event(&T, NULL, &e);
}
static void fresh_tank(const char *name) {
    board(name); attach_book(); boot(); progression_setup_done(&T);
    while (T.n_fish < 5) { tank_make_fish(&T, T.n_fish, T.n_fish % 4, 0.5f, 0.5f, STAGE_ADULT); T.n_fish++; }
    tank_ensure_ids(&T);
    for (int i = 0; i < T.n_fish; i++) { progression_set_age(&T, i, STAGE_ADULT_AGE + 600); T.fish[i].stage = STAGE_ADULT; T.fish[i].ms_bits |= MS_REACHED_JUV | MS_REACHED_ADULT; }
    T.sd_balance = 777; progression_save(&T);
}
/* the I side's hard-case note, as swap_tick's COMMIT writes it: the note (COMMITTED) on the flash, a out (its save), applied */
static uint32_t stage_commit(int ia, uint32_t b_uid, int cut, int *left) {
    passport_t a; passport_from_fish(&a, &T.fish[ia], T.uid, progression_age_s(&T, ia));
    swap_note_t m; memset(&m, 0, sizeof m);
    m.st = SWN_COMMITTED; m.role = SWAP_ROLE_I; m.sid = 4242; m.peer = PEER; m.tank = T.uid; m.out = a; m.in = foreign(b_uid, "theirs");
    if (cut >= 0) shelf_port_sim_cut(cut);
    PB.notes[0] = m;
    if (!swap_save(&PB)) memset(&PB.notes[0], 0, sizeof PB.notes[0]);
    else { progression_swap_out(&T, ia); if (!progression_dirty()) { PB.notes[0].applied = 1; swap_save(&PB); } }
    if (cut >= 0) *left = shelf_port_sim_cut(-1);
    return a.uid;
}
typedef struct { const char *name; float awake_min; int sessions; } pat_t;
/* G: the hard case's day (swap.c:313-319): awake minutes only, the count saved every 10 - how many days a's place is held */
static void case_g(void) {
    static const pat_t P[] = { { "awake all day", 1440, 1 }, { "awake 8 h a day, one sitting", 480, 1 }, { "pendant: 1 h a day, one sitting", 60, 1 },
                               { "4 x 15 min a day", 15, 4 }, { "6 x 9 min a day", 9, 6 }, { "12 x 5 min a day", 5, 12 } };
    for (unsigned p = 0; p < sizeof P / sizeof P[0]; p++) {
        fresh_tank("g");
        const uint32_t b = 0x77770001u; int left;
        const uint32_t a = stage_commit(0, b, -1, &left);
        if (!note1() || !note1()->applied || slot_of(a) >= 0) { PW_FAIL("G: staging (note %d)", n_notes()); continue; }
        double awake_s = 0; int day = 0, home_day = -1;
        for (day = 1; day <= 60 && home_day < 0; day++) {
            for (int s = 0; s < P[p].sessions && home_day < 0; s++) {
                const double secs = P[p].awake_min * 60.0;
                for (double x = 0; x < secs; x += 0.25) { T.clock += 0.25; tank_link_tick(&T, NULL); if (slot_of(a) >= 0) { home_day = day; break; } }
                awake_s += secs;
                if (home_day < 0 && P[p].sessions * P[p].awake_min < 1440) deep_sleep((int64_t)((1440 - P[p].sessions * P[p].awake_min) * 60 / P[p].sessions));   /* (past the grace: a boot) */
            }
        }
        const swap_note_t *n = note1();
        printf("pw G: %-34s a home on day %d (%.1f h awake in all); note left %d, its count %u min, a's place held %d days\n", P[p].name, home_day,
               awake_s / 3600.0, n_notes(), n ? n->wait_s / 60 : 0, home_day < 0 ? 60 : home_day);
        if (home_day < 0) PW_FAIL("G: %s: a never came home in 60 days (count %u of %d min) - decision 1's 'after a day apart' never comes", P[p].name, n ? n->wait_s / 60 : 0, SWAP_WAIT_S / 60);
    }
}
/* the outcome of one cut, on this tank alone: whole one way or the other, or split */
static int fish_count(uint32_t u) { int c = 0; for (int i = 0; i < T.n_fish; i++) c += T.fish[i].uid == u; return c; }
static const char *H_KIND[4] = { "R applies a COMMIT (DONE, b out, a in)", "I commits (COMMITTED, a out)", "I receives on DONE (RECEIVING, b in, the note goes)", "I brings a back on ABORT (BACK, a in, the note goes)" };
static int h_judge(int kind, uint32_t a, uint32_t b, char *why, size_t wn) {   /* 1 whole-yes, 0 whole-no, -1 split */
    const swap_note_t *n = note1(); const int st = n ? n->st : 0, ap = n ? n->applied : 0;
    const int ca = fish_count(a), cb = fish_count(b), held = progression_fish_held(&T);
    snprintf(why, wn, "note %d applied %d, a here %d, b here %d, fish %d, held %d, balance %d", st, ap, ca, cb, T.n_fish, held, (int)T.sd_balance);
    if (ca > 1 || cb > 1 || held > POP_CAP || T.sd_balance != 777) return -1;
    switch (kind) {
    case 0: if (st == SWN_DONE && ap && !cb && ca && T.n_fish == 5) return 1; if (!st && cb && !ca && T.n_fish == 5) return 0; return -1;
    case 1: if (st == SWN_COMMITTED && ap && !ca && T.n_fish == 4 && held == 5) return 1; if (!st && ca && T.n_fish == 5) return 0; return -1;
    case 2: if (!st && cb && !ca && T.n_fish == 5) return 1; if (st == SWN_COMMITTED && ap && !cb && !ca && T.n_fish == 4 && held == 5) return 0; return -1;
    case 3: if (!st && ca && !cb && T.n_fish == 5) return 1; if (st == SWN_COMMITTED && ap && !cb && !ca && T.n_fish == 4 && held == 5) return 0; return -1;
    }
    return -1;
}
/* H: the power cut at every write of each note step (and then at every write of the boot that repairs it) */
static void case_h(void) {
    for (int kind = 0; kind < 4; kind++) {
        int whole = 0, none = 0, split = 0, runs = 0;
        for (int cut = 0; cut < 20; cut++) {
            int boot_writes = -1, step_left = 0;
            for (int bc = -1; bc < 12; bc++) {
                fresh_tank("h");
                const uint32_t bu = 0x77770002u; uint32_t a = 0, b = 0; int left = 0;
                if (kind == 0) {                                  /* R: its b = fish 2; their a comes in */
                    b = T.fish[2].uid; a = 0x77770003u;
                    passport_t ap = foreign(a, "visitor"), bp; passport_from_fish(&bp, &T.fish[2], T.uid, progression_age_s(&T, 2));
                    PB.in.st = SI_GOING; PB.in.sid = 99; PB.in.from = PEER; PB.in.a = ap; PB.in.b = bp; PB.in.t0 = 0;
                    shelf_port_sim_cut(cut); rx(SWK_COMMIT, 99, b, &ap); left = shelf_port_sim_cut(-1);
                } else if (kind == 1) {
                    b = bu; a = stage_commit(0, b, cut, &left);
                } else {
                    b = bu; a = stage_commit(0, b, -1, &left);
                    if (!note1() || !note1()->applied) { PW_FAIL("H: staging %d", kind); break; }
                    passport_t bp = note1()->in;
                    shelf_port_sim_cut(cut); rx(kind == 2 ? SWK_DONE : SWK_ABORT, 4242, kind == 2 ? b : 0, kind == 2 ? &bp : NULL); left = shelf_port_sim_cut(-1);
                }
                /* the power cut here: RAM gone; the boot repairs what the note says (itself cut at its write bc, then a clean boot) */
                step_left = left;
                if (bc >= 0) { shelf_port_sim_cut(bc); boot(); boot_writes = shelf_port_sim_cut(-1); }
                boot();
                char why[200]; const int r = h_judge(kind, a, b, why, sizeof why); runs++;
                if (r == 1) whole++; else if (r == 0) none++;
                else { split++; PW_FAIL("H: %s, cut at write %d, boot cut at %d: split - %s", H_KIND[kind], cut, bc, why); }
                if (bc >= 0 && boot_writes > 0) break;           /* (the boot had fewer writes than bc: every boot cut seen) */
            }
            if (step_left > 0) break;                             /* (the step had fewer writes than cut: every cut seen) */
        }
        printf("pw H: %-52s cut at every write (x every boot write): %d runs - %d done, %d not done (whole), %d split\n", H_KIND[kind], runs, whole, none, split);
    }
}
/* K: KEEP (progression_evo_keep saves at once, SV-3): the cut at every write - kept, or READY with the same three */
static void case_k(void) {
    int ok = 0, again = 0, bad = 0;
    for (int cut = 0; cut < 6; cut++) {
        board("k"); attach_book(); boot(); progression_setup_done(&T);
        T.light_override = true; T.light_on = true;
        for (int i = 0; i < T.n_fish; i++) T.fish[i].hunger = 2;
        progression_set_age(&T, 0, EVO_AGE + 5);
        progression_tick(&T, 1.0f); tank_tick(&T, 0.04f, advisor_rules);
        if (!tank_evo_ready(&T.fish[0])) { PW_FAIL("K: no ready fish"); return; }
        progression_save(&T);
        const uint32_t u = T.fish[0].uid; const uint16_t off = T.fish[0].evo_offer & 0x7fff;
        shelf_port_sim_cut(cut);
        const bool did = progression_evo_keep(&T, 0, 1); const int part = T.fish[0].evo;
        const int left = shelf_port_sim_cut(-1);
        boot();
        const int i = slot_of(u);
        if (i >= 0 && T.fish[i].evo == part && part) ok++;
        else if (i >= 0 && !T.fish[i].evo && tank_evo_ready(&T.fish[i]) && (T.fish[i].evo_offer & 0x7fff) == off) again++;
        else { bad++; PW_FAIL("K: KEEP cut at write %d: fish %d evo %d ready %d offer %04x (was %04x)", cut, i, i >= 0 ? T.fish[i].evo : -1, i >= 0 && tank_evo_ready(&T.fish[i]), i >= 0 ? T.fish[i].evo_offer : 0, off); }
        if (left > 0 && did) break;
    }
    printf("pw K: KEEP cut at every write: %d kept, %d READY again with the same three, %d split\n", ok, again, bad);
}
/* N (0.4.4, DECLINED): NONE + HOLD saves at once, as KEEP does: the power cut at every write - waiting (a wait in 4..72 h, no
   offer, not READY), or READY with the same three. Never a split (offer gone, no wait), never a second draw at the boot. Then the
   wait across boots: awake time counts and is kept (to its 5-minute step, never shorter), a deep sleep leaves it, the restart
   draws nothing; at its end the fish is offered again, fresh */
static void case_n(void) {
    int waiting = 0, again = 0, bad = 0;
    for (int cut = 0; cut < 6; cut++) {
        board("n"); attach_book(); boot(); progression_setup_done(&T);
        T.light_override = true; T.light_on = true;
        for (int i = 0; i < T.n_fish; i++) T.fish[i].hunger = 2;
        progression_set_age(&T, 0, EVO_AGE + 5);
        progression_tick(&T, 1.0f); tank_tick(&T, 0.04f, advisor_rules);
        if (!tank_evo_ready(&T.fish[0])) { PW_FAIL("N: no ready fish"); return; }
        T.fish[0].evo_offer |= EVO_SHOWN; progression_save(&T);
        const uint32_t u = T.fish[0].uid; const uint16_t off = T.fish[0].evo_offer;
        shelf_port_sim_cut(cut);
        const bool did = progression_evo_decline(&T, 0); const double w = T.fish[0].evo_wait;
        const int left = shelf_port_sim_cut(-1);
        if (!did || w < EVO_DECLINE_MIN_S || w > EVO_DECLINE_MAX_S) { PW_FAIL("N: decline %d drew %.0f s", did, w); return; }
        boot();
        const int i = slot_of(u);
        const fish_t *f = i >= 0 ? &T.fish[i] : NULL;
        if (f && !f->evo && !tank_evo_ready(f) && !f->evo_offer && f->evo_wait >= w && f->evo_wait < w + EVO_WAIT_STEP_S) waiting++;
        else if (f && !f->evo && tank_evo_ready(f) && f->evo_offer == off && f->evo_wait == 0) again++;
        else { bad++; PW_FAIL("N: NONE cut at write %d: fish %d evo %d ready %d offer %04x (was %04x) wait %.0f (drew %.0f)", cut, i, f ? f->evo : -1,
                              f && tank_evo_ready(f), f ? f->evo_offer : 0, off, f ? f->evo_wait : -1, w); }
        if (left > 0 && did) break;
    }
    printf("pw N: NONE cut at every write: %d waiting, %d READY again with the same three, %d split\n", waiting, again, bad);
    if (!waiting || !again) PW_FAIL("N: the cuts never reached both sides (waiting %d, READY %d)", waiting, again);
    /* across boots */
    board("n2"); attach_book(); boot(); progression_setup_done(&T);
    T.light_override = true; T.light_on = true;
    for (int i = 0; i < T.n_fish; i++) T.fish[i].hunger = 2;
    progression_set_age(&T, 0, EVO_AGE + 5); progression_tick(&T, 1.0f);
    if (!progression_evo_decline(&T, 0)) { PW_FAIL("N2: decline refused"); return; }
    const uint32_t u = T.fish[0].uid;
    T.fish[0].evo_wait = 3 * 3600 + 100;                   /* (staged: 3 h 100 s left) */
    for (int k = 0; k < 3600; k++) { for (int i = 0; i < T.n_fish; i++) T.fish[i].hunger = 2; progression_tick(&T, 1.0f); }   /* an awake hour */
    progression_save(&T); boot();
    int i = slot_of(u); double w = i >= 0 ? T.fish[i].evo_wait : -1;
    printf("pw N2: 3 h 100 s left, an awake hour, a restart: %.3f s left (want 7300, at most one carry unit more: DW-1)\n", w);
    if (w < 7300 || w >= 7300 + EVO_WAIT_CARRY_S) PW_FAIL("N2: after an awake hour and a restart the wait is %.3f s, want 7300 .. %.3f", w, 7300 + EVO_WAIT_CARRY_S);
    const double w1 = w;
    progression_slept(&T, 10 * 3600.0f);                   /* a night of deep sleep: not awake time */
    progression_save(&T); boot(); i = slot_of(u); w = i >= 0 ? T.fish[i].evo_wait : -1;
    printf("pw N2: ten hours asleep, a boot: %.3f s left (want %.3f: unchanged)\n", w, w1);
    if (w != w1) PW_FAIL("N2: sleep or the second restart moved the wait: %.3f s left, want %.3f", w, w1);
    if (i < 0 || progression_evo_sparkle(&T, i) || tank_evo_ready(&T.fish[i])) PW_FAIL("N2: two hours out it sparkles (%d) or is READY", i >= 0 && progression_evo_sparkle(&T, i));
    T.light_override = true; T.light_on = true;
    int spk_at = -1, ready_at = -1;
    const int at = (int)ceil(w1);
    for (int k = 0; k < 7600 && ready_at < 0; k++) {
        for (int j = 0; j < T.n_fish; j++) T.fish[j].hunger = 2;
        progression_tick(&T, 1.0f);
        if (spk_at < 0 && progression_evo_sparkle(&T, i)) spk_at = k;
        if (tank_evo_ready(&T.fish[i])) ready_at = k;
    }
    printf("pw N2: awake again: sparkles from second %d (want %d: its last hour), offered at second %d (want %d)\n", spk_at, at - 3600, ready_at, at);
    if (spk_at < at - 3602 || spk_at > at - 3598) PW_FAIL("N2: the sparkle came at %d s, want %d (the last awake hour)", spk_at, at - 3600);
    if (ready_at < at - 2 || ready_at > at + 2) PW_FAIL("N2: offered again at %d s, want %d", ready_at, at);
}
/* W (0.4.4 audit r1 DW-1, DW-2, DW-3, DW-5, SB-1; from the audit's V2 case W and PE part B): the paragonfix-044 fixes, on real saves
   and boots. W1: a declined fish's wait across short awake glances, each ended by a power-off (save, 30 min, boot) or a restart:
   the wait runs down by the awake time, never faster, and loses at most EVO_WAIT_CARRY_S a boot (before: every stretch under
   5 min was lost - 60 glances of 240 s left a 4 h wait at 4 h). W2: the re-offer leaves out the three just declined, across a
   power-off; twice in a row; given away and back while waiting. W3: tank_make_fish leaves no wait. W4: FIRST HOLD-APPROACH saved */
static void w_fed(void) { for (int i = 0; i < T.n_fish; i++) T.fish[i].hunger = 2; }
static void w_awake(int secs) { for (int k = 0; k < secs; k++) { w_fed(); progression_tick(&T, 1.0f); } }
static void w_lit(void) { T.light_override = true; T.light_on = true; }
static void w_new(const char *nm) { board(nm); attach_book(); boot(); progression_setup_done(&T); w_lit(); w_fed(); }
static bool w_ready0(void) {               /* fish 0 READY, its spin seen */
    progression_set_age(&T, 0, EVO_AGE + 5); T.fish[0].evo = 0; T.fish[0].evo_wait = 0; T.fish[0].evo_offer = 0; T.fish[0].evo_declined = 0;
    w_awake(1); T.fish[0].evo_offer |= EVO_SHOWN; return tank_evo_ready(&T.fish[0]);
}
#define SAVE_HEAD_FISH_PW 6   /* (progression.c SAVE_HEAD_FISH: the save's head rows; past them the big screens' fish tail) */
/* tank_evo_roll as rel-0.4.4 had it (08961f2f), for W6 */
static bool w6_offered(uint16_t o, int p) { return evo_offer_at(o, 0) == p || evo_offer_at(o, 1) == p || evo_offer_at(o, 2) == p; }
static void w6_old_roll(tank_t *t, fish_t *f) {
    for (int k = 0; k < 3; k++) {
        if (evo_offer_at(f->evo_offer, k)) continue;
        int total = 0;
        for (int p = 1; p < EVO_N; p++) if (!w6_offered(f->evo_offer, p)) total += tank_evo_weight(f, p);
        if (total <= 0) return;
        float r = tank_randf(t, 0, (float)total - 0.001f); int pick = 0;
        for (int p = 1; p < EVO_N && !pick; p++) { if (w6_offered(f->evo_offer, p)) continue; r -= tank_evo_weight(f, p); if (r < 0) pick = p; }
        if (!pick) for (int p = EVO_N - 1; p >= 1 && !pick; p--) if (!w6_offered(f->evo_offer, p)) pick = p;
        f->evo_offer |= (uint16_t)(pick << (5 * k));
    }
}
static int w_shared(uint16_t a, uint16_t b) { int n = 0; for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) n += evo_offer_at(a, k) && evo_offer_at(a, k) == evo_offer_at(b, j); return n; }
static void case_w(void) {
    /* W1 */
    const int Ls[] = { 60, 240, 299, 300, 599 };
    for (unsigned q = 0; q < sizeof Ls / sizeof Ls[0]; q++) for (int mode = 0; mode < 2; mode++) {
        w_new("w1"); if (!w_ready0() || !progression_evo_decline(&T, 0)) { PW_FAIL("W1: staging"); return; }
        const uint32_t u = T.fish[0].uid; const double W = 4 * 3600;
        T.fish[0].evo_wait = W; progression_save(&T); boot(); w_lit();
        int i = slot_of(u); double awake = 0; int sess = 0, ready_at = -1; bool bad = false;
        const int need = (int)ceil(W / Ls[q]), most = (int)ceil(W / (Ls[q] - EVO_WAIT_CARRY_S)) + 1;   /* (each boot may add one carry unit) */
        for (sess = 1; sess <= most + 3 && ready_at < 0 && !bad; sess++) {
            w_awake(Ls[q]); awake += Ls[q];
            i = slot_of(u); if (i < 0) { PW_FAIL("W1: the fish is gone"); return; }
            if (tank_evo_ready(&T.fish[i])) { ready_at = sess; break; }
            if (mode) deep_sleep(1800); else { progression_save(&T); boot(); }
            w_lit(); i = slot_of(u);
            const double left = T.fish[i].evo_wait, lo = W - awake, hi = lo + sess * EVO_WAIT_CARRY_S;
            if (left < lo - 1 || left > hi + 1) { PW_FAIL("W1 %s %d s: after %d boots (%.0f s awake) %.1f s left, want %.1f .. %.1f", mode ? "power-off" : "restart", Ls[q], sess, awake, left, lo, hi); bad = true; }
        }
        printf("pw W1: 4 h wait, %3d s glances, each then a %s: READY after %d glances (%.2f h awake; at best %d, at most %d)\n", Ls[q], mode ? "power-off" : "restart  ", ready_at, awake / 3600, need, most);
        if (ready_at < need || ready_at > most) PW_FAIL("W1: %d s glances with a %s between: READY after %d (want %d..%d)", Ls[q], mode ? "power-off" : "restart", ready_at, need, most);
    }
    {   /* W1b: restarts with nothing awake between never shorten it (nor lengthen it) */
        w_new("w1b"); w_ready0(); progression_evo_decline(&T, 0);
        const uint32_t u = T.fish[0].uid; T.fish[0].evo_wait = 5 * 3600 + 123.4; progression_save(&T); boot();
        const double w0 = T.fish[slot_of(u)].evo_wait;
        for (int k = 0; k < 50; k++) { progression_save(&T); boot(); }
        const double w = T.fish[slot_of(u)].evo_wait;
        printf("pw W1b: 5 h 123.4 s saved: read back %.4f s, after 50 more restarts %.4f s\n", w0, w);
        if (w0 < 5 * 3600 + 123.4 || w0 >= 5 * 3600 + 123.4 + EVO_WAIT_CARRY_S || w != w0) PW_FAIL("W1b: restarts moved the wait: %.4f then %.4f", w0, w);
    }
    /* W2: the re-offer after NONE, across a power-off */
    {   w_new("w2"); fish_t *f = &T.fish[0]; const uint32_t u = f->uid; int shared = 0, n = 0, bad = 0;
        for (int k = 0; k < 120; k++) {
            int i = slot_of(u); f = &T.fish[i];
            if (!tank_evo_ready(f)) { if (!w_ready0()) { PW_FAIL("W2: staging %d", k); return; } i = slot_of(u); f = &T.fish[i]; }
            f->evo_offer |= EVO_SHOWN;
            const uint16_t was = f->evo_offer & 0x7fff;
            if (!progression_evo_decline(&T, i)) { PW_FAIL("W2: decline refused"); return; }
            T.fish[i].evo_wait = 400 + k % 7 * 37; deep_sleep(1800); w_lit();
            i = slot_of(u); f = &T.fish[i];
            if ((f->evo_declined & 0x7fff) != was && tank_evo_trio_code(f->evo_declined) != tank_evo_trio_code(was)) { PW_FAIL("W2: the declined three %04x came back from the boot as %04x", was, f->evo_declined); bad++; }
            w_awake(800); i = slot_of(u); f = &T.fish[i];
            if (!tank_evo_ready(f)) { PW_FAIL("W2: not offered again (wait %.0f)", f->evo_wait); return; }
            const int s = w_shared(was, f->evo_offer); shared += s > 0; n++;
            if (s) { PW_FAIL("W2: a re-offer %04x repeats %d of the three declined %04x", f->evo_offer & 0x7fff, s, was); if (++bad > 5) break; }
            if (f->evo_declined) PW_FAIL("W2: the declined three were kept after the re-offer (%04x)", f->evo_declined);
        }
        printf("pw W2: %d declines, each across a power-off: %d re-offers repeated a declined part (before the fix: about half)\n", n, shared);
    }
    /* W2b: twice in a row - the third three leave out the second three */
    {   w_new("w2b"); int rep = 0;
        for (int k = 0; k < 60; k++) {
            w_ready0(); fish_t *f = &T.fish[0];
            progression_evo_decline(&T, 0); f->evo_wait = 1; w_awake(2);
            const uint16_t second = f->evo_offer & 0x7fff; f->evo_offer |= EVO_SHOWN;
            if (!progression_evo_decline(&T, 0)) { PW_FAIL("W2b: the second NONE refused"); return; }
            f->evo_wait = 1; w_awake(2);
            if (!tank_evo_ready(f)) { PW_FAIL("W2b: not offered a third time"); return; }
            rep += w_shared(second, f->evo_offer) > 0;
        }
        printf("pw W2b: 60 fish declining twice: %d third offers repeated a part of the second three\n", rep);
        if (rep) PW_FAIL("W2b: %d third offers repeated the second three", rep);
    }
    /* W2c: the last place, with two places taken and three declined (14 parts left of 19 - fewer than three can never be left, so
       tank_evo_roll's second pass, the declined allowed again, is not reachable here): never a declined part, always all three */
    {   w_new("w2c"); fish_t g = T.fish[0]; g.stage = STAGE_ELDER; g.evo = 0; g.evo_wait = 0; int outs = 0, stuck = 0, seen = 0;
        for (int k = 0; k < 400; k++) {
            g.evo_declined = (uint16_t)(1 | 2 << 5 | 3 << 10); g.evo_offer = (uint16_t)(4 | 5 << 5);
            tank_evo_roll(&T, &g);
            const int p = evo_offer_at(g.evo_offer, 2); outs += p <= 3; stuck += !tank_evo_ready(&g); seen |= 1 << p;
            if (tank_evo_ready(&g) && g.evo_declined) PW_FAIL("W2c: the declined three kept after the roll");
        }
        int kinds = 0; for (int p = 6; p < EVO_N; p++) kinds += !!(seen & 1 << p);
        printf("pw W2c: last place with 1,2,3 declined and 4,5 taken: drew a declined part %d of 400, stuck %d; %d of the 14 others seen\n", outs, stuck, kinds);
        if (outs || stuck || kinds < 12) PW_FAIL("W2c: declined drawn %d, stuck %d, others seen %d", outs, stuck, kinds);
        for (int c = 1; c <= 969; c++) if (tank_evo_trio_code(tank_evo_trio_three(c)) != c) { PW_FAIL("W2c: the three's code %d does not round-trip", c); break; }
        if (tank_evo_trio_code(0) || tank_evo_trio_code((uint16_t)(1 | 1 << 5 | 2 << 10)) || tank_evo_trio_three(0) || tank_evo_trio_three(970)) PW_FAIL("W2c: the code of none / a part twice / past 969");
    }
    /* SLP r2 (audit 0.4.4 round 2): the TRAVEL BOWL (MY TANKS, one board) moves a waiting fish - the declined three and the carry,
       kept by a save and a power-off (W2, W5), come through the bowl's record? Measured with SLP_BOWL=1; judged with AUDIT044_FINDINGS=1
       (FINDING SLP-R2-1, red until the move record carries evo_spare: make audit044-findings) */
    if (getenv("SLP_BOWL") || getenv("AUDIT044_FINDINGS")) {
        int trips = 0, kept_decl = 0, repeats = 0, carry_lost = 0;
        for (int k = 0; k < 40; k++) {
            w_new(k & 1 ? "wb1" : "wb0");
            while (T.n_fish < 3) { progression_force_arrival(&T); w_awake(2); progression_newborn_done(&T); }
            w_ready0(); fish_t *f = &T.fish[0]; const uint32_t u = f->uid;
            if (!progression_evo_decline(&T, 0)) { PW_FAIL("BOWL: decline refused"); return; }
            const uint16_t was = f->evo_declined; f->evo_wait = 2 * 3600 + 123.4;   /* (a wait off its 5-min step: the save's carry has work) */
            progression_save(&T); boot(); int i = slot_of(u); const double wsave = i >= 0 ? T.fish[i].evo_wait : -1;   /* the save's way */
            int why = progression_move_out(&T, i);
            if (why != BOWL_OK) { printf("pw BOWL: move out refused (%d)\n", why); continue; }
            why = progression_bowl_let_in(&T);
            if (why != BOWL_OK) { printf("pw BOWL: let in refused (%d)\n", why); continue; }
            i = slot_of(u); if (i < 0) { PW_FAIL("BOWL: the fish is gone"); return; }
            trips++; kept_decl += tank_evo_trio_code(T.fish[i].evo_declined) == tank_evo_trio_code(was);
            carry_lost += T.fish[i].evo_wait > wsave + 0.5;
            if (k == 0) printf("pw BOWL: waiting %.1f s (a save and a boot: %.1f s), through the bowl: %.1f s; declined %04x -> %04x\n", 2 * 3600 + 123.4, wsave, T.fish[i].evo_wait, was, T.fish[i].evo_declined);
            T.fish[i].evo_wait = 1; w_awake(3);
            if (tank_evo_ready(&T.fish[i])) repeats += w_shared(was, T.fish[i].evo_offer) > 0;
        }
        printf("pw BOWL: %d trips through the bowl while waiting: declined three kept %d, wait longer than the save's %d, re-offers repeating a declined part %d\n", trips, kept_decl, carry_lost, repeats);
        if (trips && kept_decl < trips && getenv("AUDIT044_FINDINGS")) PW_FAIL("BOWL: FINDING SLP-R2-1: the bowl dropped the declined three on %d of %d trips (%d re-offers repeated one); a save keeps them", trips - kept_decl, trips, repeats);
    }
    /* W2d: given away while waiting (to a 0.4.4 tank, its v5 passport) and back: the wait is kept (at most one step more, never
       less); the passport has no room for the declined three, so that re-offer is a plain roll (reported, not a FAIL) */
    {   w_new("w2d"); w_ready0(); fish_t *f = &T.fish[0];
        progression_evo_decline(&T, 0); f->evo_wait = 40 * 3600 + 7;
        if (!progression_fish_needs_new(&T, 0)) PW_FAIL("W2d (DW-3): a waiting fish is not kept from a tank older than 0.4.3");
        passport_t pp, qq; uint8_t buf[200];
        passport_from_fish(&pp, f, T.uid, progression_age_s(&T, 0)); const int n = passport_write(&pp, buf, sizeof buf);
        if (!passport_read(&qq, buf, n)) { PW_FAIL("W2d: passport"); return; }
        w_new("w2d2"); const int s = progression_gift_adopt(&T, &qq);
        if (s < 0) { PW_FAIL("W2d: gift_adopt refused"); return; }
        const double w = T.fish[s].evo_wait;
        printf("pw W2d: given away 40 h 7 s into its wait, back: %.0f s left, declined three %04x (none on a passport)\n", w, T.fish[s].evo_declined);
        if (w < 40 * 3600 + 7 || w > 40 * 3600 + 7 + EVO_WAIT_STEP_S) PW_FAIL("W2d: the wait came back as %.0f s", w);
        T.fish[s].evo_wait = 1; w_awake(3);
        if (!tank_evo_ready(&T.fish[s])) PW_FAIL("W2d: not offered again after its wait");
    }
    /* W5: every slot the save has (the big screens: 7..11 in the fish tail) - a waiting fish's carry and declined three come back */
    {   w_new("w5"); while (T.n_fish < POP_CAP && tank_add_fish(&T, 0, 1) >= 0) {} tank_ensure_ids(&T); w_fed();
        uint32_t uid[N_FISH_MAX]; uint16_t dec[N_FISH_MAX]; double wt[N_FISH_MAX]; const int n = T.n_fish;
        for (int i = 0; i < n; i++) {
            fish_t *f = &T.fish[i]; progression_set_age(&T, i, EVO_AGE + 5); f->stage = STAGE_ELDER; f->evo = 0;
            f->evo_offer = (uint16_t)((1 + i) | (2 + i) << 5 | (3 + i) << 10 | EVO_SHOWN);
            if (!progression_evo_decline(&T, i)) { PW_FAIL("W5: slot %d decline refused", i); return; }
            f->evo_wait = 3600 + 61.3 * i; uid[i] = f->uid; dec[i] = f->evo_declined; wt[i] = f->evo_wait;
        }
        deep_sleep(1800); int ok = 0;
        for (int k = 0; k < n; k++) {
            const int i = slot_of(uid[k]); const fish_t *f = i >= 0 ? &T.fish[i] : NULL;
            if (f && f->evo_wait >= wt[k] && f->evo_wait < wt[k] + EVO_WAIT_CARRY_S && f->evo_declined == dec[k]) ok++;
            else PW_FAIL("W5: fish %d of %d came back with wait %.2f (saved %.2f) declined %04x (was %04x)", k, n, f ? f->evo_wait : -1, wt[k], f ? f->evo_declined : 0, dec[k]);
        }
        printf("pw W5: %d fish (slots 0..%d) waiting, a power-off: %d came back with their wait and their declined three\n", n, n - 1, ok);
#ifdef TANK_P4
        if (n <= SAVE_HEAD_FISH_PW) PW_FAIL("W5: only %d fish - the big screens' fish tail (slots 6..) not reached", n);
#endif
    }
    /* W6: a tank where no fish declines rolls exactly as rel-0.4.4 did - the same three, the same draws from the tank's stream
       (w6_old_roll: tank_evo_roll as it was before paragonfix-044) */
    {   w_new("w6"); fish_t a = T.fish[0], b; a.stage = STAGE_ELDER; a.evo = 0; a.evo_wait = 0; a.evo_declined = 0; int diff = 0;
        for (int k = 0; k < 4000; k++) {
            a.evo_offer = k % 3 == 0 ? 0 : (uint16_t)(1 + k % 19) | (k % 3 == 2 ? (uint16_t)((1 + (k / 3) % 19) << 5) : 0);
            if (evo_offer_at(a.evo_offer, 0) && evo_offer_at(a.evo_offer, 0) == evo_offer_at(a.evo_offer, 1)) a.evo_offer &= 31;
            a.bold0 = (float)(k % 10) / 10; a.sociable0 = (float)(k % 7) / 7; b = a;
            const uint32_t r0 = T.rng; tank_evo_roll(&T, &a); const uint32_t r1 = T.rng;
            T.rng = r0; w6_old_roll(&T, &b);
            if (a.evo_offer != b.evo_offer || T.rng != r1) { if (diff++ < 3) PW_FAIL("W6: roll %d: %04x (stream %08x) vs before %04x (%08x)", k, a.evo_offer, r1, b.evo_offer, T.rng); }
        }
        printf("pw W6: 4000 rolls with nothing declined: %d differ from rel-0.4.4's roll (offer or the tank's stream)\n", diff);
    }
    /* W7 (a guard, SB-1's neighbor): FIRST MEAL FROM YOU, a restart 40 s later with the meal pay's wait full - it is saved by the
       feeding's own save (it passed before paragonfix-044 too: tank.c's meal line needs no ms_new) */
    {   w_new("w7"); const float dt = 1.0f / 30;
        for (int i = 0; i < T.n_fish; i++) { T.fish[i].ms_bits &= ~MS_FIRST_MEAL_FROM_YOU; T.fish[i].ms_seen &= ~MS_FIRST_MEAL_FROM_YOU; T.fish[i].meal_pay_wait = 600; T.fish[i].hunger = 8; }
        progression_save(&T); notice_sync(&T);
        bool got = false; float s = 0;
        for (int f = 0; s < 120 && !got; f++) {
            if (f % 300 == 0) tank_feed(&T, T.fish[0].x, 6);
            tank_tick(&T, dt, advisor_rules); progression_tick(&T, dt); notice_tick(&T, dt, false); if (notice_current()) notice_dismiss(); s += dt;
            for (int i = 0; i < T.n_fish; i++) got |= !!(T.fish[i].ms_bits & MS_FIRST_MEAL_FROM_YOU);
        }
        if (!got) PW_FAIL("W7: staging: no meal from the keeper in 120 s");
        else {
            for (float a = 0; a < 40; a += dt) { tank_tick(&T, dt, advisor_rules); progression_tick(&T, dt); notice_tick(&T, dt, false); if (notice_current()) notice_dismiss(); }
            int had = 0; for (int i = 0; i < T.n_fish; i++) had += !!(T.fish[i].ms_bits & MS_FIRST_MEAL_FROM_YOU);
            boot();
            int has = 0; for (int i = 0; i < T.n_fish; i++) has += !!(T.fish[i].ms_bits & MS_FIRST_MEAL_FROM_YOU);
            printf("pw W7: FIRST MEAL FROM YOU earned at %.1f s: %d fish had it, %d after a restart 40 s later\n", s, had, has);
            if (has < had) PW_FAIL("W7: the badge was lost by a restart 40 s after it was earned (%d -> %d)", had, has);
        }
    }
    /* W3 (DW-5): a slot made fresh keeps no wait and no declined three */
    {   w_new("w3"); w_ready0(); progression_evo_decline(&T, 0);
        tank_make_fish(&T, 0, T.fish[0].preset, 0.5f, 0.5f, STAGE_FRY);
        if (T.fish[0].evo_wait || T.fish[0].evo_declined || T.fish[0].evo || T.fish[0].evo_offer)
            PW_FAIL("W3: tank_make_fish left wait %.0f declined %04x", T.fish[0].evo_wait, T.fish[0].evo_declined);
    }
    /* W4 (SB-1): FIRST HOLD-APPROACH earned, a restart before the heartbeat: still there, its card once */
    {   w_new("w4"); int cards = 0; float got_s = -1;
        for (int round = 0; round < 1; round++) {
            for (int i = 0; i < T.n_fish; i++) { T.fish[i].ms_bits &= ~MS_FIRST_HOLD_APPROACH; T.fish[i].ms_seen &= ~MS_FIRST_HOLD_APPROACH; }
            progression_save(&T); notice_sync(&T);
            const float hx = TANK_W / 2, hy = TANK_BOT - 200, dt = 1.0f / 30;
            for (int i = 0; i < T.n_fish; i++) { T.fish[i].x = TANK_FX0 + 30; T.fish[i].y = 120; T.fish[i].trust = 8; T.fish[i].hunger = 3; }
            bool got = false; float s = 0;
            while (s < 120 && !got) {
                tank_touch_hold(&T, hx, hy); tank_tick(&T, dt, advisor_rules); progression_tick(&T, dt); notice_tick(&T, dt, false); s += dt;
                for (int i = 0; i < T.n_fish; i++) got |= !!(T.fish[i].ms_bits & MS_FIRST_HOLD_APPROACH);
            }
            if (!got) { printf("pw W4: not earned in 120 s (staging)\n"); PW_FAIL("W4: staging"); break; }
            got_s = s;
            for (float a = 0; a < 40; a += dt) {                      /* 40 s more: past the 30 s coalesce, far inside the 600 s heartbeat */
                tank_tick(&T, dt, advisor_rules); progression_tick(&T, dt); notice_tick(&T, dt, false);
                const notice_t *nt = notice_current(); if (nt && nt->kind == NOTICE_MILESTONE && nt->bit == MS_FIRST_HOLD_APPROACH) { cards++; notice_dismiss(); } else if (nt) notice_dismiss();
            }
            int had = 0; for (int i = 0; i < T.n_fish; i++) had += !!(T.fish[i].ms_bits & MS_FIRST_HOLD_APPROACH);
            boot();                                                   /* the restart: from the last save */
            int has = 0; for (int i = 0; i < T.n_fish; i++) has += !!(T.fish[i].ms_bits & MS_FIRST_HOLD_APPROACH);
            printf("pw W4: FIRST HOLD-APPROACH earned at %.1f s: %d fish had it, %d after a restart 40 s later (its card said %d time)\n", got_s, had, has, cards);
            if (has < had || !had) PW_FAIL("W4 (SB-1): the badge was lost by a restart 40 s after it was earned (%d -> %d)", had, has);
        }
    }
}
/* V: the first boot after an OTA from an early 0.4.3 dev build: a version 1 blob on the flash (its bytes 18-19 another count) */
static void case_v(void) {
    for (int role = 0; role < 2; role++) {
        fresh_tank("v");
        uint32_t a, b; int left;
        if (!role) { b = 0x77770004u; a = stage_commit(0, b, -1, &left); note1()->wait_s = 0; }   /* I: COMMITTED, applied */
        else {                                                    /* R: DONE on the flash, not applied (the cut came before b went) */
            b = T.fish[2].uid; a = 0x77770005u;
            swap_note_t m; memset(&m, 0, sizeof m); m.st = SWN_DONE; m.role = SWAP_ROLE_R; m.sid = 7; m.peer = PEER; m.tank = T.uid;
            passport_from_fish(&m.out, &T.fish[2], T.uid, progression_age_s(&T, 2)); m.in = foreign(a, "inbound");
            PB.notes[0] = m; swap_save(&PB);
        }
        char p[900]; snprintf(p, sizeof p, "%s/tank.sav.%s", s_dir, SWAP_NVS_KEY);
        FILE *f = fopen(p, "r+b"); uint8_t buf[1300]; size_t n = f ? fread(buf, 1, sizeof buf, f) : 0;
        if (!f || n < 4 + 278 + 5) { PW_FAIL("V: no blob (%zu)", n); if (f) fclose(f); continue; }
        memmove(buf + 4 + 20, buf + 4 + 24, n - (4 + 24)); n -= 4;       /* (the note written as version 3: its head to version 1's 20 bytes) */
        buf[2] = 1; buf[3] = 1; buf[4 + 18] = 0x34; buf[4 + 19] = 0x12;   /* version 1: flag bit 0, its held_min 0x1234 */
        fclose(f); f = fopen(p, "wb"); if (f) { fwrite(buf, 1, n, f); fclose(f); }
        boot();
        const swap_note_t *m = note1();
        char why[200]; const int r = h_judge(role ? 0 : 1, a, b, why, sizeof why);
        printf("pw V: a version 1 blob, %s note: after the boot %s (wait %u)\n", role ? "R DONE (not applied)" : "I COMMITTED", why, m ? m->wait_s : 0);
        if (role && r != 1) PW_FAIL("V: the v1 R note was not finished at the boot: %s", why);
        if (!role && (r != 1 || !m || m->wait_s != 0)) PW_FAIL("V: the v1 I note: %s (wait %u, want 0)", why, m ? m->wait_s : 0);
    }
}

/* Z (round 2, reviewer SV): the evo_spare row follows its fish when the rows shift - a sale from the head, the tail moving up
   into the head on a big screen - and across a power-off after it */
static void case_z(void) {
    w_new("z"); while (T.n_fish < POP_CAP && tank_add_fish(&T, 0, 1) >= 0) {} tank_ensure_ids(&T); w_fed();
    const int n = T.n_fish; uint32_t uid[N_FISH_MAX]; uint16_t dec[N_FISH_MAX]; double wt[N_FISH_MAX];
    for (int i = 0; i < n; i++) {
        fish_t *f = &T.fish[i]; progression_set_age(&T, i, EVO_AGE + 5); f->stage = STAGE_ELDER; f->evo = 0;
        f->evo_offer = (uint16_t)((1 + i) | (2 + i) << 5 | (3 + i) << 10 | EVO_SHOWN);
        if (!progression_evo_decline(&T, i)) { PW_FAIL("Z: slot %d decline refused", i); return; }
        f->evo_wait = 7200 + 97.7 * i; uid[i] = f->uid; dec[i] = f->evo_declined; wt[i] = f->evo_wait;
    }
    progression_save(&T); sim_clock_shift(60); boot();
    for (int round = 0; round < 3; round++) {
        const int victim = round == 0 ? 2 : round == 1 ? 0 : T.n_fish - 1;
        const uint32_t vu = T.fish[victim].uid; T.sd_balance = 1000;
        bool sold = progression_sell_fish(&T, victim);
        if (!sold) { printf("pw Z: round %d: slot %d not sellable (n %d) - removed by fish count only\n", round, victim, T.n_fish); continue; }
        deep_sleep(600);
        int ok = 0, bad = 0;
        for (int k = 0; k < n; k++) {
            if (uid[k] == vu) { uid[k] = 0; continue; }
            if (!uid[k]) continue;
            const int i = slot_of(uid[k]); const fish_t *f = i >= 0 ? &T.fish[i] : NULL;
            if (f && f->evo_wait >= wt[k] - 0.01 && f->evo_wait < wt[k] + EVO_WAIT_STEP_S && f->evo_declined == dec[k]) ok++;
            else { bad++; PW_FAIL("Z: round %d (sold slot %d): fish uid %08x at slot %d: wait %.2f (saved %.2f) declined %04x (was %04x)", round, victim, (unsigned)uid[k], i, f ? f->evo_wait : -1, wt[k], f ? f->evo_declined : 0, dec[k]); }
            if (f) wt[k] = f->evo_wait;
        }
        printf("pw Z: round %d: slot %d sold, %d fish left: %d kept their wait and declined three by uid, %d did not\n", round, victim, T.n_fish, ok, bad);
    }
}
/* Q (0.4.4 audit r2, SBG): a big screen's ten fish, each waiting after NONE (the carry and the declined three in evo_spare, fish 7..10
   in the fish tail), through the backup page's "as a new tank" (tankbackup.js freshIds: every fish ID and story row redrawn), loaded:
   each fish comes back with its wait and its declined three. Needs node and SBG_SITE (the tree's site/src/assets/tankbackup.js) */
static void case_q(void) {
    w_new("q"); while (T.n_fish < POP_CAP && tank_add_fish(&T, 0, 1) >= 0) {} tank_ensure_ids(&T); w_fed();
    const int n = T.n_fish; uint16_t dec[N_FISH_MAX]; double wt[N_FISH_MAX]; uint32_t old[N_FISH_MAX];
    for (int i = 0; i < n; i++) {
        fish_t *f = &T.fish[i]; progression_set_age(&T, i, EVO_AGE + 5); f->stage = STAGE_ELDER; f->evo = 0;
        f->evo_offer = (uint16_t)((1 + i) | (2 + i) << 5 | (3 + i) << 10 | EVO_SHOWN);
        if (!progression_evo_decline(&T, i)) { PW_FAIL("Q: slot %d decline refused", i); return; }
        f->evo_wait = 3600 + 61.3 * i; dec[i] = f->evo_declined; wt[i] = f->evo_wait; old[i] = f->uid;
    }
    progression_save(&T);
    char cmd[2400]; const char *site = getenv("SBG_SITE"); const char *sv = getenv("POCKET_TANK_SAVE");
    if (!site || !sv) { PW_FAIL("Q: SBG_SITE / POCKET_TANK_SAVE"); return; }
    { FILE *sf = fopen(site, "rb");                      /* a tree without the site (the public one ships no site/): nothing to run the page's script from */
      if (!sf) { printf("pw Q: skipped: no %s in this tree\n", site); return; } fclose(sf); }
    snprintf(cmd, sizeof cmd, "node -e \"const fs=require('fs');const B=require('%s');const s=new Uint8Array(fs.readFileSync('%s'));const o=B.freshIds(s);fs.writeFileSync('%s',Buffer.from(o));console.log('pw Q: node freshIds:',s.length,'->',o.length,'bytes')\"", site, sv, sv);
    if (system(cmd) != 0) { PW_FAIL("Q: node"); return; }
    boot(); int ok = 0, same_id = 0;
    if (T.n_fish != n) { PW_FAIL("Q: %d fish came back of %d", T.n_fish, n); return; }
    for (int i = 0; i < n; i++) {
        const fish_t *f = &T.fish[i]; same_id += f->uid == old[i];
        if (f->evo_wait >= wt[i] && f->evo_wait < wt[i] + EVO_WAIT_CARRY_S && f->evo_declined == dec[i]) ok++;
        else PW_FAIL("Q: fish %d (%s) came back with wait %.2f (saved %.2f) declined %04x (was %04x)", i, i < 6 ? "head" : "TAIL", f->evo_wait, wt[i], f->evo_declined, dec[i]);
    }
    printf("pw Q: %d fish waiting, a backup as a new tank, loaded: %d came back with their wait and their declined three; %d kept an old ID\n", n, ok, same_id);
    if (same_id) PW_FAIL("Q: %d fish kept their old IDs", same_id);
}

/* R (0.4.4 audit r2, SBG): N's NONE cut at every write, on the LAST slot of a full tank (a big screen: fish 10, in the fish tail) */
static void case_r(void) {
    int waiting = 0, again = 0, bad = 0, slot = -1;
    for (int cut = 0; cut < 8; cut++) {
        board("r"); attach_book(); boot(); progression_setup_done(&T);
        T.light_override = true; T.light_on = true;
        while (T.n_fish < POP_CAP && tank_add_fish(&T, 0, 1) >= 0) {} tank_ensure_ids(&T);
        for (int i = 0; i < T.n_fish; i++) T.fish[i].hunger = 2;
        slot = T.n_fish - 1; progression_set_age(&T, slot, EVO_AGE + 5); T.fish[slot].stage = STAGE_ELDER;
        progression_tick(&T, 1.0f); tank_tick(&T, 0.04f, advisor_rules);
        if (!tank_evo_ready(&T.fish[slot])) { T.fish[slot].evo_offer = (uint16_t)(3 | 5 << 5 | 7 << 10); }
        if (!tank_evo_ready(&T.fish[slot])) { PW_FAIL("R: no ready fish"); return; }
        T.fish[slot].evo_offer |= EVO_SHOWN; progression_save(&T);
        const uint32_t u = T.fish[slot].uid; const uint16_t off = T.fish[slot].evo_offer;
        shelf_port_sim_cut(cut);
        const bool did = progression_evo_decline(&T, slot); const double w = T.fish[slot].evo_wait; const uint16_t dec = T.fish[slot].evo_declined;
        const int left = shelf_port_sim_cut(-1);
        if (!did) { PW_FAIL("R: decline refused"); return; }
        boot();
        const int i = slot_of(u);
        const fish_t *f = i >= 0 ? &T.fish[i] : NULL;
        if (f && !f->evo && !tank_evo_ready(f) && !f->evo_offer && f->evo_wait >= w && f->evo_wait < w + EVO_WAIT_CARRY_S && tank_evo_trio_code(f->evo_declined) == tank_evo_trio_code(dec)) waiting++;
        else if (f && !f->evo && tank_evo_ready(f) && f->evo_offer == off && f->evo_wait == 0) again++;
        else { bad++; PW_FAIL("R: NONE cut at write %d: fish %d evo %d ready %d offer %04x (was %04x) wait %.2f (drew %.2f) declined %04x (%04x)", cut, i, f ? f->evo : -1,
                              f && tank_evo_ready(f), f ? f->evo_offer : 0, off, f ? f->evo_wait : -1, w, f ? f->evo_declined : 0, dec); }
        if (left > 0) break;
    }
    printf("pw R: %d fish, NONE on slot %d cut at every write: %d waiting (wait and declined three whole), %d READY again, %d split\n", T.n_fish, slot, waiting, again, bad);
    if (!waiting || !again) PW_FAIL("R: the cuts never reached both sides (waiting %d, READY %d)", waiting, again);
}
#define SSV_HAVE_TREE 1
#include "ssv_case.inc"   /* (0.4.4 audit r1, SSV) PW_ONLY=T THE FESTIVE TREE cut at every write + its round trip, S MY TANKS with the tree and a waiting fish (make check); X the cross-version round trip with a genuine 0.4.3 build (an audit harness, not in make check: harness/SSV/run.sh) */
int selftest_pw(void) {
    const char *only = getenv("PW_ONLY");
    if (!only || strchr(only, 'D')) case_d();
    if (!only || strchr(only, 'E')) case_e();
    if (!only || strchr(only, 'C')) case_c();
    if (!only || strchr(only, 'F')) case_f();
    if (!only || strchr(only, 'B')) case_b();
    if (!only || strchr(only, 'A')) case_a();
    if (!only || strchr(only, 'K')) case_k();             /* (audit r2's PW harness, adopted: K, V, H; G the gate for R2-2) */
    if (!only || strchr(only, 'N')) case_n();             /* (0.4.4: DECLINED) */
    if (!only || strchr(only, 'W')) case_w();             /* (0.4.4 audit r1: DW-1, DW-2, DW-3, DW-5, SB-1 - paragonfix-044) */
    if (!only || strchr(only, 'V')) case_v();
    if (!only || strchr(only, 'H')) case_h();
    if (!only || strchr(only, 'G')) case_g();
    if (only && strchr(only, 'T')) case_t();
    if (only && strchr(only, 'S')) case_s();
    if (only && strchr(only, 'X')) case_x();
    if (only && strchr(only, 'Z')) case_z();             /* (0.4.4 audit r2, SV: the declined three and the wait follow their fish when the rows shift) */
    if (only && strchr(only, 'Q')) case_q();             /* (0.4.4 audit r2, SBG: ten waiting fish through the backup page's new-tank copy - node, SBG_SITE) */
    if (only && strchr(only, 'R')) case_r();             /* (0.4.4 audit r2, SBG: NONE cut at every write on the last slot of a full tank) */
    printf("selftest-pw: %s (%d failed)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
