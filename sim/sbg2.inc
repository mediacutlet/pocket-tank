/* --sbg2-show <mode> (0.4.4 audit r2, SBG): THE BOOT SHOW ON A BIG SCREEN x THE NIGHT LIGHTS (NL-1's fix, render_boot_scene_done).
   The big screens have no grass loop: main.c begins the show only by day (!tank.night) and render_boot_scene_done runs at
   boot_show_begin. mode 0: a day start, the show, the tank; then the light off (control). mode 1: a day start on AUTO 5 s - the
   light goes off by itself DURING the show (taps are quiet then). mode 2: a show begun at night (main.c's gate bypassed - the
   precondition the fix's comment names). Each: the scene's sand beside the pumpkin and the tree 30 frames after the light is
   off, against a tank never shown (the same pieces, the light off, 30 frames) */
static int sbg2_show(int mode) {
    static uint16_t fb[TANK_W * TANK_H];
    long ref[2] = { -1, -1 }, got[2] = { -1, -1 };
    for (int pass = 0; pass < 2; pass++) {                 /* pass 0: the reference (no show); pass 1: the case */
        str_fresh(2028); progression_buy(&tank, 12); own_pumpkin_str();
        tank_decor_set(&tank, 8, TANK_FX0 + TANK_FW * 0.25f, DECOR_Z_BACK); tank_decor_set(&tank, 12, TANK_FX0 + TANK_FW * 0.70f, DECOR_Z_BACK);
        for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, 0.3f);
        render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf); render_set_dirty_mask(dirty_buf);
        const int sy = TANK_BOT - 10, px_ = (int)tank_decor_x(&tank, 8) + PUMPKIN_HALF_W + 10, tx_ = (int)tank_decor_x(&tank, 12) - TREE_HALF_W - 10;
        const bool night0 = mode == 2;
        tank.light_override = mode != 1; tank.light_on = !night0; tank.night = night0;
        if (mode == 1) { tank.light_auto = true; tank.light_idle_s = getenv("SBG2_IDLE") ? atoi(getenv("SBG2_IDLE")) : 5; tank.idle_s = 0; }
        const float dt = 1.0f / 11; float ts = 0; int held = 0, dark_at = -1; bool began = false;
        for (int fr = 0; fr < 600; fr++) {
            tank_tick(&tank, dt, advisor_rules);
            if (pass == 0) { if (fr == 0) { tank.light_override = true; tank.light_on = false; } tank.night = true; render_tank(&tank, fb, TANK_W); if (fr > 30) break; continue; }
            if (!began) { render_tank(&tank, fb, TANK_W); if (boot_show_ready()) { began = boot_show_begin(&tank, false, bs_alloc64, free); printf("sbg2[%d]: the show begins at frame %d (night %d), began %d\n", mode, fr, tank.night, began); if (!began) return 1; } continue; }
            if (boot_show_on()) {
                if (!boot_show_frame(&tank, fb, ts, true, 1)) { boot_show_end(); printf("sbg2[%d]: the show ends at %.2f s (night %d)\n", mode, (double)ts, tank.night); render_tank(&tank, fb, TANK_W); held = 1; }
                ts += dt; continue;
            }
            if (mode == 0 && held == 20) { tank.light_on = false; }
            if (tank.night && dark_at < 0) dark_at = fr;
            render_tank(&tank, fb, TANK_W); held++;
            if (dark_at >= 0 && fr - dark_at >= 30) break;
        }
        strb_scene(sy, px_, tx_, pass ? got : ref);
    }
    const bool bad = got[0] * 10 < ref[0] * 9 || got[1] * 10 < ref[1] * 9;
    printf("sbg2[%d]: the scene's sand 30 frames after the light is off - beside the pumpkin %ld (never shown: %ld), the tree %ld (%ld): %s\n",
           mode, got[0], ref[0], got[1], ref[1], bad ? "FAIL: the glow is gone" : "ok");
    return bad;
}
