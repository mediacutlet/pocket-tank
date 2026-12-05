/* r2 STR: NL-1 against main.c's own loading order (firmware/main/main.c ~2600-2790 and the one-shot frame at ~3496).
   --str2-boot <lv 1 LOW|2 MEDIUM|3 HIGH (RENDER_GFX_*)> <prerender 0|1> <noshow 0|1> [frames after]: a boot with the light off by MANUAL (night
   computed by tank_tick, false at the one-shot frame as tank_init leaves it), the pumpkin and the tree in. Prints whether the show
   began, and the scene's sand beside each piece N tank frames after loading ends */
static long g_str2_first[2], g_str2_fin[2]; static int g_str2_began;
static int str2_boot(int lv, int prerender, int noshow, int after_n) {
    static uint16_t fb[TANK_W * TANK_H];
    str_fresh(2028); progression_buy(&tank, 12); own_pumpkin_str();
    tank_decor_set(&tank, 8, TANK_FX0 + TANK_FW * 0.25f, DECOR_Z_BACK); tank_decor_set(&tank, 12, TANK_FX0 + TANK_FW * 0.70f, getenv("PT_STR2_FRONT") ? DECOR_Z_FRONT : DECOR_Z_BACK);
    if (getenv("PT_STR2_NOPK")) tank.sd_unlocks &= ~SD_ITEM_PUMPKIN;
    for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, 0.3f);
    render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf); render_set_dirty_mask(dirty_buf);
    render_set_gfx_level(lv);
    render_set_grass_loop(bs_alloc64, free, 3u << 20); render_grass_loop_lock(88); render_grass_loop_on(true);
    tank.light_override = false; tank.light_auto = false; tank.light_manual_off = true; tank.night = false;
    if (prerender && tank.n_fish > 0) render_tank(&tank, fb, TANK_W);          /* main.c:3496, the stats card's one-shot frame (night not computed yet) */
    const int sy = TANK_BOT - 10, px_ = (int)tank_decor_x(&tank, 8) + PUMPKIN_HALF_W + 10, tx_ = (int)tank_decor_x(&tank, 12) - TREE_HALF_W - 10;
    bool loaded = false, tried = false, began = false; int t0 = -1, after = 0, show_frames = 0, began_fr = -1; float ts = 0; const float dt = 1.0f / 11;
    long first[2] = { -1, -1 }, fin[2] = { -1, -1 };
    for (int fr = 0; fr < 2000 && after < after_n; fr++) {
        tank_tick(&tank, dt, advisor_rules);
        bool loading = false;
        if (!loaded) {
            if (render_grass_loop_warming() || boot_show_on() || (!tried && !tank.night)) {
                if (t0 < 0) t0 = fr;
                loading = fr - t0 < 165;
                if (!loading) loaded = true;
            } else if (t0 >= 0) loaded = true;
        }
        if (!loading && boot_show_on()) boot_show_end();
        if (loading) {
            int baked = render_grass_loop_bake_more(&tank, 2);
            if (baked == 0 && (!boot_show_on() || render_grass_loop_warming())) { render_tank(&tank, fb, TANK_W); if (first[0] < 0) strb_scene(sy, px_, tx_, first); }
            if (!tried && boot_show_ready()) {
                tried = true;
                if (!noshow) { began = boot_show_begin(&tank, getenv("PT_STR2_SWAP") != NULL, bs_alloc64, free); began_fr = fr; }
            }
        } else { render_tank(&tank, fb, TANK_W); if (first[0] < 0) strb_scene(sy, px_, tx_, first); if (loaded || t0 < 0) after++; }
        if (loading && boot_show_on()) {
            int ln = render_grass_loop_n(); show_frames++;
            if (!boot_show_frame(&tank, fb, ts, !render_grass_loop_warming(), ln ? (float)render_grass_loop_ready() / ln : 0)) { boot_show_end(); loaded = true; }
            ts += dt;
        }
    }
    strb_scene(sy, px_, tx_, fin);
    g_str2_first[0] = first[0]; g_str2_first[1] = first[1]; g_str2_fin[0] = fin[0]; g_str2_fin[1] = fin[1]; g_str2_began = began;
    int it[2]; int nl = render_night_lights(it);
    printf("str2 boot lv %d prerender %d noshow %d: night %d, show began %d (frame %d, %d show frames), loading t0 %d; sand by pumpkin %ld -> %ld, by tree %ld -> %ld; lights %d\n",
           lv, prerender, noshow, tank.night, began, began_fr, show_frames, t0, first[0], fin[0], first[1], fin[1], nl);
    render_grass_loop_on(false);
    return 0;
}
/* --str2-edge <prefix>: the tree at either end of the floor, BEHIND and IN FRONT, the seahorse put on its star; a day frame each, and
   where the seahorse's body sits against the glass (TANK_W x TANK_H) */
static int str2_edge(const char *prefix) {
    static uint16_t fb[TANK_W * TANK_H];
    for (int e = 0; e < 4; e++) {
        str_fresh(2031); progression_buy(&tank, 12); progression_buy(&tank, 7);
        for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, 0.4f);
        tank_decor_set(&tank, 12, e & 1 ? 99999.0f : -99999.0f, e & 2 ? DECOR_Z_FRONT : DECOR_Z_BACK);
        render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf); render_set_dirty_mask(dirty_buf);
        bool ok = tank_seahorse_post(&tank, 12, 0);
        for (int k = 0; k < 40; k++) { tank_tick(&tank, 1.0f / 30, advisor_rules); tank.night = false; tank.light_override = true; tank.light_on = true; tank.sh_stay = 100; render_tank(&tank, fb, TANK_W); }
        printf("str2 edge %s %s: tree x %.0f, post %d, seahorse at %.0f,%.0f holding %s (glass %dx%d, floor %.0f..%.0f)\n", e & 1 ? "right" : "left", e & 2 ? "FRONT" : "BEHIND",
               tank_decor_x(&tank, 12), ok, tank.sh_x, tank.sh_y, tank_seahorse_holding(&tank), TANK_W, TANK_H, (double)TANK_FX0, (double)TANK_FX1);
        char path[600]; snprintf(path, sizeof path, "%s_edge%d.ppm", prefix, e); write_ppm(path, fb);
    }
    return 0;
}
/* --str2-posts <grass> <tree 0|1> [hours]: the castle at stage 3 and the coral grown (its two posts) at their default spots, the seahorse,
   grass held at <grass>: holds by what is held (blade / castle / coral / tree / sand), and the time on each */
static int str2_posts(float gh, int tree, int hours) {
    str_fresh(2040 + tree); progression_buy(&tank, 2); tank.castle_stage = 3; progression_buy(&tank, 3); tank.coral_growth = 1.0f; progression_buy(&tank, 7);
    if (tree) progression_buy(&tank, 12);
    if (!tank_crit_in(&tank, SD_ITEM_SEAHORSE)) tank_seahorse_place(&tank);
    for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, gh);
    int holds[5] = { 0 }; double secs[5] = { 0 }; int lk = -1, li = -2; float lx = -1, ly = -1; bool wp = false;
    for (long k = 0; k < (long)hours * 36000; k++) {
        tank_tick(&tank, 0.1f, advisor_rules); tank.night = false; tank.light_override = true; tank.light_on = true;
        if (k % 600 == 0) { for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, gh); tank.coral_growth = 1.0f; }
        const bool p = tank.sh_mode == SH_PERCH && !tank.sh_hitched;
        const int c = tank.sh_akind == SH_ANCHOR_BLADE ? 0 : tank.sh_akind == SH_ANCHOR_POST ? (tank.sh_aitem == 2 ? 1 : tank.sh_aitem == 3 ? 2 : tank.sh_aitem == 12 ? 3 : 4) : 4;
        if (p) secs[c] += 0.1;
        if (p && (!wp || tank.sh_akind != lk || tank.sh_aitem != li || tank.sh_ax != lx || tank.sh_ay != ly)) { holds[c]++; lk = tank.sh_akind; li = tank.sh_aitem; lx = tank.sh_ax; ly = tank.sh_ay; }
        wp = p;
    }
    printf("str2 posts: the topper draw ran %ld times\n", tank_debug_sh_tree_draws());
    double ts = secs[0] + secs[1] + secs[2] + secs[3] + secs[4];
    printf("str2 posts grass %.2f tree %d %dh: holds blade %d castle %d coral %d tree %d other %d; time blade %.0f%% castle %.0f%% coral %.0f%% tree %.0f%%\n", gh, tree, hours,
           holds[0], holds[1], holds[2], holds[3], holds[4], secs[0] / ts * 100, secs[1] / ts * 100, secs[2] / ts * 100, secs[3] / ts * 100);
    return 0;
}
/* --str2-pair <prefix> <item>: <item> and the tree bought the keeper's way (their default spots), the seahorse put on the star; a day frame */
static int str2_pair(const char *prefix, int item) {
    static uint16_t fb[TANK_W * TANK_H];
    str_fresh(2050); progression_buy(&tank, item); progression_buy(&tank, 12); progression_buy(&tank, 7);
    for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, 0.4f);
    render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf); render_set_dirty_mask(dirty_buf);
    bool ok = tank_seahorse_post(&tank, 12, 0);
    for (int k = 0; k < 40; k++) { tank_tick(&tank, 1.0f / 30, advisor_rules); tank.night = false; tank.light_override = true; tank.light_on = true; tank.sh_stay = 100; render_tank(&tank, fb, TANK_W); }
    printf("str2 pair item %d at %.0f z %d, tree at %.0f z %d, seahorse %d at %.0f,%.0f front %d holding %s\n", item, tank_decor_x(&tank, item), tank_decor_z(&tank, item),
           tank_decor_x(&tank, 12), tank_decor_z(&tank, 12), ok, tank.sh_x, tank.sh_y, tank.sh_front, tank_seahorse_holding(&tank));
    char path[600]; snprintf(path, sizeof path, "%s_pair%d.ppm", prefix, item); write_ppm(path, fb);
    return 0;
}

/* --selftest-str2-boot (0.4.4 audit r2, STR; make check on the pocket worlds): NL-1 in main.c's own loading order (the stats card's
   one-shot frame with night still false, then the loop's gate, the loading frame, boot_show_ready), the light off by MANUAL, the
   pumpkin and the tree in, at every GRAPHICS level - each in its own process (fork: no render state carried between levels). The
   scene's sand beside each piece 60 tank frames after the show must keep 3/4 of its glow at the loading frame.
   All three levels asserted always. HIGH (the default) failed on RC9 (STR2-1: the show begins on HIGH too - render_grass_loop_warming()
   is read before the loading frame sets g_gl_dark - and its bake kept no lights); fixed in RC10 (glowfix-044: the lights kept at every
   frame's end), so judged always since (moved out of AUDIT044_FINDINGS at the RC10 merge) */
#include <sys/wait.h>
static int selftest_str2_boot(void) {
#ifdef TANK_P4
    printf("selftest-str2-boot: the big screens begin no show at night (no grass loop; --sbg2-show covers them)\n"); return 0;
#else
    static const char *NAME[4] = { "", "LOW", "MEDIUM", "HIGH" };
    int bad = 0;
    for (int lv = RENDER_GFX_LOW; lv <= RENDER_GFX_HIGH; lv++) {
        fflush(stdout);
        pid_t pid = fork();
        if (pid == 0) {
            str2_boot(lv, 1, 0, 60);
            int r = 0;
            if (!g_str2_began || g_str2_first[0] <= 0 || g_str2_first[1] <= 0 || g_str2_fin[0] < 0) r = 2;        /* (the staging: no show, no glow to keep) */
            else if (g_str2_fin[0] * 4 < g_str2_first[0] * 3 || g_str2_fin[1] * 4 < g_str2_first[1] * 3) r = 1;  /* the glow gone */
            fflush(stdout); _exit(r);
        }
        int st = 0; waitpid(pid, &st, 0);
        const int r = WIFEXITED(st) ? WEXITSTATUS(st) : 3;
        if (r == 2 || r == 3) { printf("FAIL: str2-boot: %s: (the staging) no show began / no glow at the loading frame / the run died (%d)\n", NAME[lv], r); bad++; }
        else if (r == 1) { printf("FAIL: str2-boot: %s: after the boot show at night the pieces' glow is gone from the scene (%s back)\n", NAME[lv], lv == RENDER_GFX_HIGH ? "STR2-1" : "NL-1"); bad++; }
        else printf("str2-boot: %s: the glow kept\n", NAME[lv]);
    }
    printf("selftest-str2-boot: %s\n", bad ? "FAIL" : "PASS");
    return bad ? 1 : 0;
#endif
}
