/* --night-frames <prefix> (0.4.5, THE CHEAPER NIGHT LIGHT - docs/night-lights.md): the proof that a cut to the night lights' drawing
   leaves every pixel where it was. Eight scenes with the lit pieces (the pumpkin, the festive tree) BEHIND and IN FRONT, alone and
   together, the castle IN FRONT of the lantern, a coral, a cluster and the sword plant beside them, the crab walked across both pieces
   (the front slot's guard), the urchin and the snail, the light off and on and switched; then (the blind review's widening) the
   snail, the urchin and the octopus each crossing a pumpkin IN FRONT, and the crab in a front castle's arch (its pixel mask,
   g_dpc_ok) beside a pumpkin raised before the castle; each run 120 frames on the rules advisor:
   every frame's hash on stdout ("nf <scene> <frame> <hash>") and four frames a scene as <prefix>_<scene>_<frame>.ppm. Run the build
   before a cut and after it and diff the two outputs: no line may differ. Deterministic (fixed seeds, fixed steps, no clock read) */
static uint32_t nf_hash(const uint16_t *fb) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < TANK_W * TANK_H; i++) { h ^= fb[i]; h *= 16777619u; }
    return h;
}
static int night_frames(const char *prefix) {
    static uint16_t fb[TANK_W * TANK_H];
    static const char *SN[12] = { "both_back", "both_front", "castle", "pumpkin", "tree", "day", "switch", "mixed", "snail_x", "urchin_x", "octo_x", "crab_arch" };
    const float PX = TANK_FX0 + TANK_FW * 0.28f, TX = TANK_FX0 + TANK_FW * 0.68f;
    render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf);
    render_set_dirty_mask(dirty_buf);
    int frames = 0;
    for (int s = 0; s < 12; s++) {
        tank_init(&tank, 2024 + s); tank_new_population(&tank);
        for (int i = 0; i < MAX_FOOD; i++) tank.food[i].alive = false;
        memset(tank.algae, 0, sizeof tank.algae);
        tank.sd_unlocks |= SD_ITEM_PUMPKIN | SD_ITEM_TREE | SD_ITEM_URCHIN | SD_ITEM_CRAB;
        tank_pumpkin_place(&tank); tank_tree_place(&tank); tank_urchin_place(&tank); tank.cr_variant = (uint8_t)(s % 9); tank_crab_place(&tank);
        const int z = s == 1 ? DECOR_Z_FRONT : DECOR_Z_BACK;
        tank_decor_set(&tank, 8, PX, z); tank_decor_set(&tank, 12, TX, s == 7 ? DECOR_Z_FRONT : z);
        if (s == 2 || s == 7) {                                   /* the castle IN FRONT over the lantern, a coral and a cluster by the tree, the sword plant */
            tank.sd_unlocks |= SD_ITEM_CASTLE | SD_ITEM_CORAL | SD_ITEM_CLUSTER | SD_ITEM_PLANT | SD_ITEM_SNAIL;
            tank_castle_place(&tank); tank_coral_place(&tank); tank_cluster_place(&tank); tank_plant_place(&tank); tank_snail_place(&tank);
            tank_decor_set(&tank, 2, PX + (s == 2 ? 30 : -60), DECOR_Z_FRONT);
            tank_decor_set(&tank, 3, TX - 40, DECOR_Z_FRONT); tank_decor_set(&tank, 4, TX + 50, s == 2 ? DECOR_Z_BACK : DECOR_Z_FRONT);
            tank_decor_set(&tank, 0, PX - 20, DECOR_Z_FRONT); tank_veg_set(&tank, 3, 0.6f);
        }
        veg_ragged(&tank, 0, 0.36f + 0.04f * (s & 1)); veg_ragged(&tank, 1, 0.30f); veg_ragged(&tank, 2, 0.40f);
        if (s == 3) tank.sd_unlocks &= ~(uint32_t)SD_ITEM_TREE;
        if (s == 4) tank.sd_unlocks &= ~(uint32_t)SD_ITEM_PUMPKIN;
        if (s >= 8) {                                             /* the crossings: the pumpkin IN FRONT, the tree BEHIND; only the crosser out of the critters */
            tank.sd_unlocks &= ~(uint32_t)(SD_ITEM_CRAB | SD_ITEM_URCHIN | SD_ITEM_SNAIL);
            tank_decor_set(&tank, 8, PX, DECOR_Z_FRONT);
            if (s == 11) { tank.sd_unlocks |= SD_ITEM_CASTLE; tank_castle_place(&tank); tank_decor_set(&tank, 2, PX + 20, DECOR_Z_FRONT); tank_decor_raise(&tank, 8); }   /* (the castle
                                                                     over the lantern, the lantern ranked above it: its face over the crab in the arch; at frame 60 the castle raised) */
            if (s == 10) { octo_put(255, PX - 90); octopus_think(0); }
        }
        const bool night = s != 5;
        tank.night = night; tank.light_override = true; tank.light_on = !night;
        for (int i = 0; i < 40; i++) tank_tick(&tank, 1.0f / 30.0f, advisor_rules);
        for (int f = 0; f < 120; f++) {
            if (s == 6 && f % 30 == 29) { tank.night = !tank.night; tank.light_on = !tank.night; }
            if (s == 11 && f == 60) tank_decor_raise(&tank, 2);
            tank_tick(&tank, 1.0f / 30.0f, advisor_rules);
            const float sx = PX - 90 + 180 * (float)f / 119.0f;   /* (the crossings: left to right over the lantern) */
            float qx, qy;
            if (s < 8) tank.cr_x = TANK_FX0 + 10 + (TANK_FW - 20) * (float)f / 119.0f;   /* the crab across both pieces: the front slot's guard */
            else if (s == 8 || s == 9) { const int sc = f / 30 & 3; stack_subject(s == 8 ? SU_SNAIL : SU_URCHIN, sc, sx, 8, sc >= 2, true, &qx, &qy); }   /* back lane, front lane, then at the piece's middle */
            else if (s == 10) octopus_debug_put(sx, 1);            /* (set down at each step IN ITS FRONT LANE, before the lantern: its own walk is too slow) */
            else stack_subject(SU_CRAB, f < 60 ? SC_ROOST : SC_SHELTER, PX + 20, 2, true, true, &qx, &qy);   /* (as --selftest-night-movers' crab in a front castle's arch) */
            if (f % 40 < 20) { tank.fish[0].x = PX + (f % 40) * 3 - 30; tank.fish[0].y = TANK_BOT - 70; tank_fish_face(&tank.fish[0]); }
            render_tank(&tank, fb, TANK_W);
            printf("nf %s %03d %08x\n", SN[s], f, nf_hash(fb));
            if (f % 40 == 0 || f == 119) { char path[512]; snprintf(path, sizeof path, "%s_%s_%03d.ppm", prefix, SN[s], f); write_ppm(path, fb); }
            frames++;
        }
        if (s == 10) { printf("nf octo_x ends at x %.1f (the lantern at %.1f)\n", (double)octopus_x(), (double)PX); octopus_proto_set(0, 0, 0, 0, 0, 0); }
    }
    printf("night-frames: %d frames\n", frames);
    return 0;
}
