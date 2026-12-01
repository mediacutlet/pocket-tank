/* SPS audit harness (0.4.4 r1): every notice kind on this world, the way main draws it. */
static int sps_notice_shot(const char *prefix) {
    static uint16_t fb[TANK_W * TANK_H], scene[TANK_W * TANK_H]; char path[512];
    tank_init(&tank, 2024); tank_new_population(&tank);
    render_set_scene_cache(scene); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf); render_set_dirty_mask(dirty_buf);
    for (int i = 0; i < 4 * 60; i++) tank_tick(&tank, 1.0f / 60.0f, advisor_rules);
    tank.night = false;
    snprintf(tank.fish[0].name, sizeof tank.fish[0].name, "BARNACLE");
    static const struct { int kind, fish; uint32_t bit; const char *name; } K[] = {
        { NOTICE_MILESTONE, 0, MS_FIRST_BUBBLES, "0_fish_badge" }, { NOTICE_TANK_MILESTONE, -1, TMS_FIRST_REEF, "1_tank_badge" },
        { NOTICE_STAGE, 0, 0, "2_stage" }, { NOTICE_LOW_BATTERY, -1, 0, "3_low_battery" }, { NOTICE_UPDATED, -1, 0, "4_updated" },
        { NOTICE_LIGHTS_OUT, -1, 0, "5_lights_out" }, { NOTICE_MODEL_DAMAGED, -1, 0, "6_model_damaged" },
        { NOTICE_EVOLVE, 0, 0, "8_evolve" }, { NOTICE_PARAGON, 0, 0, "9_paragon" }, { NOTICE_OLD_PARTNER, -1, 0, "10_older_version" } };
    tank.fish[0].evo = EVO_BANNER;
    for (unsigned k = 0; k < sizeof K / sizeof *K; k++) {
        render_tank(&tank, fb, TANK_W); render_notice(&tank, fb, TANK_W, K[k].kind, K[k].fish, K[k].bit, 0.6f);
        snprintf(path, sizeof path, "%s_%s.ppm", prefix, K[k].name); write_ppm(path, fb);
    }
    printf("sps-notice-shot: %s_*.ppm\n", prefix);
    return 0;
}
/* SPS (A9): where does the seahorse spend its perched time with a tree in? --sps-perch <seed> <hours> <setup 0|1|2>
   setup 0: tree + seahorse, the fresh tank's grass; 1: + castle; 2: + castle, coral, volcano, cluster */
static int sps_perch(int seed, float hours, int setup) {
    tank_init(&tank, (uint32_t)seed); tank_new_population(&tank);
    tank.sd_balance = 9000;
    progression_buy(&tank, 12); progression_buy(&tank, 7);
    if (setup >= 1 && setup != 8) progression_buy(&tank, 2);
    if (setup >= 2 && setup != 8) { progression_buy(&tank, 3); progression_buy(&tank, 9); progression_buy(&tank, 4); tank.coral_growth = CORAL_FULL; tank.cluster_growth = CLUSTER_FULL; }
    if (setup >= 3) { if (setup != 8) progression_buy(&tank, 2); for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, setup == 3 ? 0.5f : setup == 4 ? 0.3f : 0.0f); }
    if (setup == 6) tank_decor_set(&tank, 12, TANK_FX0 + TANK_FW * 0.5f, DECOR_Z_BACK);
    if (setup == 7) tank_decor_set(&tank, 12, TANK_FX0 + TANK_FW * 0.5f, DECOR_Z_FRONT);
    if (!tank_crit_in(&tank, SD_ITEM_SEAHORSE)) tank_seahorse_place(&tank);
    tank.light_override = true; tank.light_on = true;
    const char *names[] = { "A BLADE", "A LEAF", "THE CASTLE", "THE CORAL", "THE VOLCANO", "THE TREE", "THE REEF", "THE SAND" };
    double tm[8] = {0}; int picks[8] = {0}; const char *prev = NULL; bool wasp = false;
    const float dt = 1.0f / 30.0f; long n = (long)(hours * 3600 / dt);
    for (long i = 0; i < n; i++) {
        for (int k = 0; k < tank.n_fish; k++) { tank.fish[k].hunger = 2; }
        tank_tick(&tank, dt, advisor_rules);
        if (tank.night) tank.night = false;
        const char *h = tank_seahorse_holding(&tank);
        const bool perch = tank.sh_mode == SH_PERCH;
        if (perch) for (int q = 0; q < 8; q++) if (!strcmp(h, names[q])) { tm[q] += dt; if (!wasp) picks[q]++; }
        wasp = perch; prev = h;
    }
    double tot = 0; for (int q = 0; q < 8; q++) tot += tm[q];
    printf("sps-perch seed %d setup %d %.1f h:", seed, setup, hours);
    for (int q = 0; q < 8; q++) if (tm[q] > 0) printf(" %s %.1f%% (%d)", names[q], 100 * tm[q] / tot, picks[q]);
    printf("\n");
    return 0;
}
/* SPS: the notices a keeper sees, through notice_tick, on any world (closes T2 cells the big worlds' BIG_NOT tests leave open):
   L1 MANUAL's first double-tap off: LIGHTS OUT once, quiet; L2 AUTO's double-tap off: no card, no mark; L3 after AUTO, the first
   MANUAL off still brings it; S1 a STAGE card for a fish that grows up at home; O1 OLDER VERSION through the queue, held in the dark */
static int sps_nf_fail;
#define NF(...) do { printf("FAIL: sps-notice-flow: " __VA_ARGS__); printf("\n"); sps_nf_fail++; } while (0)
static void nf_ticks(int n) { for (int i = 0; i < n; i++) { tank_tick(&tank, 1.0f / 60.0f, advisor_rules); notice_tick(&tank, 1.0f / 60.0f, false); } }
static int sps_notice_flow(void) {
    sps_nf_fail = 0;
    shelf_wipe(); shelf_reboot();
    tank_init(&tank, 77); tank_new_population(&tank); tank_ensure_ids(&tank);
    nf_ticks(120);
    while (notice_current()) { notice_dismiss(); nf_ticks(80); }
    /* L2: AUTO first */
    tank_light_choice_set(&tank, 3); nf_ticks(30);
    tank_touch_press(&tank); tank_touch_tap(&tank, 200, 200); tank_touch_press(&tank); tank_touch_tap(&tank, 200, 200); nf_ticks(120);
    if (!tank.night) NF("L2: AUTO's double-tap did not put the light out");
    if (tank.light_tip_seen) NF("L2: AUTO's double-tap marked the LIGHTS OUT card");
    if (notice_current() || notice_pending()) NF("L2: AUTO's double-tap brought a card (%d)", notice_current() ? notice_current()->kind : -1);
    /* L3/L1: MANUAL */
    tank_light_choice_set(&tank, 0); nf_ticks(60);
    if (tank.night) NF("L1: MANUAL did not bring the light on");
    tank_touch_tap(&tank, 200, 200); tank_touch_tap(&tank, 200, 200); nf_ticks(200);
    if (!tank.night) NF("L1: MANUAL's double-tap did not put the light out");
    if (!notice_current() || notice_current()->kind != NOTICE_LIGHTS_OUT) NF("L1/L3: no LIGHTS OUT card after AUTO then MANUAL (%d)", notice_current() ? notice_current()->kind : -1);
    else printf("sps-notice-flow: L1/L3 LIGHTS OUT up after the first MANUAL off (AUTO's earlier off said nothing)\n");
    notice_dismiss(); nf_ticks(60);
    tank_touch_tap(&tank, 200, 200); tank_touch_tap(&tank, 200, 200); nf_ticks(60);   /* on */
    tank_touch_tap(&tank, 200, 200); tank_touch_tap(&tank, 200, 200); nf_ticks(200);  /* off again */
    if (notice_current() || notice_pending()) NF("L1: LIGHTS OUT came twice");
    /* O1: OLDER VERSION held in the dark (not dark_says), then up when the light comes on */
    notice_old_partner(&tank, 0x0a0b0c0du, 0x00040200u); nf_ticks(200);
    if (notice_current()) NF("O1: OLDER VERSION came up in the dark (%d)", notice_current()->kind);
    tank_touch_tap(&tank, 200, 200); tank_touch_tap(&tank, 200, 200); nf_ticks(200);
    if (tank.night) NF("O1: light did not come on");
    if (!notice_current() || notice_current()->kind != NOTICE_OLD_PARTNER) NF("O1: OLDER VERSION not up once lit (%d)", notice_current() ? notice_current()->kind : -1);
    else printf("sps-notice-flow: O1 OLDER VERSION waited out the dark, then came up\n");
    while (notice_current()) { notice_dismiss(); nf_ticks(80); }
    /* S1: a fish grows up at home */
    int i = 0; while (i < tank.n_fish && tank.fish[i].stage != STAGE_ADULT) i++;
    if (i == tank.n_fish) { i = 0; }
    progression_set_age(&tank, i, STAGE_ELDER_AGE - 2.0f);
    stage_t s0 = tank.fish[i].stage;
    for (int k = 0; k < 600 && tank.fish[i].stage == s0; k++) { for (int q = 0; q < tank.n_fish; q++) tank.fish[q].hunger = 2; progression_tick(&tank, 1.0f / 60.0f); nf_ticks(1); }
    if (tank.fish[i].stage == s0) NF("S1: fish %d did not grow (stage %d)", i, s0);
    nf_ticks(200);
    bool seen = false;
    for (int k = 0; k < 20 && notice_current(); k++) { if (notice_current()->kind == NOTICE_STAGE && notice_current()->fish == i) seen = true; notice_dismiss(); nf_ticks(80); }
    if (!seen) NF("S1: no STAGE card for fish %d (%d -> %d)", i, s0, tank.fish[i].stage);
    else printf("sps-notice-flow: S1 STAGE card for fish %d (%d -> %d)\n", i, s0, tank.fish[i].stage);
    /* P1: READY TO EVOLVE comes for a ready fish at home; KEEP: IS NOW A PARAGON, the READY card not said again.
       P2: a second fish READY, declined while its card is still queued: the card goes, nothing else comes */
    while (notice_current()) { notice_dismiss(); nf_ticks(80); }
    {   int j = i; fish_t *f = &tank.fish[j];
        progression_set_age(&tank, j, EVO_AGE + 60); f->evo = 0; f->evo_wait = 0;
        f->evo_offer = (uint16_t)(EVO_LURE | EVO_WHISKERS << 5 | EVO_BANNER << 10 | EVO_SHOWN);
        nf_ticks(30);
        if (!notice_current() || notice_current()->kind != NOTICE_EVOLVE) NF("P1: no READY TO EVOLVE card (%d)", notice_current() ? notice_current()->kind : -1);
        notice_dismiss(); nf_ticks(80);
        if (!progression_evo_keep(&tank, j, 0)) NF("P1: KEEP refused");
        nf_ticks(120);
        if (!notice_current() || notice_current()->kind != NOTICE_PARAGON) NF("P1: no IS NOW A PARAGON card (%d)", notice_current() ? notice_current()->kind : -1);
        else printf("sps-notice-flow: P1 READY TO EVOLVE, then IS NOW A PARAGON after KEEP\n");
        while (notice_current()) { if (notice_current()->kind == NOTICE_EVOLVE) NF("P1: READY came again after KEEP"); notice_dismiss(); nf_ticks(80); }
        int k = (j + 1) % tank.n_fish; fish_t *g = &tank.fish[k];
        g->stage = STAGE_ELDER; progression_set_age(&tank, k, EVO_AGE + 60); g->evo = 0; g->evo_wait = 0;
        g->evo_offer = (uint16_t)(EVO_LURE | EVO_WHISKERS << 5 | EVO_BANNER << 10 | EVO_SHOWN);
        render_milestones_show_fish(&tank, 0);   /* (a page up: the card waits in the queue) */
        for (int q = 0; q < 30; q++) { tank_tick(&tank, 1.0f / 60.0f, advisor_rules); notice_tick(&tank, 1.0f / 60.0f, true); }
        const int pend = notice_pending();
        if (!progression_evo_decline(&tank, k)) NF("P2: decline refused");
        for (int q = 0; q < 30; q++) { tank_tick(&tank, 1.0f / 60.0f, advisor_rules); notice_tick(&tank, 1.0f / 60.0f, true); }
        render_milestones_leave();
        nf_ticks(200);
        bool said = false; while (notice_current()) { if (notice_current()->kind == NOTICE_EVOLVE && notice_current()->fish == k) said = true; notice_dismiss(); nf_ticks(80); }
        if (said) NF("P2: a declined fish's queued READY card still came");
        else printf("sps-notice-flow: P2 a READY card queued under a page (%d queued) is dropped by the decline\n", pend);
    }
    printf("selftest-notice-flow: %s (%d failed)\n", sps_nf_fail ? "FAIL" : "PASS", sps_nf_fail);
    return sps_nf_fail ? 1 : 0;
}
#undef NF
