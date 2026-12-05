/* --pk-compare-shot <prefix> (0.4.4, the review of tree-044): A LONE PUMPKIN in fixed scenes, staged the same way in any build
 * that has this file (0.4.3's included - the comparison sheet pumpkin-alone-043-vs-044-<world>.png is made from both): no tick after
 * the staging, every animal, pellet and bubble put where it is drawn. <prefix>_<scene>.ppm.
 *   castle   the pumpkin BEHIND, the castle IN FRONT over it (Strato 10-17: "the castle should block the pumpkin's glow")
 *   grass    the pumpkin BEHIND the grass beds grown (their casts on the sand), a coral IN FRONT beside it
 *   volcano  the pumpkin BEHIND, the volcano IN FRONT beside it
 *   animals  the pumpkin IN FRONT: fish, shrimp, the crab, the snail, the urchin, pellets and bubbles in its light, a coral's crown
 *   day      the animals' scene by day (no light: nothing may change)
 *   crater   the pumpkin IN FRONT beside a volcano BEHIND: its crater's bubbles inside the halo (the re-check of tree-044)
 *   torches  the pumpkin IN FRONT before a castle BEHIND (its torches and windows in the light), the airstone beside it */
static void pkc_base(void) {
    tank_init(&tank, 2024); tank_new_population(&tank);
    for (int i = 0; i < MAX_FOOD; i++) tank.food[i].alive = false;
    memset(tank.algae, 0, sizeof tank.algae);
    for (int b = 0; b < 3; b++) tank_veg_set(&tank, b, 0.30f);
    tank.n_fish = 3;
    for (int i = 0; i < tank.n_fish; i++) { tank.fish[i].x = TANK_FX1 - 40 - 30 * i; tank.fish[i].y = 50 + 20 * i; }
    for (int i = 0; i < MAX_BUBBLE; i++) { tank.bubble[i].x = TANK_FX1 - 14; tank.bubble[i].y = 40 + 9 * i; }
    tank.sd_unlocks |= SD_ITEM_PUMPKIN; tank_pumpkin_place(&tank);
    tank.light_override = true; tank.light_on = false; tank.night = true;
}
static int pk_compare_shot(const char *prefix) {
    static uint16_t fb[TANK_W * TANK_H];
    char path[512];
    render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_dirty_mask(dirty_buf);
    const float F = TANK_FW / 448.0f;
    #define PKC_X(x) (TANK_FX0 + (x) * F)
    for (int s = 0; s < 7; s++) {
        pkc_base();
        const char *name = "?";
        switch (s) {
        case 0: name = "castle";
            tank.sd_unlocks |= SD_ITEM_CASTLE; tank_castle_place(&tank);
            tank_decor_set(&tank, 8, PKC_X(214), DECOR_Z_BACK); tank_decor_set(&tank, 2, PKC_X(236), DECOR_Z_FRONT); tank_decor_raise(&tank, 2);
            break;
        case 1: name = "grass";
            for (int b = 0; b < 3; b++) tank_veg_set(&tank, b, 0.72f);
            tank.sd_unlocks |= SD_ITEM_CORAL; tank_coral_place(&tank); tank.coral_growth = CORAL_FULL;
            tank_decor_set(&tank, 8, PKC_X(170), DECOR_Z_BACK); tank_decor_set(&tank, 3, PKC_X(262), DECOR_Z_FRONT);
            break;
        case 2: name = "volcano";
            tank.sd_unlocks |= SD_ITEM_VOLCANO; tank_volcano_place(&tank);
            tank_decor_set(&tank, 8, PKC_X(170), DECOR_Z_BACK); tank_decor_set(&tank, 9, PKC_X(250), DECOR_Z_FRONT);
            break;
        case 3: case 4: name = s == 3 ? "animals" : "day";
            if (s == 4) { tank.light_on = true; tank.night = false; }
            tank_decor_set(&tank, 8, PKC_X(200), DECOR_Z_FRONT);
            tank.sd_unlocks |= SD_ITEM_CORAL | SD_ITEM_SHRIMP | SD_ITEM_CRAB | SD_ITEM_SNAIL | SD_ITEM_URCHIN;
            tank_coral_place(&tank); tank.coral_growth = CORAL_FULL; tank_decor_set(&tank, 3, PKC_X(300), DECOR_Z_BACK);
            tank.fish[0].x = PKC_X(140); tank.fish[0].y = TANK_BOT - 70;
            tank.fish[1].x = PKC_X(262); tank.fish[1].y = TANK_BOT - 110;
            tank.fish[2].x = PKC_X(220); tank.fish[2].y = TANK_BOT - 150;
            tank_shrimp_place(&tank, 3);
            for (int i = 0; i < 3; i++) { tank.shrimp[i].x = PKC_X(150 + 40 * i); tank.shrimp[i].y = TANK_BOT - 30 - 8 * i; tank.shrimp[i].vx = tank.shrimp[i].vy = 0; tank.shrimp[i].facing = (int8_t)(i & 1 ? -1 : 1); }
            tank_crab_place(&tank); tank.cr_x = PKC_X(252); tank.cr_y = 0; tank.cr_mode = CR_WALK; tank.cr_timer = 999; tank.cr_cave = -1; tank.cr_find = 0; tank.cr_hide = 0; tank.cr_lane_front = false;
            tank.snail_x = PKC_X(124); tank.snail_cell = -1; tank.snail_heading = 0; tank.snail_front = false; tank.snail_dy = 0; tank.snail_y = SNAIL_FLOOR_Y;
            tank_urchin_place(&tank); tank.urchin_x = PKC_X(290); tank.urchin_rest = 999; tank.urchin_front = false; tank.urchin_dy = 0;
            for (int i = 0; i < 3; i++) { tank.food[i].alive = true; tank.food[i].x = PKC_X(176 + 22 * i); tank.food[i].y = TANK_BOT - 90 + 26 * i; tank.food[i].age = 1; }
            for (int i = 0; i < MAX_BUBBLE; i++) { tank.bubble[i].x = PKC_X(232) + (i & 1) * 3; tank.bubble[i].y = TANK_BOT - 40 - 14 * i; }
            break;
        case 5: name = "crater";
            tank.sd_unlocks |= SD_ITEM_VOLCANO; tank_volcano_place(&tank);
            tank_decor_set(&tank, 9, PKC_X(250), DECOR_Z_BACK); tank_decor_set(&tank, 8, PKC_X(196), DECOR_Z_FRONT);
            tank.clock = 7.3;                                                          /* (the crater's bubbles well up the column) */
            break;
        case 6: name = "torches";
            tank.sd_unlocks |= SD_ITEM_CASTLE; tank_castle_place(&tank);
            tank_decor_set(&tank, 2, PKC_X(250), DECOR_Z_BACK); tank_decor_set(&tank, 8, PKC_X(200), DECOR_Z_FRONT);
            tank.bubble_x = PKC_X(150);
            for (int i = 0; i < MAX_BUBBLE; i++) { tank.bubble[i].x = PKC_X(150); tank.bubble[i].y = TANK_BOT - 30 - 12 * i; }
            break;
        }
        render_tank(&tank, fb, TANK_W); render_tank(&tank, fb, TANK_W); render_tank(&tank, fb, TANK_W);
        snprintf(path, sizeof path, "%s_%s.ppm", prefix, name); write_ppm(path, fb);
    }
    #undef PKC_X
    render_set_scene_cache(NULL); render_set_vignette_cache(NULL); render_set_dirty_mask(NULL);
    printf("pk-compare-shot: %s_{castle,grass,volcano,animals,day,crater,torches}.ppm\n", prefix);
    return 0;
}
