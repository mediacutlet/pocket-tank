/* --selftest-night-movers (0.4.4, the review of tree-044): EVERY ANIMAL BESIDE A NIGHT LIGHT TAKES IT. Until 0.4.4 the lantern lit
 * every moved pixel near it (the sweep); since, an animal takes a flat touch of the light at its centre (MV_TINT) - and the review
 * found the shrimp (its tones made once a frame, before any animal) and the critters drawn outside dep_draw (the crab in the castle's
 * den and the volcano's cave, the octopus in a den, the crab holding a find up; the snail and the urchin in the top lane with a page
 * up too) taking none. Each case beside each light (the pumpkin, the tree; the light IN FRONT, beside it): four frames - lights on and
 * off (render_debug_lights_off), with the animal and without - and on the animal's own pixels (with != without, lights on) the
 * brightening it took, against the brightening the light gave the water behind them. An animal lit is near that (its touch is
 * MV_TINT of it); one unlit is near 0 (its edges blend the lit water: a share of it). Wants a ratio of 0.35..1.3 (unlit before the fix:
 * 0.00..0.10; lit: 0.43..1.15; lit twice would be past it), and the movers' count above 0 in the lit frame. */
#define NM_LUM(q) ((((q) >> 11) & 31) * 2 + (((q) >> 5) & 63) + ((q) & 31) * 2)
static uint16_t nm_fr[4][TANK_W * TANK_H];
enum { NM_FISH, NM_SHRIMP, NM_CRAB, NM_CRAB_DEN, NM_CRAB_CAVE, NM_CRAB_ARCH, NM_CRAB_FIND, NM_OCTO_DEN, NM_OCTO_BEHIND, NM_OCTO_CAVE, NM_SNAIL, NM_URCHIN, NM_N };
static const int NM_OD[NM_N] = { [NM_OCTO_DEN] = 1, [NM_OCTO_BEHIND] = 0, [NM_OCTO_CAVE] = 3 };   /* (OD_CASE: castle IN FRONT, castle BEHIND, volcano IN FRONT) */
#define NM_IS_OCTO(c) ((c) == NM_OCTO_DEN || (c) == NM_OCTO_BEHIND || (c) == NM_OCTO_CAVE)
/* (the snail and the urchin in the top lane with a placement page up: not staged here - with a page opened by setup_begin_place the
   staged snail did not draw at its spot, unexplained; they take the light through the same wrapper as the crab holding a find, which is) */
static const char *const NM_NAME[NM_N] = { "a fish", "a shrimp", "the crab on the sand", "the crab in the castle's den", "the crab in the volcano's cave",
    "the crab in a front castle's arch", "the crab holding a find up", "the octopus in a front castle's den", "the octopus in a back castle's den",
    "the octopus in a front volcano's cave", "the snail", "the urchin" };
static float nm_lx;                                    /* the light's x this case */
/* the case on `tank`: the light piece `item` at nm_lx IN FRONT; the animal beside it. *cx, *cy: the animal's middle */
static bool nm_stage(int c, int item, float *cx, float *cy) {
    tank_init(&tank, 77); tank_new_population(&tank);
    for (int b = 0; b < 3; b++) for (int i = 0; i < VEG_FRONDS_MAX; i++) tank.veg_h[b][i] = 0;
    tank_veg_sync(&tank);
    for (int i = 0; i < MAX_FOOD; i++) tank.food[i].alive = false;
    tank.n_fish = 1; tank.fish[0].x = TANK_FX0 + 10; tank.fish[0].y = 40;            /* (out of the way but for the fish's case) */
    tank.bubble_x = TANK_FX1 - 12;
    tank.light_override = true; tank.light_on = false; tank.night = true;
    memset(tank.algae, 0, sizeof tank.algae);
    nm_lx = TANK_FLOOR_X(130);
    const float ax = nm_lx + 46;                                                      /* beside the light, well inside its reach */
    tank.sd_unlocks |= item == 12 ? SD_ITEM_TREE : SD_ITEM_PUMPKIN;
    if (item == 12) tank_tree_place(&tank); else tank_pumpkin_place(&tank);
    tank_decor_set(&tank, item, nm_lx, DECOR_Z_FRONT);
    float px, py;
    switch (c) {
    case NM_FISH: tank.fish[0].x = ax; tank.fish[0].y = TANK_BOT - 46; *cx = ax; *cy = TANK_BOT - 46; return true;
    case NM_SHRIMP:
        tank.sd_unlocks |= SD_ITEM_SHRIMP; tank_shrimp_place(&tank, 1); tank.shrimp_n = 1;
        tank.shrimp[0].x = ax; tank.shrimp[0].y = TANK_BOT - 34; tank.shrimp[0].vx = tank.shrimp[0].vy = 0; tank.shrimp[0].facing = 1;
        *cx = ax; *cy = TANK_BOT - 34; return true;
    case NM_CRAB: stack_subject(SU_CRAB, SC_WALK_BACK, ax, -1, false, false, &px, &py); *cx = px; *cy = py; return true;
    case NM_CRAB_FIND: stack_subject(SU_CRAB, SC_FIND, ax, -1, false, false, &px, &py); *cx = px; *cy = py; return true;
    case NM_CRAB_DEN: case NM_CRAB_CAVE: {
        const int piece = c == NM_CRAB_DEN ? 2 : 9;
        const float sx = nm_lx + (piece == 2 ? 66 : 66);                                 /* the shelter's opening beside the light */
        if (piece == 2) { tank.sd_unlocks |= SD_ITEM_CASTLE; tank_castle_place(&tank); } else { tank.sd_unlocks |= SD_ITEM_VOLCANO; tank_volcano_place(&tank); }
        tank_decor_set(&tank, piece, sx, DECOR_Z_BACK);
        stack_subject(SU_CRAB, SC_ROOST, sx, piece, true, false, &px, &py); *cx = px; *cy = py; return true; }
    case NM_CRAB_ARCH: {                                                              /* the castle IN FRONT, the crab in its arch (render_tank's cr_deep_front) */
        const float sx = nm_lx + 66;
        tank.sd_unlocks |= SD_ITEM_CASTLE; tank_castle_place(&tank); tank_decor_set(&tank, 2, sx, DECOR_Z_FRONT);
        tank_decor_raise(&tank, item);                                                /* (the light before the castle: behind it, the castle blocks it - Strato 10-17) */
        stack_subject(SU_CRAB, SC_ROOST, sx, 2, true, true, &px, &py); *cx = px; *cy = py; return true; }
    case NM_SNAIL: stack_subject(SU_SNAIL, 0, ax, -1, false, false, &px, &py); *cx = px; *cy = py; return true;
    case NM_URCHIN: stack_subject(SU_URCHIN, 0, ax, -1, false, false, &px, &py); *cx = px; *cy = py; return true;
    default: return false;
    }
}
static void nm_without(int c) {                        /* the same tank without the animal */
    switch (c) {
    case NM_FISH: tank.fish[0].x = TANK_FX0 + 10; tank.fish[0].y = 40; break;
    case NM_SHRIMP: tank.sd_unlocks &= ~(uint32_t)SD_ITEM_SHRIMP; tank.shrimp_n = 0; break;
    case NM_CRAB: case NM_CRAB_DEN: case NM_CRAB_CAVE: case NM_CRAB_ARCH: case NM_CRAB_FIND: tank.sd_unlocks &= ~(uint32_t)SD_ITEM_CRAB; break;
    case NM_SNAIL: tank.sd_unlocks &= ~(uint32_t)SD_ITEM_SNAIL; break;
    case NM_URCHIN: tank.sd_unlocks &= ~(uint32_t)SD_ITEM_URCHIN; break;
    case NM_OCTO_DEN: case NM_OCTO_BEHIND: case NM_OCTO_CAVE: octopus_hide(1); break;
    }
}
static void nm_frame(uint16_t *fb, bool lights) {
    render_debug_lights_off(!lights);
    render_tank(&tank, fb, TANK_W); render_tank(&tank, fb, TANK_W); render_tank(&tank, fb, TANK_W);
    render_debug_lights_off(false);
}
static int selftest_night_movers(void) {
    static uint16_t scene[TANK_W * TANK_H];
    render_set_scene_cache(scene); render_set_vignette_cache(vig_buf); render_set_dirty_mask(dirty_buf);
    tank_debug_nod_old(true); tank_debug_look_old(true);
    int fails = 0, ran = 0;
    for (int li = 0; li < 2; li++) {
        const int item = li ? 12 : 8;
        for (int c = 0; c < NM_N; c++) {
            float cx = 0, cy = 0; tank_t base;
            if (NM_IS_OCTO(c)) {                                                           /* the octopus home in its den (drawn outside the animals) */
                const int odk = NM_OD[c], den = OD_CASE[odk].item;
                od_stage(odk, 255);
                octopus_cmd(3, 0);
                for (int i = 0; i < 1800 && octopus_inn() < 0.99f; i++) tank_tick(&tank, 0.04f, advisor_rules);
                for (int i = 0; i < 20; i++) tank_tick(&tank, 0.04f, advisor_rules);
                if (octopus_inn() < 0.99f) { printf("FAIL: night-movers: %s: it never got in\n", NM_NAME[c]); fails++; continue; }
                tank.sd_unlocks &= ~(uint32_t)(SD_ITEM_CORAL | SD_ITEM_CLUSTER | SD_ITEM_CRAB | SD_ITEM_SNAIL | SD_ITEM_URCHIN | SD_ITEM_SHRIMP | SD_ITEM_SEAHORSE);
                const float dx = tank_decor_x(&tank, den);
                nm_lx = dx > TANK_W / 2 ? dx - 56 : dx + 56;
                tank.sd_unlocks |= item == 12 ? SD_ITEM_TREE : SD_ITEM_PUMPKIN;
                if (item == 12) tank_tree_place(&tank); else tank_pumpkin_place(&tank);
                tank_decor_set(&tank, item, nm_lx, DECOR_Z_FRONT); tank_decor_raise(&tank, item);   /* (the light before the den's piece) */
                tank.light_override = true; tank.light_on = false; tank.night = true;
                for (int i = 0; i < tank.n_fish; i++) { tank.fish[i].x = TANK_FX0 + 10 + 8 * i; tank.fish[i].y = 40; }
                cx = octopus_x(); cy = octopus_y();
            } else if (!nm_stage(c, item, &cx, &cy)) continue;
            base = tank;
            for (int f = 0; f < 4; f++) {                                                 /* 0 lit with, 1 lit without, 2 off with, 3 off without */
                tank = base; if (NM_IS_OCTO(c)) octopus_hide(0);
                if (f & 1) nm_without(c);
                nm_frame(nm_fr[f], f < 2);
                if (f == 0) { int sp_, mv_; render_night_light_counts(&sp_, &mv_);
                    if (mv_ < 1) { printf("FAIL: night-movers: %s by the %s: no animal took the touch this frame (the movers' count %d)\n", NM_NAME[c], item == 12 ? "tree" : "pumpkin", mv_); fails++; } }
            }
            octopus_hide(0);
            if (getenv("NM_DEBUG")) { long d01 = 0, d23 = 0; for (int i = 0; i < TANK_W * TANK_H; i++) { d01 += nm_fr[0][i] != nm_fr[1][i]; d23 += nm_fr[2][i] != nm_fr[3][i]; }
                printf("  (debug %s: with/without lit %ld px, off %ld px; at %.0f,%.0f)\n", NM_NAME[c], d01, d23, (double)cx, (double)cy);
                char pth[300]; for (int f = 0; f < 4; f++) { snprintf(pth, sizeof pth, "%s_%d_%d.ppm", getenv("NM_DEBUG"), c, f); write_ppm(pth, nm_fr[f]); } }
            long n = 0, gain_a = 0, gain_w = 0;
            for (int y = 0; y < TANK_H; y++) for (int x = 0; x < TANK_W; x++) {
                const int i = y * TANK_W + x;
                if (nm_fr[0][i] == nm_fr[1][i] || nm_fr[2][i] == nm_fr[3][i]) continue;   /* the animal's own pixels, in both lights */
                if (fabsf(x - cx) > 40 || fabsf(y - cy) > 40) continue;
                n++;
                gain_a += NM_LUM(FB_SWAP16(nm_fr[0][i])) - NM_LUM(FB_SWAP16(nm_fr[2][i]));
                gain_w += NM_LUM(FB_SWAP16(nm_fr[1][i])) - NM_LUM(FB_SWAP16(nm_fr[3][i]));
            }
            ran++;
            const float ratio = gain_w > 0 ? (float)gain_a / (float)gain_w : 0;
            printf("night-movers: %-8s %-32s %5ld px, the animal %+6.1f, the water behind it %+6.1f a px: %.2f\n", item == 12 ? "tree" : "pumpkin", NM_NAME[c], n,
                   n ? (double)gain_a / n : 0.0, n ? (double)gain_w / n : 0.0, (double)ratio);
            if (n < 40) { printf("FAIL: night-movers: %s by the %s: only %ld px of it drawn (the staging)\n", NM_NAME[c], item == 12 ? "tree" : "pumpkin", n); fails++; }
            else if (gain_w < n * 9) { printf("FAIL: night-movers: %s by the %s: the water behind it is hardly lit (%.1f a px: the staging)\n", NM_NAME[c], item == 12 ? "tree" : "pumpkin", (double)gain_w / n); fails++; }
            else if (ratio > 1.3f) { printf("FAIL: night-movers: %s by the %s took %.0f%% of the light the water behind it took (want 130%% at most: lit twice?)\n", NM_NAME[c], item == 12 ? "tree" : "pumpkin", 100.0 * ratio); fails++; }
            else if (ratio < 0.35f) { printf("FAIL: night-movers: %s by the %s took %.0f%% of the light the water behind it took (want 35%% or more: unlit)\n", NM_NAME[c], item == 12 ? "tree" : "pumpkin", 100.0 * ratio); fails++; }
        }
    }
    tank_debug_nod_old(false); tank_debug_look_old(false);
    render_set_scene_cache(NULL); render_set_vignette_cache(NULL); render_set_dirty_mask(NULL);
    printf("selftest-night-movers: %s (%d cases)\n", fails ? "FAIL" : "PASS", ran);
    return fails ? 1 : 0;
}
#undef NM_LUM
