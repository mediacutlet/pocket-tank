/* --selftest-sbg-stale (0.4.4 audit r1, SBG): what a Tab5 key tap (a brownout restart from the last save) loses, deed by deed.
   Measures (SBG-8) print. Case 2b is asserted always (make check on the big worlds since the 0.4.4 audit r2): FIRST HOLD-APPROACH
   earned, a key tap 35 s later (past the 30 s every badge's save has, SAVE_MIN_GAP_S), earned again - one card. (SBG-4, red in r1, is
   fixed in RC9; r1's 2b restarted 8 s after the badge, inside that window, and counted one card on two ticks - SBG-12.)
   Each deed is done right after a save (the worst case); the tank then runs on until the next save lands, and the time is
   the window in which one tap of the side key takes the deed back. A restart is shelf_reboot(): the board's boot order. */
extern int g_sim_tank_saves;
static void sbg_tick(float s) {
    const float dt = 1.0f / 30.0f;
    for (float a = 0; a < s; a += dt) { tank_tick(&tank, dt, advisor_rules); progression_tick(&tank, dt); notice_tick(&tank, dt, false); if (notice_current()) notice_dismiss(); }
}
static float sbg_window(void) {                           /* seconds until the next tank save lands (max 700) */
    int n0 = g_sim_tank_saves; float s = 0;
    while (g_sim_tank_saves == n0 && s < 700) { sbg_tick(0.5f); s += 0.5f; }
    return s;
}
static void sbg_fresh_save(void) { progression_save(&tank); }
static int selftest_sbg_stale(void) {
    int fails = 0;
    sim_shelf_board(); shelf_reboot(); progression_setup_done(&tank);
    for (int i = 0; i < tank.n_fish; i++) { tank.fish[i].hunger = 6; tank.fish[i].trust = 5; }
    sbg_tick(5); sbg_fresh_save();
    printf("sbg-stale: %d fish, POP_CAP %d\n", tank.n_fish, POP_CAP);
    /* 1. sand dollars from a hand meal (sd_award -> dirty) */
    {   sbg_fresh_save(); int32_t b0 = tank.sd_balance;
        for (int i = 0; i < tank.n_fish; i++) { tank.fish[i].hunger = 8; tank.fish[i].meal_pay_wait = 0; }
        tank_feed(&tank, tank.fish[0].x, 6);
        int n0 = g_sim_tank_saves; float s = 0; int32_t paid_at = -1;
        while (g_sim_tank_saves == n0 && s < 700) { sbg_tick(0.5f); s += 0.5f; if (paid_at < 0 && tank.sd_balance > b0) paid_at = (int32_t)(s * 2); }
        printf("sbg-stale: 1 meal pay: +%d SD at %.1f s after the feed, saved %.1f s after the feed\n", (int)(tank.sd_balance - b0), paid_at / 2.0f, s);
    }
    /* 2. a badge earned by the fish (FIRST HOLD-APPROACH, set in tank.c with no mark_dirty) */
    {   sbg_fresh_save();
        for (int i = 0; i < tank.n_fish; i++) tank.fish[i].ms_bits &= ~MS_FIRST_HOLD_APPROACH;
        sbg_fresh_save(); notice_sync(&tank);
        float hx = TANK_W / 2, hy = TANK_BOT - 200; float s = 0;
        for (int i = 0; i < tank.n_fish; i++) { tank.fish[i].x = TANK_FX0 + 30; tank.fish[i].y = 120; tank.fish[i].trust = 8; tank.fish[i].hunger = 3; }
        int n0 = g_sim_tank_saves; bool got = false; float got_s = 0;
        while (s < 120 && !got) { tank_touch_hold(&tank, hx, hy); sbg_tick(1.0f / 30); s += 1.0f / 30;
            for (int i = 0; i < tank.n_fish; i++) if (tank.fish[i].ms_bits & MS_FIRST_HOLD_APPROACH) { got = true; got_s = s; } }
        (void)0;
        if (!got) printf("sbg-stale: 2 hold-approach: not earned in 120 s (staging)\n");
        else {
            bool dirty = progression_dirty();
            int saves_since = g_sim_tank_saves - n0;
            float w = sbg_window();
            printf("sbg-stale: 2 FIRST HOLD-APPROACH earned at %.1f s (dirty after it: %d, saves during the hold: %d); the next save %.1f s later\n", got_s, dirty, saves_since, w);
            /* the restart inside that window: the badge is gone and its card comes again */
            for (int i = 0; i < tank.n_fish; i++) tank.fish[i].ms_bits &= ~MS_FIRST_HOLD_APPROACH;   /* (stand-in for the window) */
        }
    }
    /* 2b. the same, cut for real: earn it, restart before the heartbeat, earn it again: how many cards */
    {   sbg_fresh_save(); shelf_reboot(); notice_sync(&tank);
        int cards = 0; bool up_was = false;
        for (int round = 0; round < 2; round++) {
            for (int i = 0; i < tank.n_fish; i++) { tank.fish[i].x = TANK_FX0 + 30; tank.fish[i].y = 120; tank.fish[i].trust = 8; tank.fish[i].hunger = 3; }
            float hx = TANK_W / 2, hy = TANK_BOT - 200; float s = 0; bool got = false;
            while (s < 120 && !got) { tank_touch_hold(&tank, hx, hy); tank_tick(&tank, 1.0f / 30, advisor_rules); progression_tick(&tank, 1.0f / 30); notice_tick(&tank, 1.0f / 30, false);
                const notice_t *n = notice_current(); const bool up = n && n->kind == NOTICE_MILESTONE && n->bit == MS_FIRST_HOLD_APPROACH;
                cards += up && !up_was; up_was = up; if (n) notice_dismiss();   /* (a card counted once: on the tick it comes up) */
                s += 1.0f / 30; for (int i = 0; i < tank.n_fish; i++) if (tank.fish[i].ms_bits & MS_FIRST_HOLD_APPROACH) got = true; }
            (void)0;
            for (int k = 0; k < 30 * 35; k++) { tank_tick(&tank, 1.0f / 30, advisor_rules); progression_tick(&tank, 1.0f / 30); notice_tick(&tank, 1.0f / 30, false);   /* (35 s: past the badge's 30 s save) */
                const notice_t *n = notice_current(); const bool up = n && n->kind == NOTICE_MILESTONE && n->bit == MS_FIRST_HOLD_APPROACH;
                cards += up && !up_was; up_was = up; if (n) notice_dismiss(); }
            if (round == 0) { int had = 0; for (int i = 0; i < tank.n_fish; i++) had += !!(tank.fish[i].ms_bits & MS_FIRST_HOLD_APPROACH);
                shelf_reboot(); notice_sync(&tank); up_was = false;   /* THE KEY TAPPED: a restart from the last save */
                int has = 0; for (int i = 0; i < tank.n_fish; i++) has += !!(tank.fish[i].ms_bits & MS_FIRST_HOLD_APPROACH);
                printf("sbg-stale: 2b before the tap %d fish with the badge, after the restart %d\n", had, has); }
        }
        printf("sbg-stale: 2b FIRST HOLD-APPROACH cards seen across earn / tap / earn again: %d\n", cards);
        if (cards != 1) { printf("FAIL: sbg-stale: 2b: the FIRST HOLD-APPROACH card came %d times (one key tap 35 s after it was earned; want once)%s\n", cards, cards > 1 ? " - SBG-4 back" : ""); fails++; }
    }
    /* 3. a setting (brightness) */
    {   sbg_fresh_save(); progression_settings_changed(); printf("sbg-stale: 3 a setting changed: saved %.1f s later\n", sbg_window()); }
    /* 4. trust from a hold (no dirty: the heartbeat) */
    {   sbg_fresh_save(); float t0 = tank.fish[0].trust; float hx = tank.fish[0].x, hy = tank.fish[0].y; float s = 0; int n0 = g_sim_tank_saves;
        while (s < 60) { tank_touch_hold(&tank, hx, hy); sbg_tick(1.0f / 30); s += 1.0f / 30; }
        (void)0;
        printf("sbg-stale: 4 a minute's hold: fish 0 trust %.3f -> %.3f, saves during it %d; the next save %.1f s after\n", t0, tank.fish[0].trust, g_sim_tank_saves - n0, sbg_window());
    }
    /* 5. the heartbeat alone: nothing dirty */
    {   sbg_fresh_save(); printf("sbg-stale: 5 nothing done: the next save %.1f s later (SAVE_HEARTBEAT_S)\n", sbg_window()); }
    /* 6. a fish SOLD, a purchase: saved at once? */
    {   sbg_fresh_save(); int n0 = g_sim_tank_saves; tank.sd_balance += 500; bool ok = progression_buy(&tank, 0);
        printf("sbg-stale: 6 a purchase (%d): saves at once %d\n", ok, g_sim_tank_saves - n0); }
    printf("selftest-sbg-stale: %s\n", fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
/* --sbg-rows <out.ppm> [bowl] [visitors]: the big KEEPER page's list at its fullest - 9 fish (NEW FRY still shown), two visitors, a fish
   in the travel bowl, and the TANK row: where the rows land against the glass */
static void write_ppm(const char *path, const uint16_t *fb);
static int sbg_rows(const char *out, int bowl, int nvis) {
    static uint16_t fb[TANK_W * TANK_H];
    sim_shelf_board(); shelf_reboot(); progression_setup_done(&tank);
    while (tank.n_fish < 3) tank_add_fish(&tank, 0, 1);
    while (progression_newborn() >= 0) progression_newborn_done(&tank);
    for (int i = 0; i < tank.n_fish; i++) progression_set_age(&tank, i, STAGE_ADULT_AGE + 500.0f);
    sbg_tick(2); progression_save(&tank);
    if (shelf_new(SHELF_TYPE_FISH, clock_port_now_unix()) < 0) { printf("sbg-rows: no second tank\n"); return 1; }
    if (bowl) { int r = progression_move_out(&tank, 2); printf("sbg-rows: move out -> %d (bowl %d)\n", r, progression_bowl_has()); }
    int k = -1; for (int s = 0; s < shelf_count(); s++) if (shelf_get(s)->id != shelf_now()->id) k = s;
    if (k < 0 || !shelf_put_up(k)) { printf("sbg-rows: no swap\n"); return 1; }
    shelf_reboot(); progression_setup_done(&tank);
    while (tank.n_fish < 9) tank_add_fish(&tank, 0, 1);
    while (progression_newborn() >= 0) progression_newborn_done(&tank);
    for (int v = 0; v < nvis; v++) { tank.fish[N_FISH_MAX + v] = tank.fish[v]; tank.fish[N_FISH_MAX + v].uid ^= 0x5a5a0000u + (uint32_t)v; tank.vis_used[v] = true; }
    sbg_tick(1);
    fry_req_t rq[FRY_REQ_MAX]; bool st; int nreq = progression_next_fry(&tank, rq, &st);
    printf("sbg-rows: %d fish here, held %d, %d visitors, bowl %d, NEW FRY gates %d, glass %dx%d\n", tank.n_fish, progression_fish_held(&tank), nvis, progression_bowl_has(), nreq, TANK_W, TANK_H);
    render_give_modal_close();
    render_frame_begin(); render_tank(&tank, fb, TANK_W); render_milestones(&tank, fb, TANK_W);
    render_frame_begin(); render_milestones(&tank, fb, TANK_W);
    write_ppm(out, fb);
    /* the TANK row against the glass: the list's rows as render_big.c lays them (w_rows / w_row_top - keep these in step with
       WL_ROW_Y0, WL_ROW_H and WL_TANK_GAP there): the swimmers, NEW FRY while it can grow, the travel bowl's row, then TANK */
#ifdef TANK_P4
    int swim = 0; for (int i = 0; i < N_FISH_SLOTS; i++) swim += tank_swims(&tank, i);
    const int rows = swim + (nreq > 0) + (progression_bowl_has() ? 1 : 0) + 1;
#ifdef TANK_TAB5
    const int row_h = 50;
#else
    const int row_h = 56;
#endif
    const int tank_bot = 32 + 16 + (rows - 1) * row_h + 24 + row_h;
    printf("sbg-rows: %d rows (%d swimming); the TANK row ends at y %d of the glass's %d\n", rows, swim, tank_bot, TANK_H);
    if (tank_bot > TANK_H && getenv("AUDIT044_FINDINGS")) { printf("FAIL: big-rows: FINDING SBG-2: the KEEPER list's TANK row ends at y %d, past the glass (%d): its balance cut off\n", tank_bot, TANK_H); return 1; }
#endif
    return 0;
}
/* --selftest-big-rows: the big KEEPER list at its fullest (nine fish, two visitors, a fish in the travel bowl): not in make check; with
   AUDIT044_FINDINGS=1 it FAILS while SBG-2 stands (13-14 rows run off the glass) */
static int selftest_big_rows(void) {
#ifndef TANK_P4
    printf("selftest-big-rows: the big screens' list only\n"); return 0;
#else
    char out[700]; const char *tmp = getenv("PT_TMP"); snprintf(out, sizeof out, "%s/big-rows.ppm", tmp && *tmp ? tmp : "/tmp");
    const int r = sbg_rows(out, 1, 2);
    printf("selftest-big-rows: %s\n", r ? "FAIL" : "ok (measured)");
    return r;
#endif
}
