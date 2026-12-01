/* --selftest-sh-trap (0.4.4, a #help thread 11-29, "Seahorse gets stuck"): the seahorse between two pieces that stand close,
 * heading for a hold whose lane differs from the one it swims in, must reach a hold - it used to hover there turning left, right,
 * left, right for good (only a held finger freed it). Its lane changes only clear of every piece, and its way out round the
 * pieces (exit_round) took only the pieces its box met at the moment: out past one edge it met the other piece, and back.
 * A search: each pair of pieces (the reef cluster and the volcano, as in her video; the coral and the volcano; the castle and
 * the coral; the castle and the volcano), the gap between them 0..64 px, the seahorse started at points across the gap and at
 * three heights, its lane the other one. Fails: still adrift after 60 s, or more than 12 turns. PT_SH_TRAP_DBG=1 prints each case;
 * PT_SH_TRAP_OLD=1 is the control (0.4.3's way out: it fails). */
static int sh_trap_case(int a, int za, int b, int zb, float gap, float sx, float sy, int *turns, float *took) {
    tank_init(&tank, 29); tank_new_population(&tank);
    tank.light_override = true; tank.light_on = true; tank.night = false;
    for (int k = 0; k < tank_veg_beds(&tank); k++) tank_veg_set(&tank, k, 0.45f);
    const uint32_t bit[13] = { [2] = SD_ITEM_CASTLE, [3] = SD_ITEM_CORAL, [4] = SD_ITEM_CLUSTER, [9] = SD_ITEM_VOLCANO };
    tank.sd_unlocks |= bit[a] | bit[b] | SD_ITEM_SEAHORSE;
    if ((bit[a] | bit[b]) & SD_ITEM_CASTLE) tank_castle_place(&tank);
    if ((bit[a] | bit[b]) & SD_ITEM_CORAL) tank_coral_place(&tank);
    if ((bit[a] | bit[b]) & SD_ITEM_CLUSTER) tank_cluster_place(&tank);
    if ((bit[a] | bit[b]) & SD_ITEM_VOLCANO) tank_volcano_place(&tank);
    const float ha = tank_piece_half_w(&tank, a) + 4, hb = tank_piece_half_w(&tank, b) + 4;
    const float mid = (TANK_FX0 + TANK_FX1) * 0.5f, xa = mid - (ha + hb + gap) * 0.5f + ha, xb = xa + ha + gap + hb;
    tank_decor_set(&tank, a, xa, za); tank_decor_set(&tank, b, xb, zb);
    tank_seahorse_place(&tank);
    tank.sh_mode = SH_DRIFT; tank.sh_stay = 0; tank.sh_vx = tank.sh_vy = 0;
    tank.sh_x = xa + ha + sx * gap; tank.sh_y = sy;
    tank.sh_front = !tank.sh_front_want;                                 /* its lane the other one: it must change it, clear of the pieces */
    int8_t face = tank.sh_facing; *turns = 0; *took = -1;
    const float dt = 1.0f / 25;
    for (float tt = 0; tt < 60; tt += dt) {
        for (int i = 0; i < MAX_FOOD; i++) tank.food[i].alive = false;  /* (no pellets: the pellet turn is its own test) */
        tank_tick(&tank, dt, advisor_rules);
        if (tank.sh_facing != face) { (*turns)++; face = tank.sh_facing; }
        if (tank.sh_mode == SH_PERCH) { *took = tt; return 1; }
    }
    return 0;
}
static int selftest_sh_trap(void) {
    static const struct { int a, za, b, zb; const char *name; } P[] = {
        { 4, DECOR_Z_FRONT, 9, DECOR_Z_FRONT, "cluster | volcano" },
        { 4, DECOR_Z_BACK,  9, DECOR_Z_FRONT, "cluster behind | volcano" },
        { 3, DECOR_Z_FRONT, 9, DECOR_Z_FRONT, "coral | volcano" },
        { 2, DECOR_Z_FRONT, 3, DECOR_Z_FRONT, "castle | coral" },
        { 2, DECOR_Z_BACK,  9, DECOR_Z_FRONT, "castle behind | volcano" },
    };
    static const float SX[] = { 0.1f, 0.5f, 0.9f }, SY[] = { TANK_BOT - 50, TANK_BOT - 80, TANK_BOT - 110 };
    const bool dbg = getenv("PT_SH_TRAP_DBG") != NULL, old = getenv("PT_SH_TRAP_OLD") != NULL;
    tank_debug_exit_old(old);   /* (the control: 0.4.3's way out - it must FAIL) */
    int fails = 0, cases = 0, worst_turns = 0; float worst_took = 0;
    for (unsigned p = 0; p < sizeof P / sizeof P[0]; p++)
        for (float gap = 0; gap <= 64; gap += 8)
            for (int s = 0; s < 3; s++) for (int h = 0; h < 3; h++) {
                int turns; float took;
                const int ok = sh_trap_case(P[p].a, P[p].za, P[p].b, P[p].zb, gap, SX[s], SY[h], &turns, &took);
                cases++;
                if (ok && turns <= 12) {
                    if (turns > worst_turns) worst_turns = turns;
                    if (took > worst_took) worst_took = took;
                    if (dbg) printf("  %s gap %2.0f at %.1f, y %.0f: on its hold in %.1f s, %d turns\n", P[p].name, gap, SX[s], SY[h], took, turns);
                    continue;
                }
                fails++;
                printf("FAIL: sh-trap %s, gap %.0f px, started %.0f%% across at y %.0f: %s, %d turns (at %.0f,%.0f, lane %s, wants %s)\n",
                       P[p].name, gap, SX[s] * 100, SY[h], ok ? "on its hold" : "STILL ADRIFT after 60 s", turns, tank.sh_x, tank.sh_y,
                       tank.sh_front ? "FRONT" : "BACK", tank.sh_front_want ? "FRONT" : "BACK");
            }
    tank_debug_exit_old(false);
    printf("selftest-sh-trap: %s%s (%d cases, %d adrift or turning; the slowest on its hold in %.1f s, at most %d turns)\n",
           fails ? "FAIL" : "PASS", old ? " (the control)" : "", cases, fails, worst_took, worst_turns);
    return fails ? 1 : 0;
}
/* --selftest-sh-pellet-turn (0.4.4, Strato: the seahorse flips "only if there are food pellets falling near the seahorse, a pellet
 * on either side"): two pellets held still above its head, one a little to each side, both close enough to sense, neither in the
 * reach of its jutted snout on either facing. It used to turn to one, find it out of reach, turn to the other, and so on every
 * 0.18 s. Now it turns only for a pellet its snout will reach once turned: here, not at all. Then one pellet in reach behind it:
 * it turns once and takes it. */
static int selftest_sh_pellet_turn(void) {
    tank_init(&tank, 31); tank_new_population(&tank);
    tank.light_override = true; tank.light_on = true; tank.night = false;
    for (int k = 0; k < tank_veg_beds(&tank); k++) tank_veg_set(&tank, k, 0.6f);
    tank.sd_unlocks |= SD_ITEM_SEAHORSE;
    tank_seahorse_place(&tank);
    int fails = 0;
    const float dt = 1.0f / 25;
    int turns = 0; int8_t face = tank.sh_facing;
    for (float tt = 0; tt < 6; tt += dt) {
        for (int i = 0; i < MAX_FOOD; i++) tank.food[i].alive = false;
        const float px[2] = { tank.sh_x - 4, tank.sh_x + 4 };
        for (int i = 0; i < 2; i++) { food_t *f = &tank.food[i]; f->alive = true; f->x = px[i]; f->y = tank.sh_y - 44; f->age = 1; }
        tank_tick(&tank, dt, advisor_rules);
        if (tank.sh_facing != face) { turns++; face = tank.sh_facing; }
    }
    if (tank.sh_mode != SH_PERCH) { printf("FAIL: sh-pellet-turn: it left its hold (mode %d) - the staging\n", tank.sh_mode); fails++; }
    if (turns > 1) { printf("FAIL: sh-pellet-turn: a pellet on either side out of reach: %d turns in 6 s (it should stay as it is)\n", turns); fails++; }
    else printf("sh-pellet-turn: a pellet on either side out of reach: %d turns in 6 s\n", turns);
    /* one in reach behind it: a turn and the bite */
    for (int i = 0; i < MAX_FOOD; i++) tank.food[i].alive = false;
    const int f0 = tank.sh_facing, eaten = tank.sh_eaten; turns = 0; face = tank.sh_facing;
    for (float tt = 0; tt < 3 && tank.sh_eaten == eaten; tt += dt) {
        food_t *f = &tank.food[0]; f->alive = true; f->x = tank.sh_x - 16.0f * f0; f->y = tank.sh_y - 21; f->age = 1;
        tank_tick(&tank, dt, advisor_rules);
        if (tank.sh_facing != face) { turns++; face = tank.sh_facing; }
    }
    if (tank.sh_eaten == eaten || turns != 1) { printf("FAIL: sh-pellet-turn: a pellet in reach behind it: %d turns, %s\n", turns, tank.sh_eaten == eaten ? "not taken" : "taken"); fails++; }
    else printf("sh-pellet-turn: a pellet in reach behind it: 1 turn, taken\n");
    printf("selftest-sh-pellet-turn: %s\n", fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
/* --selftest-sh-trap-more (0.4.4, the independent read of efc1b813): what --selftest-sh-trap did not stage - three pieces in a
 * row (the castle | coral | volcano overlap on the small worlds; the tree | coral | pumpkin leaves two gaps on all), the pumpkin and the tree, a stack to change with the lane already right, and the two finger calls (the seahorse called by
 * a held finger from behind two close pieces, and a fish by piece_exit, whose bigger box merges pieces up to ~110 px apart).
 * Each case: on its hold (or at the finger, in front) in time, at most 12 turns, and no depth change seen as a pop (he_pops) */
static void sht_stage(const int *items, const int *zs, int n, float gap) {
    tank_init(&tank, 37); tank_new_population(&tank);
    tank.light_override = true; tank.light_on = true; tank.night = false;
    for (int k = 0; k < tank_veg_beds(&tank); k++) tank_veg_set(&tank, k, 0.45f);
    for (int i = 0; i < n; i++) {
        switch (items[i]) {
        case 2: tank.sd_unlocks |= SD_ITEM_CASTLE; tank_castle_place(&tank); break;
        case 3: tank.sd_unlocks |= SD_ITEM_CORAL; tank_coral_place(&tank); break;
        case 4: tank.sd_unlocks |= SD_ITEM_CLUSTER; tank_cluster_place(&tank); break;
        case 8: tank.sd_unlocks |= SD_ITEM_PUMPKIN; tank_pumpkin_place(&tank); break;
        case 9: tank.sd_unlocks |= SD_ITEM_VOLCANO; tank_volcano_place(&tank); break;
        case 12: tank.sd_unlocks |= SD_ITEM_TREE; tank_tree_place(&tank); break;
        }
    }
    float w = gap * (n - 1);
    for (int i = 0; i < n; i++) w += 2 * (tank_piece_half_w(&tank, items[i]) + 4);
    float x = (TANK_FX0 + TANK_FX1) * 0.5f - w * 0.5f;
    for (int i = 0; i < n; i++) { const float h = tank_piece_half_w(&tank, items[i]) + 4; tank_decor_set(&tank, items[i], x + h, zs[i]); x += 2 * h + gap; }
    render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf); render_set_dirty_mask(dirty_buf);
    if (getenv("PT_SH_TRAP_DBG")) { printf("  staged:"); for (int i = 0; i < n; i++) printf(" item %d at %.0f..%.0f", items[i], tank_decor_x(&tank, items[i]) - tank_piece_half_w(&tank, items[i]) - 4, tank_decor_x(&tank, items[i]) + tank_piece_half_w(&tank, items[i]) + 4); printf(" (asked gap %.0f)\n", gap); }
}
static float sht_gap_mid(int a, int b) {   /* the middle of the water between pieces a and b, as placed */
    return ((tank_decor_x(&tank, a) + tank_piece_half_w(&tank, a) + 4) + (tank_decor_x(&tank, b) - tank_piece_half_w(&tank, b) - 4)) * 0.5f;
}
/* the seahorse adrift at x, y: kind 0 = its lane the other one, 1 = its stack the other one (the lane right), 2 = behind the
   pieces in its back lane, called by a held finger at fx, fy */
static bool sht_seahorse(const char *name, float x, float y, int kind, float fx, float fy, float secs) {
    static uint16_t fb[TANK_W * TANK_H]; static tank_t prev, snap;
    tank.sd_unlocks |= SD_ITEM_SEAHORSE;
    tank_seahorse_place(&tank);
    tank.sh_mode = SH_DRIFT; tank.sh_stay = 0; tank.sh_vx = tank.sh_vy = 0; tank.sh_x = x; tank.sh_y = y;
    if (kind == 0) tank.sh_front = !tank.sh_front_want;
    if (kind == 1) { tank.sh_front = tank.sh_front_want; tank.sh_obed = tank.sh_akind == SH_ANCHOR_BLADE ? -1 : 0; }
    if (kind == 2) { tank.sh_front = tank.sh_front_want = false; tank.sh_obed = -1; tank.sh_akind = SH_ANCHOR_NONE; tank.sh_bed = tank.sh_frond = -1; }
    for (int r = 0; r < 2; r++) render_tank(&tank, fb, TANK_W);
    prev = tank;
    int turns = 0, pops = 0, changes = 0; int8_t face = tank.sh_facing; float took = -1;
    const float dt = 1.0f / 25;
    for (float tt = 0; tt < secs; tt += dt) {
        for (int i = 0; i < MAX_FOOD; i++) tank.food[i].alive = false;
        if (kind == 2) tank_touch_hold(&tank, fx, fy);
        tank_tick(&tank, dt, advisor_rules);
        snap = tank; render_tank(&tank, fb, TANK_W);
        pops += he_pops(&prev, &snap, true, name, &changes);
        prev = tank;
        if (kind != 2 && tank.sh_facing != face) { turns++; face = tank.sh_facing; }
        if ((kind == 2 ? tank.sh_hitched : tank.sh_mode == SH_PERCH) && took < 0) { took = tt; break; }
    }
    const bool ok = took >= 0 && turns <= 12 && !pops;
    printf("%s: sh-trap-more %s: %s in %.1f s, %d turns, %d depth changes, %d pops (at %.0f,%.0f)\n", ok ? "ok" : "FAIL", name,
           kind == 2 ? "at the finger" : "on its hold", took, turns, changes, pops, tank.sh_x, tank.sh_y);
    return ok;
}
/* a fish behind two pieces IN FRONT, low in the water between them, called by a held finger in front above */
static bool sht_fish(const char *name, float x, float y, float fx, float fy, float secs) {
    static uint16_t fb[TANK_W * TANK_H]; static tank_t prev, snap;
    for (int i = 0; i < 4; i++) tank_make_fish(&tank, i, i, 0.5f, 0.5f, STAGE_ADULT);
    tank.n_fish = 1;
    fish_t *f = &tank.fish[0];
    progression_set_age(&tank, 0, STAGE_ADULT_AGE + 1);
    f->eaten = 60; f->hunger = 2; f->stress = 1; f->energy = 6; f->trust = 8;
    f->x = x; f->y = y; f->speed = f->target_speed = 0;
    f->gdepth = f->gdepth_want = f->gdepth_rest = FISH_DEPTH_FRONT; f->pdepth = f->pdepth_want = FISH_DEPTH_BEHIND;
    for (int r = 0; r < 2; r++) render_tank(&tank, fb, TANK_W);
    prev = tank;
    int pops = 0, changes = 0; float took = -1;
    const float dt = 1.0f / 25;
    for (float tt = 0; tt < secs; tt += dt) {
        tank_touch_hold(&tank, fx, fy);
        tank_tick(&tank, dt, advisor_rules);
        snap = tank; render_tank(&tank, fb, TANK_W);
        pops += he_pops(&prev, &snap, false, name, &changes);
        prev = tank;
        if (f->gdepth == FISH_DEPTH_FRONT && f->pdepth == FISH_DEPTH_FRONT && tank_dist(f->x, f->y, fx, fy) < 64 + 50 && took < 0) took = tt;
    }
    const bool ok = took >= 0 && !pops;
    printf("%s: sh-trap-more %s: in front by the finger in %.1f s, %d depth changes, %d pops (at %.0f,%.0f, pieces %c)\n", ok ? "ok" : "FAIL", name,
           took, changes, pops, f->x, f->y, "FBT"[f->pdepth % 3]);
    return ok;
}
static int selftest_sh_trap_more(void) {
    int fails = 0;
    const bool old = getenv("PT_SH_TRAP_OLD") != NULL;
    tank_debug_exit_old(old);   /* (the control: 0.4.3's way out) */
    const float lo = TANK_BOT - 80, fy = TANK_BOT - 170;
#ifdef CONFIG_POCKET_TANK_320X240
    /* (this fork) the fish cases' finger, among the pieces: TANK_BOT - 170 is y 70 on this glass, over the tops of all three they
       stage here (the cluster's y 104, the coral's 132, the pumpkin's 142), and a fish behind them swam straight up to it and
       passed with its way out gone. At y 140 the finger stands under the cluster's and the coral's tops, as the 1.8's (y 198)
       stands under the volcano's and the castle's, and the fish has to come out round them; with the finger anywhere from y 130
       to 150 all three fail without the way out, and from y 125 up the three in a row passes without it */
    const float fy_fish = TANK_BOT - 100;
#endif
    { const int it[3] = { 2, 3, 9 }, z[3] = { DECOR_Z_FRONT, DECOR_Z_FRONT, DECOR_Z_FRONT };   /* three in a row: the castle, the coral, the volcano */
      sht_stage(it, z, 3, 12); fails += !sht_seahorse("castle | coral | volcano, in the second gap", sht_gap_mid(3, 9), lo, 0, 0, 0, 60);
      sht_stage(it, z, 3, 12); fails += !sht_seahorse("castle | coral | volcano, in the first gap", sht_gap_mid(2, 3), lo, 0, 0, 0, 60); }
    { const int it[3] = { 4, 3, 9 }, z[3] = { DECOR_Z_FRONT, DECOR_Z_BACK, DECOR_Z_FRONT };
      sht_stage(it, z, 3, 16); fails += !sht_seahorse("cluster | coral behind | volcano", sht_gap_mid(3, 9), lo, 0, 0, 0, 60); }
    { const int it[3] = { 12, 3, 8 }, z[3] = { DECOR_Z_FRONT, DECOR_Z_FRONT, DECOR_Z_FRONT };   /* three small ones in a row: two real gaps on every world */
      sht_stage(it, z, 3, 14); fails += !sht_seahorse("tree | coral | pumpkin, in the second gap", sht_gap_mid(3, 8), lo, 0, 0, 0, 60);
      sht_stage(it, z, 3, 14); fails += !sht_seahorse("tree | coral | pumpkin, in the first gap", sht_gap_mid(12, 3), lo, 0, 0, 0, 60);
      sht_stage(it, z, 3, 14); fails += !sht_seahorse("tree | coral | pumpkin, behind, a held finger", sht_gap_mid(3, 8), lo, 2, sht_gap_mid(12, 3), fy, 30); }
    { const int it[2] = { 12, 8 }, z[2] = { DECOR_Z_FRONT, DECOR_Z_FRONT };                    /* the tree and the pumpkin */
      sht_stage(it, z, 2, 12); fails += !sht_seahorse("tree | pumpkin", sht_gap_mid(12, 8), lo, 0, 0, 0, 60); }
    { const int it[2] = { 12, 9 }, z[2] = { DECOR_Z_FRONT, DECOR_Z_FRONT };
      sht_stage(it, z, 2, 16); fails += !sht_seahorse("tree | volcano", sht_gap_mid(12, 9), lo, 0, 0, 0, 60); }
    { const int it[2] = { 3, 9 }, z[2] = { DECOR_Z_FRONT, DECOR_Z_FRONT };                     /* the stack alone, the trap's own gap */
      sht_stage(it, z, 2, 35); fails += !sht_seahorse("coral | volcano, its stack to change (the lane right)", sht_gap_mid(3, 9), lo, 1, 0, 0, 60);
      sht_stage(it, z, 2, 35); fails += !sht_seahorse("coral | volcano, behind, a held finger", sht_gap_mid(3, 9), lo, 2, sht_gap_mid(3, 9), fy, 30);
#ifdef CONFIG_POCKET_TANK_320X240
      /* (this fork) the 320 px floor: the volcano stands only at x 122..198, its box 192 px wide and its top at y 16, so beside the
         coral it stands 8 px off whatever is asked, and the two reach within 26 px of both glasses with no top to go over - a fish
         behind them has no way out at all (CYD.md, Still open: the volcano at its own spot). The pumpkin stands in for it: the widest
         piece that stands 70 px from the coral here, the pair across the floor as the 1.8's is, the way out over their top. With the
         way out alone taken away for a run (piece_exit returning false) both fail, the fish hidden, where the 1.8's two pass and
         its three in a row fails; tank_debug_hold_emerge_off is no control for it, as it takes the finger's call away too (the
         fish's hold_call) and every case fails whatever the way out does. PT_SH_TRAP_OLD passes both, as it passes the 1.8's */
      { const int ip[2] = { 3, 8 };
        sht_stage(ip, z, 2, 70); fails += !sht_fish("coral | pumpkin 70 px apart, a fish behind, a held finger", sht_gap_mid(3, 8), lo, sht_gap_mid(3, 8), fy_fish, 30);
        sht_stage(ip, z, 2, 40); fails += !sht_fish("coral | pumpkin 40 px apart, a fish behind, a held finger", sht_gap_mid(3, 8), lo, sht_gap_mid(3, 8), fy_fish, 30); } }
#else
      sht_stage(it, z, 2, 70); fails += !sht_fish("coral | volcano 70 px apart, a fish behind, a held finger", sht_gap_mid(3, 9), lo, sht_gap_mid(3, 9), fy, 30);
      sht_stage(it, z, 2, 40); fails += !sht_fish("coral | volcano 40 px apart, a fish behind, a held finger", sht_gap_mid(3, 9), lo, sht_gap_mid(3, 9), fy, 30); }
#endif
    { const int it[3] = { 2, 3, 9 }, z[3] = { DECOR_Z_FRONT, DECOR_Z_FRONT, DECOR_Z_FRONT };
      sht_stage(it, z, 3, 12); fails += !sht_seahorse("castle | coral | volcano, behind, a held finger", sht_gap_mid(3, 9), lo, 2, sht_gap_mid(2, 3), fy, 30);
#ifdef CONFIG_POCKET_TANK_320X240
      /* (this fork) and the full castle is as wide, its top at y 64, where this fish (size 1.12) needs 67 to go over: the three in a
         row are the reef cluster, the coral and the pumpkin, overlapping as the 1.8's three do, the way out over the cluster's top.
         With piece_exit returning false it fails, the fish hidden, as the 1.8's does; PT_SH_TRAP_OLD passes it, as it passes the 1.8's */
      { const int i3[3] = { 4, 3, 8 };
        sht_stage(i3, z, 3, 30); fails += !sht_fish("cluster | coral | pumpkin, a fish behind, a held finger", sht_gap_mid(3, 8), lo, sht_gap_mid(4, 3), fy_fish, 30); } }
#else
      sht_stage(it, z, 3, 30); fails += !sht_fish("castle | coral | volcano, a fish behind, a held finger", sht_gap_mid(3, 9), lo, sht_gap_mid(2, 3), fy, 30); }
#endif
    tank_debug_exit_old(false);
    printf("selftest-sh-trap-more: %s%s (%d failed)\n", fails ? "FAIL" : "PASS", old ? " (the control)" : "", fails);
    return fails ? 1 : 0;
}
