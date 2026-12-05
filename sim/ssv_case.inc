/* ssv_case.inc - 0.4.4 release audit r1, reviewer SSV (saves x everything). #included at the end of selftest_pw.c, in the
 * 0.4.4 tree AND in a 0.4.3 (2de6a32e) tree, so one file drives both builds:
 *   T  (0.4.4 only) THE FESTIVE TREE: the power cut at every write of buy / sell / lock / unlock / shelve / unshelve / a move
 *      (placement DONE); each boot must find the deed whole or not at all, the wallet with it. The save round trip of every
 *      tree field (x, depth, rank, owned / shelved / locked) and a declined fish's wait.
 *   X  CROSS-VERSION with the genuine other build, staged by SSV_STAGE in SSV_X (a directory):
 *        make44  (0.4.4) a tank with the tree moved IN FRONT, locked, ranked under the castle; a coral shelved; fish 0 DECLINED
 *                (wait), fish 1 KEPT a part; -> a44.sav, and fish 0's passport -> pp44.bin
 *        roll43  (0.4.3) loads a44.sav (a rollback), reports what it sees, does 0.4.3 deeds (unshelve the coral, raise it on top,
 *                lock the castle), lives 10 min, saves -> b43.sav; reads pp44.bin as a 0.4.3 tank receiving the fish
 *        make43  (0.4.3) a genuine 0.4.3 tank: a fish READY (shown), one KEPT, a castle -> c43.sav
 *        check44 (0.4.4) loads b43.sav (the way back up) and c43.sav (the upgrade): every field compared
 */
#ifdef SSV_HAVE_TREE
#define SSV_TREE 12
#endif
static const char *ssv_x(const char *f) { static char p[4][900]; static int k; k = (k + 1) & 3; snprintf(p[k], sizeof p[k], "%s/%s", getenv("SSV_X") ? getenv("SSV_X") : "/tmp", f); return p[k]; }
static long ssv_copy(const char *from, const char *to) {
    FILE *a = fopen(from, "rb"); if (!a) return -1; static uint8_t b[8192]; long n = (long)fread(b, 1, sizeof b, a); fclose(a);
    FILE *z = fopen(to, "wb"); if (!z) return -1; fwrite(b, 1, (size_t)n, z); fclose(z); return n;
}
static const char *ssv_save(void) { return getenv("POCKET_TANK_SAVE"); }
static void ssv_ready(int i) {
    T.light_override = true; T.light_on = true;
    for (int k = 0; k < T.n_fish; k++) T.fish[k].hunger = 2;
    progression_set_age(&T, i, EVO_AGE + 5);
    progression_tick(&T, 1.0f); tank_tick(&T, 0.04f, advisor_rules);
}
static void ssv_print(const char *tag) {
    printf("ssv %s: n_fish %d bal %d unlocks %08x shelved %08x locked %08x | castle x %.1f z %d rank %d | coral rank %d\n", tag, T.n_fish,
           (int)T.sd_balance, (unsigned)T.sd_unlocks, (unsigned)T.sd_shelved, (unsigned)T.sd_locked, T.castle_x, T.castle_z, tank_decor_rank(&T, 2), tank_decor_rank(&T, 3));
#ifdef SSV_TREE
    printf("ssv %s: tree owned %d in %d locked %d x %.1f z %d rank %d (castle above tree at one depth: %d)\n", tag, !!(T.sd_unlocks & SD_ITEM_TREE),
           tank_decor_in(&T, SSV_TREE), tank_decor_locked(&T, SSV_TREE), T.tree_x, T.tree_z, tank_decor_rank(&T, SSV_TREE), tank_decor_above(&T, 2, SSV_TREE));
#endif
    for (int i = 0; i < T.n_fish; i++)
        printf("ssv %s: fish %d uid %08x stage %d evo %d offer %04x ready %d", tag, i, (unsigned)T.fish[i].uid, T.fish[i].stage, T.fish[i].evo, T.fish[i].evo_offer, tank_evo_ready(&T.fish[i])),
#ifdef SSV_TREE
        printf(" wait %.0f", T.fish[i].evo_wait),
#endif
        printf("\n");
}
#ifdef SSV_TREE
static int ssv_cuts(const char *what, void (*setup)(void), bool (*deed)(void), bool (*after)(void), bool (*before)(void)) {
    int whole = 0, none = 0, bad = 0;
    for (int cut = 0; cut < 8; cut++) {
        board("t"); boot(); progression_setup_done(&T); T.sd_balance = 1000; setup(); progression_save(&T);
        shelf_port_sim_cut(cut);
        bool did = deed();
        const int left = shelf_port_sim_cut(-1);
        boot();
        if (after()) whole++; else if (before()) none++; else { bad++; PW_FAIL("T: %s cut at write %d: split (bal %d unlocks %08x shelved %08x locked %08x x %.1f z %d)", what, cut,
                                                                         (int)T.sd_balance, (unsigned)T.sd_unlocks, (unsigned)T.sd_shelved, (unsigned)T.sd_locked, T.tree_x, T.tree_z); }
        if (left > 0 && did) break;
    }
    printf("pw T: %s cut at every write: %d whole, %d nothing, %d split\n", what, whole, none, bad);
    return bad;
}
static int32_t tb0;
static void su_none(void) { tb0 = T.sd_balance; }
static void su_own(void) { progression_buy(&T, SSV_TREE); tb0 = T.sd_balance; }
static void su_locked(void) { progression_buy(&T, SSV_TREE); progression_lock(&T, SSV_TREE, true); tb0 = T.sd_balance; }
static void su_shelved(void) { progression_buy(&T, SSV_TREE); progression_shelve(&T, SSV_TREE); tb0 = T.sd_balance; }
static bool d_buy(void) { return progression_buy(&T, SSV_TREE); }
static bool d_sell(void) { return progression_sell(&T, SSV_TREE); }
static bool d_lock(void) { return progression_lock(&T, SSV_TREE, true); }
static bool d_unlock(void) { return progression_lock(&T, SSV_TREE, false); }
static bool d_shelve(void) { return progression_shelve(&T, SSV_TREE); }
static bool d_unshelve(void) { return progression_unshelve(&T, SSV_TREE); }
static bool d_move(void) { tank_decor_set(&T, SSV_TREE, 222, DECOR_Z_FRONT); progression_save(&T); return true; }   /* the placement page's DONE */
static bool own(void) { return (T.sd_unlocks & SD_ITEM_TREE) != 0; }
static bool a_bought(void) { return own() && T.sd_balance == tb0 - SD_PRICE_TREE && tank_decor_in(&T, SSV_TREE); }
static bool b_unbought(void) { return !own() && T.sd_balance == tb0; }
static bool a_sold(void) { return !own() && T.sd_balance == tb0 + SD_PRICE_TREE * SD_SELL_PCT / 100 && T.tree_x == 0; }
static bool b_owned(void) { return own() && T.sd_balance == tb0; }
static bool a_locked(void) { return own() && tank_decor_locked(&T, SSV_TREE) && T.sd_balance == tb0; }
static bool b_unlocked(void) { return own() && !tank_decor_locked(&T, SSV_TREE) && T.sd_balance == tb0; }
static bool a_shelved(void) { return own() && !tank_decor_in(&T, SSV_TREE) && T.sd_balance == tb0; }
static bool b_in(void) { return own() && tank_decor_in(&T, SSV_TREE) && T.sd_balance == tb0; }
static bool a_moved(void) { return own() && fabsf(T.tree_x - 222) < 0.5f && T.tree_z == DECOR_Z_FRONT; }
static bool b_unmoved(void) { return own() && T.tree_x == 0 && T.tree_z == DECOR_Z_BACK; }
static void case_t(void) {
    ssv_cuts("tree buy", su_none, d_buy, a_bought, b_unbought);
    ssv_cuts("tree sell", su_own, d_sell, a_sold, b_owned);
    ssv_cuts("tree sell from the shelf", su_shelved, d_sell, a_sold, b_owned);
    ssv_cuts("tree lock", su_own, d_lock, a_locked, b_unlocked);
    ssv_cuts("tree unlock", su_locked, d_unlock, b_unlocked, a_locked);
    ssv_cuts("tree shelve", su_own, d_shelve, a_shelved, b_in);
    ssv_cuts("tree put back", su_shelved, d_unshelve, b_in, a_shelved);
    ssv_cuts("tree move (DONE)", su_own, d_move, a_moved, b_unmoved);
    /* the round trip: every tree state, twice through the save */
    for (int st = 0; st < 4; st++) {
        board("t-rt"); boot(); progression_setup_done(&T); T.sd_balance = 1000;
        progression_buy(&T, 2); progression_buy(&T, SSV_TREE);
        tank_decor_set(&T, SSV_TREE, 140 + 20 * st, st & 1 ? DECOR_Z_FRONT : DECOR_Z_BACK);
        if (st == 1) progression_lock(&T, SSV_TREE, true);
        if (st == 2) progression_shelve(&T, SSV_TREE);
        if (st == 3) { progression_lock(&T, SSV_TREE, true); progression_shelve(&T, SSV_TREE); }
        if (!(st & 2)) tank_decor_raise(&T, 2);
        progression_save(&T);
        const float x0 = T.tree_x; const int z0 = T.tree_z, r0 = tank_decor_rank(&T, SSV_TREE), rc = tank_decor_rank(&T, 2);
        const uint32_t sh = T.sd_shelved, lk = T.sd_locked;
        boot(); progression_save(&T); boot();
        if (T.tree_x != x0 || T.tree_z != z0 || tank_decor_rank(&T, SSV_TREE) != r0 || tank_decor_rank(&T, 2) != rc || T.sd_shelved != sh || T.sd_locked != lk)
            PW_FAIL("T: round trip %d: x %.1f/%.1f z %d/%d rank %d/%d castle %d/%d shelved %08x/%08x locked %08x/%08x", st, T.tree_x, x0, T.tree_z, z0,
                    tank_decor_rank(&T, SSV_TREE), r0, tank_decor_rank(&T, 2), rc, (unsigned)T.sd_shelved, (unsigned)sh, (unsigned)T.sd_locked, (unsigned)lk);
    }
    printf("pw T: the tree's four states round-tripped twice through the save\n");
}
#endif


#ifdef SSV_TREE
/* S: MY TANKS with the tree and a waiting fish: NEW TANK, SWAP IN both ways, REMOVE's refund, and a cut at every write of the swap */
static bool ssv_put_up(int i) {
    if (!progression_save(&T)) return false;
    progression_carry_t c; progression_carry_take(&T, &c);
    return shelf_swap(i, NULL, 0, 0, &c, sizeof c, clock_port_now_unix());
}
static void case_s(void) {
    board("s"); attach_book(); boot(); progression_setup_done(&T); T.sd_balance = 3000;
    while (T.n_fish < 3) { tank_make_fish(&T, T.n_fish, T.n_fish % 4, 0.5f, 0.5f, STAGE_ADULT); T.n_fish++; }
    tank_ensure_ids(&T);
    progression_buy(&T, 2); progression_buy(&T, SSV_TREE); tank_decor_set(&T, SSV_TREE, 210, DECOR_Z_FRONT); progression_lock(&T, SSV_TREE, true);
    ssv_ready(0); T.fish[0].evo_offer |= EVO_SHOWN; progression_evo_decline(&T, 0);
    progression_save(&T);
    const uint32_t ida = shelf_now()->id, u0 = T.fish[0].uid; const double w0 = T.fish[0].evo_wait; const float x0 = T.tree_x;
    int k = progression_buy_tank(&T, 1, clock_port_now_unix());
    printf("pw S: NEW TANK -> shelf index %d (count %d)\n", k, shelf_count());
    if (k < 0) { PW_FAIL("S: NEW TANK refused"); return; }
    if (!ssv_put_up(k)) { PW_FAIL("S: swap to the new tank refused"); return; }
    boot(); ssv_print("S-new");
    if (T.sd_unlocks & SD_ITEM_TREE) PW_FAIL("S: the new tank has the tree (unlocks %08x)", (unsigned)T.sd_unlocks);
    for (int i = 0; i < T.n_fish; i++) if (T.fish[i].evo_wait > 0) PW_FAIL("S: a new tank's fish %d waits", i);
    int ia = -1; for (int i = 0; i < shelf_count(); i++) if (shelf_get(i)->id == ida) ia = i;
    int n3[3]; const int rv = shelf_refund_value(ia, n3);
    printf("pw S: A on the shelf: refund %d (pieces %d, critters %d, backgrounds %d); the castle %d + the tree %d\n", rv, n3[0], n3[1], n3[2],
           SD_PRICE_CASTLE * SD_SELL_PCT / 100, SD_PRICE_TREE * SD_SELL_PCT / 100);
    if (rv != SD_PRICE_CASTLE * SD_SELL_PCT / 100 + SD_PRICE_TREE * SD_SELL_PCT / 100 || n3[0] != 2) PW_FAIL("S: REMOVE's value %d / %d pieces", rv, n3[0]);
    if (!ssv_put_up(ia)) { PW_FAIL("S: swap back refused"); return; }
    boot(); ssv_print("S-back");
    int i0 = slot_of(u0);
    if (!(T.sd_unlocks & SD_ITEM_TREE) || !tank_decor_locked(&T, SSV_TREE) || T.tree_x != x0 || T.tree_z != DECOR_Z_FRONT) PW_FAIL("S: the tree came back wrong");
    if (i0 < 0 || T.fish[i0].evo_wait < w0 || T.fish[i0].evo_wait >= w0 + EVO_WAIT_STEP_S) PW_FAIL("S: the wait came back %.0f (was %.0f)", i0 >= 0 ? T.fish[i0].evo_wait : -1, w0);
    /* to B again and REMOVE A */
    int ib = 0; if (!ssv_put_up(ib)) { PW_FAIL("S: swap to B refused"); return; }
    boot(); const int32_t b0 = T.sd_balance;
    ia = -1; for (int i = 0; i < shelf_count(); i++) if (shelf_get(i)->id == ida) ia = i;
    const int got = progression_remove_tank(&T, ia); boot();
    printf("pw S: REMOVE A: refund %d, wallet %d -> %d\n", got, (int)b0, (int)T.sd_balance);
    if (got != rv || T.sd_balance != b0 + rv) PW_FAIL("S: REMOVE paid %d, wallet %d -> %d (want +%d)", got, (int)b0, (int)T.sd_balance, rv);
    /* a cut at every write of a swap with the tree: A or B whole on the glass, never a tree on B */
    int whole = 0, bad = 0;
    for (int cut = 0; cut < 30; cut++) {
        board("s2"); attach_book(); boot(); progression_setup_done(&T); T.sd_balance = 3000;
        progression_buy(&T, SSV_TREE); progression_lock(&T, SSV_TREE, true); progression_save(&T);
        const uint32_t a = shelf_now()->id; int kk = progression_buy_tank(&T, 1, clock_port_now_unix()); boot();
        const int32_t bal = T.sd_balance;
        shelf_port_sim_cut(cut); const bool did = ssv_put_up(kk); const int left = shelf_port_sim_cut(-1);
        boot();
        const bool onA = shelf_now()->id == a, tree = (T.sd_unlocks & SD_ITEM_TREE) != 0;
        int nshelf = shelf_count();
        if ((onA && tree && tank_decor_locked(&T, SSV_TREE) && nshelf == 1) || (!onA && !tree && nshelf == 1)) whole++;
        else { bad++; PW_FAIL("S: swap cut at write %d: on A %d, tree %d, shelf %d", cut, onA, tree, nshelf); }
        if (T.sd_balance != bal) PW_FAIL("S: swap cut at write %d: wallet %d (was %d)", cut, (int)T.sd_balance, (int)bal);
        if (left > 0 && did) break;
    }
    printf("pw S: SWAP IN (the tree's tank leaving) cut at every write: %d whole, %d split\n", whole, bad);
}
#endif
static void case_x(void) {
    const char *st = getenv("SSV_STAGE"); if (!st) { printf("pw X: SSV_STAGE unset: not run\n"); return; }
    char cmd[2000];
    if (!strcmp(st, "make44")) {
#ifdef SSV_TREE
        board("x44"); attach_book(); boot(); progression_setup_done(&T); T.sd_balance = 5000;
        while (T.n_fish < 4) { tank_make_fish(&T, T.n_fish, T.n_fish % 4, 0.5f, 0.5f, STAGE_ADULT); T.n_fish++; }
        tank_ensure_ids(&T);
        progression_buy(&T, 2); progression_buy(&T, 3); progression_buy(&T, SSV_TREE);
        tank_decor_set(&T, 2, 200, DECOR_Z_FRONT); tank_decor_set(&T, SSV_TREE, 260, DECOR_Z_FRONT);
        tank_decor_raise(&T, SSV_TREE); tank_decor_raise(&T, 2);        /* the castle in front of the tree */
        progression_lock(&T, SSV_TREE, true); progression_shelve(&T, 3);
        ssv_ready(0); if (!tank_evo_ready(&T.fish[0])) PW_FAIL("X make44: no ready fish 0");
        T.fish[0].evo_offer |= EVO_SHOWN;
        if (!progression_evo_decline(&T, 0)) PW_FAIL("X make44: decline refused");
        T.fish[0].evo_wait = 37 * EVO_WAIT_STEP_S - 10;                 /* 37 steps: the header's example (SWORD TAIL + GLOW LURE) */
        ssv_ready(1); if (!progression_evo_keep(&T, 1, 0)) PW_FAIL("X make44: keep refused");
        progression_save(&T);
        ssv_print("make44");
        long n = ssv_copy(ssv_save(), ssv_x("a44.sav"));
        passport_t p; passport_from_fish(&p, &T.fish[0], T.uid, progression_age_s(&T, 0));
        uint8_t b[200]; int bl = passport_write(&p, b, sizeof b);
        FILE *f = fopen(ssv_x("pp44.bin"), "wb"); if (f) { fwrite(b, 1, (size_t)bl, f); fclose(f); }
        printf("pw X make44: a44.sav %ld B, pp44.bin %d B (evo word %04x)\n", n, bl, p.evo);
#endif
    } else if (!strcmp(st, "roll43") || !strcmp(st, "check44")) {
        const char *in = !strcmp(st, "roll43") ? "a44.sav" : "b43.sav";
        for (int pass = 0; pass < (strcmp(st, "check44") ? 1 : 2); pass++) {
            if (pass) in = "c43.sav";
            board(st); snprintf(cmd, sizeof cmd, "cp '%s' '%s'", ssv_x(in), ssv_save()); (void)system(cmd);
            attach_book(); boot();
            char tag[64]; snprintf(tag, sizeof tag, "%s<-%s", st, in); ssv_print(tag);
            if (!strcmp(st, "roll43")) {
                /* 0.4.3's deeds: put the coral back (on top of everything), lock the castle, move it; ten minutes; a save */
                progression_unshelve(&T, 3); progression_lock(&T, 2, true);
                tank_decor_set(&T, 2, 120, DECOR_Z_FRONT); tank_decor_raise(&T, 2); progression_save(&T);
                T.light_override = true; T.light_on = true;
                for (int k = 0; k < 6000; k++) { for (int j = 0; j < T.n_fish; j++) T.fish[j].hunger = 2; progression_tick(&T, 0.1f); }
                progression_save(&T);
                ssv_print("roll43-after");
                ssv_copy(ssv_save(), ssv_x("b43.sav"));
                uint8_t b[200]; FILE *f = fopen(ssv_x("pp44.bin"), "rb"); int bl = f ? (int)fread(b, 1, sizeof b, f) : 0; if (f) fclose(f);
                passport_t p; fish_t g; memset(&g, 0, sizeof g);
                bool ok = passport_read(&p, b, bl);
                if (ok) { passport_to_fish(&p, &g); }
                printf("pw X roll43: the waiting fish's passport (%d B) read %d by 0.4.3: evo %d offer %04x ready %d (stage %d)\n", bl, ok, g.evo, g.evo_offer, tank_evo_ready(&g), g.stage);
            }
        }
    } else if (!strcmp(st, "big8")) {
#if defined(SSV_TREE) && defined(TANK_P4)
        board("big8"); attach_book(); boot(); progression_setup_done(&T); T.sd_balance = 5000;
        while (T.n_fish < 8) { tank_make_fish(&T, T.n_fish, T.n_fish % 4, 0.5f, 0.5f, STAGE_ADULT); T.n_fish++; }
        tank_ensure_ids(&T);
        ssv_ready(7); T.fish[7].evo_offer |= EVO_SHOWN;
        if (!progression_evo_decline(&T, 7)) PW_FAIL("X big8: decline refused");
        ssv_ready(6); if (!progression_evo_keep(&T, 6, 1)) PW_FAIL("X big8: keep refused");
        progression_save(&T); ssv_print("big8");
        const double w7 = T.fish[7].evo_wait; const int e6 = T.fish[6].evo; const uint32_t u7 = T.fish[7].uid;
        ssv_copy(ssv_save(), ssv_x("big8.sav"));
        boot(); ssv_print("big8-reboot");
        const int i7 = slot_of(u7);
        if (i7 < 0 || T.fish[i7].evo_wait < w7 || T.fish[i7].evo_wait >= w7 + EVO_WAIT_STEP_S || T.fish[6].evo != e6) PW_FAIL("X big8: tail fish lost its wait/part (%.0f vs %.0f, part %d vs %d)", i7 >= 0 ? T.fish[i7].evo_wait : -1, w7, T.fish[6].evo, e6);
        else printf("pw X big8: fish 8 (the tail) keeps its wait %.0f s and fish 7 its part across a boot\n", T.fish[i7].evo_wait);
#endif
    } else if (!strcmp(st, "load")) {
        board("load"); snprintf(cmd, sizeof cmd, "cp '%s' '%s'", getenv("SSV_IN"), ssv_save()); (void)system(cmd);
        attach_book(); boot(); ssv_print("load");
    } else if (!strcmp(st, "make43")) {
        board("x43"); attach_book(); boot(); progression_setup_done(&T); T.sd_balance = 5000;
        while (T.n_fish < 4) { tank_make_fish(&T, T.n_fish, T.n_fish % 4, 0.5f, 0.5f, STAGE_ADULT); T.n_fish++; }
        tank_ensure_ids(&T);
        progression_buy(&T, 2); progression_lock(&T, 2, true);
        ssv_ready(0); T.fish[0].evo_offer |= EVO_SHOWN; progression_save(&T);
        ssv_ready(1); progression_evo_keep(&T, 1, 2);
        progression_save(&T); ssv_print("make43");
        long n = ssv_copy(ssv_save(), ssv_x("c43.sav"));
        printf("pw X make43: c43.sav %ld B\n", n);
    }
}
