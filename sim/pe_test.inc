/* 0.4.4 audit r1, reviewer PE (progression and economy): --selftest-pe (make check: B, C and D; A measures).
 * A  the re-offer after NONE: how often the "three new ones" repeat a part just turned down; a parent's part kept? (a measurement:
 *    PE-1 and PE-L2 are copy / design questions, never a FAIL)
 * B  the decline wait across restarts: short awake sessions between boots (the save rounds the wait UP to 5 min). Measured always;
 *    PE-2 (the wait never ran down in sessions under 5 min) was red in r1, fixed in RC9 (DW-1, the carry): asserted always since r2
 * C  farm loops: the tree bought and sold (tank and shelf), a sale while waiting, a READY fish, a paragon; no mint
 * D  the tree's bytes across save + reload: owned, sold */
static int pe_fails;
#define PE_FAIL(...) do { printf("FAIL: pe: "); printf(__VA_ARGS__); printf("\n"); pe_fails++; } while (0)
static int pe_find(const tank_t *t, uint32_t uid) { for (int i = 0; i < t->n_fish; i++) if (t->fish[i].uid == uid) return i; return -1; }
static void pe_tick(tank_t *tk, int secs) { for (int k = 0; k < secs; k++) { for (int i = 0; i < tk->n_fish; i++) tk->fish[i].hunger = 2; progression_tick(tk, 1.0f); } }
static void pe_elder(tank_t *tk, int i) {
    fish_t *f = &tk->fish[i];
    progression_set_age(tk, i, EVO_AGE + 60); f->stage = STAGE_ELDER; f->evo = 0; f->evo_offer = 0; f->evo_wait = 0; f->away = false; f->door = DOOR_NONE;
}
static int pe_overlap(uint16_t a, uint16_t b) { int n = 0; for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) n += evo_offer_at(a, k) && evo_offer_at(a, k) == evo_offer_at(b, j); return n; }
static int selftest_pe(void) {
    pe_fails = 0;
    shelf_wipe(); shelf_reboot();
    /* ---- A: the re-offer ---- */
    long trials = 0, any = 0, same = 0, ov_sum = 0, hist[4] = { 0 }, fam_n = 0, fam_kept = 0;
    for (int seed = 1; seed <= 250; seed++) {
        tank_init(&tank, seed); forms_cast(4);
        tank.night = false; tank.light_on = true;
        for (int i = 0; i < tank.n_fish; i++) {
            fish_t *f = &tank.fish[i];
            pe_elder(&tank, i);
            tank_evo_roll(&tank, f);
            const uint16_t A = f->evo_offer & 0x7fff;
            if (!tank_evo_ready(f) || !progression_evo_decline(&tank, i)) { PE_FAIL("A: seed %d fish %d not READY / not declined", seed, i); continue; }
            f->evo_wait = 0; tank_evo_roll(&tank, f);
            const uint16_t B = f->evo_offer & 0x7fff;
            const int ov = pe_overlap(A, B);
            trials++; ov_sum += ov; any += ov > 0; same += ov == 3; hist[ov]++;
            /* a fry of a paragon parent: its part in place 0 (tank_evo_family), the rest rolled; declined: does the part come back? */
            pe_elder(&tank, i);
            const int part = 1 + (seed * 7 + i) % (EVO_N - 1);
            f->evo_offer = (uint16_t)part; tank_evo_roll(&tank, f);
            if (progression_evo_decline(&tank, i)) {
                f->evo_wait = 0; tank_evo_roll(&tank, f);
                fam_n++; fam_kept += evo_offer_at(f->evo_offer, 0) == part || evo_offer_at(f->evo_offer, 1) == part || evo_offer_at(f->evo_offer, 2) == part;
            }
        }
    }
    printf("pe A: %ld re-offers after NONE: %ld (%.0f%%) repeat at least one part just turned down, %ld (%.1f%%) the same three; overlap 0/1/2/3 = %ld/%ld/%ld/%ld, mean %.2f\n",
           trials, any, 100.0 * any / trials, same, 100.0 * same / trials, hist[0], hist[1], hist[2], hist[3], (double)ov_sum / trials);
    printf("pe A: a paragon parent's part in the first three; after NONE it comes back %ld of %ld times (%.0f%%; at birth: %d%%)\n", fam_kept, fam_n, 100.0 * fam_kept / fam_n, EVO_FAMILY_PCT);

    /* ---- B: the wait across restarts (save rounds it up to a 5-minute step; a boot loads it) ---- */
    const int sess[3] = { 240, 299, 420 };
    for (int s = 0; s < 3; s++) {
        tank_init(&tank, 77); forms_cast(4); tank.night = false; tank.light_on = true;
        pe_elder(&tank, 0); tank_evo_roll(&tank, &tank.fish[0]);
        const uint32_t uid = tank.fish[0].uid;
        progression_evo_decline(&tank, 0);
        tank.fish[0].evo_wait = 2 * 3600; progression_save(&tank);
        double awake = 0;
        for (int b = 0; b < 30; b++) {
            tank_init(&tank, 78 + b); progression_wake(&tank, 0);               /* a boot (a power-off past the 20 min grace, a restart) */
            tank.night = false; tank.light_on = true;
            const int i = pe_find(&tank, uid); if (i < 0) { PE_FAIL("B: the fish is gone"); break; }
            pe_tick(&tank, sess[s]); awake += sess[s];
            progression_save(&tank);                                            /* the sleep's save */
        }
        tank_init(&tank, 99); progression_wake(&tank, 0);
        const int i = pe_find(&tank, uid);
        const double left = i >= 0 ? tank.fish[i].evo_wait : -1;
        printf("pe B: 2.00 h wait, 30 boots each followed by %d awake s (%.2f h awake in all): %.2f h left (want %.2f)\n", sess[s], awake / 3600, left / 3600, fmax(0, 2 * 3600 - awake) / 3600);
        if (left > fmax(0, 2 * 3600 - awake) + 300) PE_FAIL("B: (PE-2 back) %d s sessions: %.0f s left after %.0f awake s on a 7200 s wait", sess[s], left, awake);
    }

    /* ---- C: farm loops ---- */
    tank_init(&tank, 501); forms_cast(4); tank.night = false; tank.light_on = true;
    tank.sd_balance = 2000;
    {   const int start = tank.sd_balance; int hi = start;
        for (int k = 0; k < 20; k++) {
            if (!progression_buy(&tank, 12)) { PE_FAIL("C1: tree buy %d refused with %d", k, (int)tank.sd_balance); break; }
            if (k & 1) { if (!progression_shelve(&tank, 12)) PE_FAIL("C1: shelve"); }
            if (k % 3 == 0) progression_lock(&tank, 12, true);
            if (!progression_sell(&tank, 12)) { PE_FAIL("C1: tree sell %d refused", k); break; }
            if (tank.sd_balance > hi) hi = tank.sd_balance;
            if (tank.sd_shelved & SD_ITEM_TREE || tank.sd_locked & SD_ITEM_TREE || tank.sd_unlocks & SD_ITEM_TREE) PE_FAIL("C1: bits left after a sale");
        }
        printf("pe C1: tree bought and sold 20 times (shelved, locked): %d -> %d (want %d), never above %d\n", start, (int)tank.sd_balance, start - 20 * 60, hi);
        if (tank.sd_balance != start - 20 * 60 || hi > start) PE_FAIL("C1: the tree's books");
    }
    {   pe_elder(&tank, 0); const int v_elder = progression_fish_value(&tank, 0);
        tank_evo_roll(&tank, &tank.fish[0]); const int v_ready = progression_fish_value(&tank, 0);
        progression_evo_decline(&tank, 0); const int v_wait = progression_fish_value(&tank, 0);
        tank.fish[0].evo_wait = 0; tank_evo_roll(&tank, &tank.fish[0]); progression_evo_keep(&tank, 0, 1); const int v_par = progression_fish_value(&tank, 0);
        printf("pe C2: value elder %d, READY %d, waiting %d, paragon %d\n", v_elder, v_ready, v_wait, v_par);
        if (v_elder != SD_FISH_ELDER * ((tank.fish[0].ms_bits & MS_CROSSBRED) ? 2 : 1) || v_ready != v_elder || v_wait != v_elder || v_par != SD_FISH_PARAGON * ((tank.fish[0].ms_bits & MS_CROSSBRED) ? 2 : 1)) PE_FAIL("C2: values");
    }
    /* ---- D: the tree's bytes across a save ---- */
    {   tank.sd_balance = 200; progression_buy(&tank, 12); progression_shelve(&tank, 12); progression_lock(&tank, 12, true); progression_save(&tank);
        tank_init(&tank, 502); progression_wake(&tank, 0);
        const bool owned = tank.sd_unlocks & SD_ITEM_TREE, sh = tank.sd_shelved & SD_ITEM_TREE, lk = tank.sd_locked & SD_ITEM_TREE;
        progression_sell(&tank, 12); progression_save(&tank);
        tank_init(&tank, 503); progression_wake(&tank, 0);
        printf("pe D: bought+shelved+locked, reloaded: owned %d shelved %d locked %d; sold, reloaded: owned %d (balance %d, want 140)\n", owned, sh, lk, !!(tank.sd_unlocks & SD_ITEM_TREE), (int)tank.sd_balance);
        if (!owned || !sh || !lk || (tank.sd_unlocks & SD_ITEM_TREE) || tank.sd_balance != 140) PE_FAIL("D: the tree across a save");
    }
    printf("selftest-pe: %s (%d)\n", pe_fails ? "FAIL" : "PASS", pe_fails);
    return pe_fails ? 1 : 0;
}
