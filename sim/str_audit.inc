/* str_audit.inc (0.4.4 audit r1, STR: the festive tree and the night lights x the scene). Probes and measures: --str-audit <prefix>,
   --str-cost, --str-boot, --str-topper, --str-fronds, --str-visitor; selftests: --selftest-light-flip (C, make check), --selftest-boot-show-lights
   (STR-1, make check since r2).  --str-audit <prefix>
   A: the tree bought the keeper's way into a fresh tank (its default spot), alone and with every piece bought too (all at their default
      spots): day and night shots, the tree's box, how many of its pixels share another piece's silhouette, and on the bowl how many lie
      outside the porthole.
   B: the seahorse on the tree's post (the topper), night and day, at the default spot.
   C: the light flipped while the grass loop is half baked (LOW and MEDIUM): the settled frame against the same frame never flipped.
   D: the tree dragged on its placement page at night: frames during the drag and after the drop.
   E: host us per frame, the staged worst tank (every piece, grass grown, shrimp, five/ten fish), the light off: neither lit / tree /
      pumpkin / both, interleaved, 5 rounds of 600 frames. */
#define SD_ITEM_INDEX_SEAHORSE_STR 7   /* (the seahorse's shop item) */
static void str_png(const char *prefix, const char *name, const uint16_t *fb) {
    char p[600]; snprintf(p, sizeof p, "%s_%s.ppm", prefix, name); write_ppm(p, fb);
}
static void str_box(int item, int *x0, int *y0, int *x1, int *y1, int *n) {
    *x0 = TANK_W; *y0 = TANK_H; *x1 = -1; *y1 = -1; *n = 0;
    for (int y = 0; y < TANK_H; y++) for (int x = 0; x < TANK_W; x++) if (render_decor_covers(item, x, y)) {
        (*n)++; if (x < *x0) *x0 = x; if (x > *x1) *x1 = x; if (y < *y0) *y0 = y; if (y > *y1) *y1 = y; }
}
static void str_fresh(uint32_t seed) {
    tank_init(&tank, seed); progression_fresh(&tank); tank_ensure_ids(&tank); progression_setup_done(&tank);
    for (int i = 0; i < MAX_FOOD; i++) tank.food[i].alive = false;
    memset(tank.algae, 0, sizeof tank.algae);
    tank.sd_balance = 20000;
}
static void str_frames(uint16_t *fb, bool night, int n) {
    tank.night = night; tank.light_override = true; tank.light_on = !night;
    for (int k = 0; k < n; k++) { tank_tick(&tank, 1.0f / 30.0f, advisor_rules); tank.night = night; render_tank(&tank, fb, TANK_W); }
}
/* C (--selftest-light-flip, make check on the pocket worlds): the light flipped while the grass loop is half baked, at LOW and MEDIUM, the
   pumpkin and the tree lit by night: the settled frame must be the never-flipped frame, pixel for pixel. Returns the pixels that differ */
static int str_flip(const char *prefix) {
    static uint16_t fb[TANK_W * TANK_H], fb2[TANK_W * TANK_H];
    int total = 0;
    static const int LV[2] = { RENDER_GFX_LOW, RENDER_GFX_MEDIUM };
    for (int q = 0; q < 2; q++) {
        int diff = 0, maxd = 0;
        for (int flip = 0; flip < 2; flip++) {
            tank_init(&tank, 2024); tank_new_population(&tank);
            for (int i = 0; i < MAX_FOOD; i++) tank.food[i].alive = false; memset(tank.algae, 0, sizeof tank.algae);
            tank.sd_unlocks |= SD_ITEM_PUMPKIN | SD_ITEM_TREE; tank_pumpkin_place(&tank); tank_tree_place(&tank);
            float x0, x1; tank_veg_bed(&tank, 2, &x0, &x1, NULL, NULL);
            tank_decor_set(&tank, 8, TANK_FX0 + TANK_FW * 0.15f, DECOR_Z_BACK); tank_decor_set(&tank, 12, (x0 + x1) * 0.5f, DECOR_Z_BACK);
            veg_ragged(&tank, 0, 0.6f); veg_ragged(&tank, 1, 0.5f); veg_ragged(&tank, 2, 0.6f);
            render_set_gfx_level(LV[q]); render_grass_loop_on(false); render_set_grass_loop(nq_alloc64, free, 3u << 20); render_grass_loop_lock(0); render_set_grass_loop_task(true); render_grass_loop_on(true);
            bool night = true;
            for (int f = 0; f < 600; f++) {
                if (flip && f < 300 && f % 7 == 3) night = !night;               /* the light flipped every 7 frames, one slice baked between */
                if (f >= 300) night = true;
                tank.night = night; tank.light_override = true; tank.light_on = !night; tank.clock = 1.0f;
                for (int i = 0; i < tank.n_fish; i++) { tank.fish[i].x = TANK_FX0 + 30 + 40 * i; tank.fish[i].y = 40; }
                render_tank(&tank, fb, TANK_W);
                if (flip && f < 300) render_grass_loop_bake_slice(&tank); else render_grass_loop_bake_more(&tank, 4);
            }
            render_tank(&tank, fb, TANK_W);
            if (!flip) memcpy(fb2, fb, sizeof fb);
            else { for (int i = 0; i < TANK_W * TANK_H; i++) if (fb[i] != fb2[i]) { diff++; uint16_t a = FB_SWAP16(fb[i]), b = FB_SWAP16(fb2[i]); int d = abs((a >> 11) - (b >> 11)); if (d > maxd) maxd = d; } }
            if (prefix) str_png(prefix, q ? (flip ? "C_medium_flipped" : "C_medium_steady") : (flip ? "C_low_flipped" : "C_low_steady"), fb);
            render_grass_loop_on(false); render_set_grass_loop_task(false); render_set_gfx_level(RENDER_GFX_HIGH);
        }
        printf("str C: %s: the light flipped 43 times mid-bake, then settled: %d px differ from the never-flipped frame (red channel up to %d)\n", q ? "MEDIUM" : "LOW", diff, maxd);
        total += diff;
    }
    return total;
}
static int selftest_light_flip(void) {
#ifdef TANK_P4
    printf("selftest-light-flip: the big screens draw the grass live (no loop, no GRAPHICS levels)\n"); return 0;
#else
    render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf);
    const int d = str_flip(NULL);
    if (d) printf("FAIL: light-flip: %d px of the settled frame differ from the never-flipped one\n", d);
    printf("selftest-light-flip: %s\n", d ? "FAIL" : "PASS");
    return d ? 1 : 0;
#endif
}
static int str_audit(const char *prefix) {
    static uint16_t fb[TANK_W * TANK_H];
    render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf);
    render_set_dirty_mask(dirty_buf);
    printf("str: world %d x %d, floor %d..%d, TREE_X_DEFAULT %.1f\n", TANK_W, TANK_H, TANK_FX0, TANK_FX1, (double)TREE_X_DEFAULT);
    /* A */
    for (int all = 0; all < 2; all++) {
        str_fresh(2024);
        if (!progression_buy(&tank, 12)) printf("str A: the tree could not be bought\n");
        if (all) { for (int item = 0; item < SD_ITEM_COUNT; item++) if (item != 12) progression_buy(&tank, item);
                   tank.sd_unlocks |= SD_ITEM_PUMPKIN; tank_pumpkin_place(&tank); tank_decor_raise(&tank, 8); }
        for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, all ? 0.5f : 0.3f);
        str_frames(fb, false, 90); str_png(prefix, all ? "A_all_day" : "A_tree_day", fb);
        int x0, y0, x1, y1, n; str_box(12, &x0, &y0, &x1, &y1, &n);
        printf("str A%s: tree at x %.1f z %d: box x %d..%d y %d..%d, %d px\n", all ? " (every piece)" : "", (double)tank_decor_x(&tank, 12), tank_decor_z(&tank, 12), x0, x1, y0, y1, n);
        if (all) { static const int IT[] = { 0, 2, 3, 4, 8, 9 };
            for (unsigned k = 0; k < sizeof IT / sizeof IT[0]; k++) {
                if (!(tank.sd_unlocks & (1u << 0)) && IT[k] == 0) {}
                int ov = 0; for (int y = 0; y < TANK_H; y++) for (int x = 0; x < TANK_W; x++) ov += render_decor_covers(12, x, y) && render_decor_covers(IT[k], x, y);
                int a0, b0, a1, b1, m; str_box(IT[k], &a0, &b0, &a1, &b1, &m);
                printf("str A: item %d at x %.1f z %d box x %d..%d, %d px; shared with the tree: %d px\n", IT[k], (double)tank_decor_x(&tank, IT[k]), tank_decor_z(&tank, IT[k]), a0, a1, m, ov);
            } }
#ifdef TANK_ROUND
        { int out = 0; const float cx = TANK_W / 2.0f, cy = TANK_H / 2.0f, r = TANK_W / 2.0f;
          for (int y = 0; y < TANK_H; y++) for (int x = 0; x < TANK_W; x++) if (render_decor_covers(12, x, y) && hypotf(x + 0.5f - cx, y + 0.5f - cy) > r) out++;
          printf("str A: the bowl: %d tree px outside the porthole circle\n", out); }
#endif
        str_frames(fb, true, 90); str_png(prefix, all ? "A_all_night" : "A_tree_night", fb);
    }
    /* A2: the tree at the far left and far right of the floor, the light off */
    for (int side = 0; side < 2; side++) {
        str_fresh(2025); progression_buy(&tank, 12);
        tank_decor_set(&tank, 12, side ? 99999.0f : 0.0f, DECOR_Z_FRONT);
        for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, 0.4f);
        str_frames(fb, true, 60); str_png(prefix, side ? "A2_right_night" : "A2_left_night", fb);
        int x0, y0, x1, y1, n; str_box(12, &x0, &y0, &x1, &y1, &n);
        printf("str A2: tree at the %s end x %.1f: box x %d..%d y %d..%d\n", side ? "right" : "left", (double)tank_decor_x(&tank, 12), x0, x1, y0, y1);
    }
    /* B: the topper */
    for (int z = 0; z < 2; z++) {
        str_fresh(2026); progression_buy(&tank, 12); progression_buy(&tank, SD_ITEM_INDEX_SEAHORSE_STR);
        if (!tank_crit_in(&tank, SD_ITEM_SEAHORSE)) tank_seahorse_place(&tank);
        tank_decor_set(&tank, 12, tank_decor_x(&tank, 12), z ? DECOR_Z_FRONT : DECOR_Z_BACK);
        for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, 0.3f);
        bool ok = tank_seahorse_post(&tank, 12, 0); tank.sh_stay = 600;
        for (int night = 0; night < 2; night++) {
            str_frames(fb, night, 40);
            char nm[64]; snprintf(nm, sizeof nm, "B_topper_%s_%s", z ? "front" : "back", night ? "night" : "day"); str_png(prefix, nm, fb);
        }
        printf("str B: topper (%s): post %s, seahorse at %.1f,%.1f mode %d item %d, holding %s; tree x %.1f, star at y %d\n", z ? "IN FRONT" : "BEHIND", ok ? "taken" : "REFUSED",
               (double)tank.sh_x, (double)tank.sh_y, tank.sh_mode, tank.sh_aitem, tank_seahorse_holding(&tank), (double)tank_decor_x(&tank, 12), DECOR_FY(tank_decor_z(&tank, 12)) - 86);
    }
    str_flip(prefix);
    /* D: the tree dragged at night */
    {
        str_fresh(2027); progression_buy(&tank, 12); own_pumpkin_str();
        for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, 0.4f);
        str_frames(fb, true, 30); str_png(prefix, "D_before", fb);
        setup_begin_place(&tank, 12);
        const float y = DECOR_FY_BACK - 40;
        for (int k = 0; k <= 10; k++) { setup_touch(&tank, tank_decor_x(&tank, 12) + 12, y, true); str_frames(fb, true, 2); if (k == 5) str_png(prefix, "D_dragging", fb); }
        setup_touch(&tank, tank_decor_x(&tank, 12), y, false);
        str_frames(fb, true, 4); str_png(prefix, "D_dropped_onpage", fb);
        setup_cancel(&tank);
        str_frames(fb, true, 30); str_png(prefix, "D_after", fb);
        int n; int it[2]; n = render_night_lights(it);
        printf("str D: dragged to x %.1f; after: %d lights (%d %d)\n", (double)tank_decor_x(&tank, 12), n, it[0], n > 1 ? it[1] : -1);
    }
    return 0;
}
/* E: the cost on the staged worst tank (host) */
static int str_cost(void) {
    static uint16_t fb[TANK_W * TANK_H];
    render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf);
    render_set_dirty_mask(dirty_buf);
    static const char *CN[4] = { "neither", "tree", "pumpkin", "both" };
    double tot[4][2] = { { 0 } };
    for (int round = 0; round < 5; round++) for (int cs = 0; cs < 4; cs++) for (int lit = 0; lit < 2; lit++) {
        str_fresh(4242);
        while (tank.n_fish < POP_CAP) { if (tank_add_fish(&tank, 0, 1) < 0) break; tank_ensure_ids(&tank); }
        for (int item = 0; item < SD_ITEM_COUNT; item++) progression_buy(&tank, item);
        tank.sd_unlocks |= SD_ITEM_PUMPKIN; tank_pumpkin_place(&tank);
        tank.castle_stage = CASTLE_STAGES; tank.coral_growth = CORAL_FULL; tank.cluster_growth = CLUSTER_FULL;
        tank_decor_set(&tank, 8, TANK_FX0 + TANK_FW * 0.30f, DECOR_Z_BACK); tank_decor_set(&tank, 12, TANK_FX0 + TANK_FW * 0.62f, DECOR_Z_BACK);
        if (!(cs & 1)) tank.sd_shelved |= SD_ITEM_TREE;
        if (!(cs & 2)) tank.sd_shelved |= SD_ITEM_PUMPKIN;
        for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, 1.0f);
#ifdef TANK_P4
        tank_veg_cap_clamp(&tank);
#endif
        render_debug_lights_off(!lit);
        tank.night = true; tank.light_override = true; tank.light_on = false;
        render_tank(&tank, fb, TANK_W); render_tank(&tank, fb, TANK_W);
        double t0 = now_us();
        for (int k = 0; k < 600; k++) { tank_tick(&tank, 1.0f / 30.0f, advisor_rules); tank.night = true; render_tank(&tank, fb, TANK_W); }
        tot[cs][lit] += (now_us() - t0) / 600;
    }
    render_debug_lights_off(false);
    printf("str E: host us a tick+frame, the staged worst tank (%d fish, every piece, grass at its cap), the light off, 5 rounds x 600 frames interleaved\n", tank.n_fish);
    for (int cs = 0; cs < 4; cs++) printf("str E: %-8s  with its light %7.1f   the piece alone (no light) %7.1f   light's cost %+6.1f   vs neither %+6.1f\n", CN[cs], tot[cs][1] / 5, tot[cs][0] / 5, (tot[cs][1] - tot[cs][0]) / 5, (tot[cs][1] - tot[0][1]) / 5);
    return 0;
}
/* F: THE BOOT SHOW with the light off, the pumpkin and the tree both in the water (a start at night, a MY TANKS swap at night):
   the loading path's tank frame first (main.c: render_tank while the loop cannot bake), then the show. Frames <prefix>_F_NNN.ppm;
   the sand's brightness beside each piece in the show's early frames (before any piece lands) against the bare night */
static long g_strb_load[2] = { -1, -1 }, g_strb_after[2] = { -1, -1 };   /* (the scene's sand beside the pumpkin / the tree: after the loading frame, at the last tank frame) */
static void strb_scene(int sy, int px_, int tx_, long *out) {
    const uint16_t *sc_ = render_scene_buf(NULL); long a_ = 0, b_ = 0;
    if (sc_) for (int dx = -3; dx <= 3; dx++) { uint16_t a = FB_SWAP16(sc_[sy * TANK_W + px_ + dx]), b = FB_SWAP16(sc_[sy * TANK_W + tx_ + dx]);
        a_ += ((a >> 11) << 3) * 30 + (((a >> 5) & 63) << 2) * 59 + ((a & 31) << 3) * 11; b_ += ((b >> 11) << 3) * 30 + (((b >> 5) & 63) << 2) * 59 + ((b & 31) << 3) * 11; }
    out[0] = a_ / 700; out[1] = b_ / 700;
}
static int str_boot(const char *prefix, int which) {
    static uint16_t fb[TANK_W * TANK_H];
    g_strb_load[0] = g_strb_load[1] = g_strb_after[0] = g_strb_after[1] = -1;
    str_fresh(2028); progression_buy(&tank, 12);
    if (which & 1) own_pumpkin_str(); else tank.sd_unlocks &= ~SD_ITEM_PUMPKIN;
    if (!(which & 2)) tank.sd_shelved |= SD_ITEM_TREE;
    tank_decor_set(&tank, 8, TANK_FX0 + TANK_FW * 0.25f, DECOR_Z_BACK); tank_decor_set(&tank, 12, TANK_FX0 + TANK_FW * 0.70f, DECOR_Z_BACK);
    for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, 0.3f);
    render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf); render_set_dirty_mask(dirty_buf);
    render_set_gfx_level(which & 4 ? RENDER_GFX_LOW : which & 8 ? RENDER_GFX_MEDIUM : RENDER_GFX_HIGH);
    render_set_grass_loop(bs_alloc64, free, 3u << 20); render_grass_loop_lock(88); render_grass_loop_on(true);
    tank.night = true; tank.light_override = true; tank.light_on = false;
    char path[600]; int fr = 0, held = 0; bool tried = false; float ts = 0; const float dt = 1.0f / 11;
    const int sy = TANK_BOT - 10, px_ = (int)tank_decor_x(&tank, 8) + PUMPKIN_HALF_W + 10, tx_ = (int)tank_decor_x(&tank, 12) - TREE_HALF_W - 10;
    for (; fr < 300; fr++) {
        tank_tick(&tank, dt, advisor_rules); tank.night = true;
        int baked = render_grass_loop_bake_more(&tank, 2);
        if (baked == 0 && (!boot_show_on() || render_grass_loop_warming())) { render_tank(&tank, fb, TANK_W); if (fr < 2 && g_strb_load[0] < 0) strb_scene(sy, px_, tx_, g_strb_load); if (fr < 2) { const char *WHEN_ = "after the loading frame"; { const uint16_t *sc_ = render_scene_buf(NULL); long a_ = 0, b_ = 0; if (sc_) for (int dx = -3; dx <= 3; dx++) { uint16_t a = FB_SWAP16(sc_[sy * TANK_W + px_ + dx]), b = FB_SWAP16(sc_[sy * TANK_W + tx_ + dx]); a_ += ((a >> 11) << 3) * 30 + (((a >> 5) & 63) << 2) * 59 + ((a & 31) << 3) * 11; b_ += ((b >> 11) << 3) * 30 + (((b >> 5) & 63) << 2) * 59 + ((b & 31) << 3) * 11; } printf("   SCENE %s: sand by the pumpkin %ld, by the tree %ld\n", WHEN_, a_ / 700, b_ / 700); } } }
        if (!tried && !(render_grass_loop_warming() || !tank.night)) { if (fr == 0) printf("str F: no show (the main.c gate: night and the loop not warming)\n"); }
        else if (!tried && boot_show_ready()) { tried = true; if (getenv("PT_STR_NOSHOW")) { held = 1; } else if (!boot_show_begin(&tank, false, bs_alloc64, free)) { printf("str F: no memory\n"); return 1; } printf("str F: the show begins at frame %d\n", fr); { const char *WHEN_ = "after boot_show_begin"; { const uint16_t *sc_ = render_scene_buf(NULL); long a_ = 0, b_ = 0; if (sc_) for (int dx = -3; dx <= 3; dx++) { uint16_t a = FB_SWAP16(sc_[sy * TANK_W + px_ + dx]), b = FB_SWAP16(sc_[sy * TANK_W + tx_ + dx]); a_ += ((a >> 11) << 3) * 30 + (((a >> 5) & 63) << 2) * 59 + ((a & 31) << 3) * 11; b_ += ((b >> 11) << 3) * 30 + (((b >> 5) & 63) << 2) * 59 + ((b & 31) << 3) * 11; } printf("   SCENE %s: sand by the pumpkin %ld, by the tree %ld\n", WHEN_, a_ / 700, b_ / 700); } } }
        if (boot_show_on()) {
            int n = render_grass_loop_n();
            if (!boot_show_frame(&tank, fb, ts, !render_grass_loop_warming(), n ? (float)render_grass_loop_ready() / n : 0)) { boot_show_end(); render_tank(&tank, fb, TANK_W); held = 1; }
            ts += dt;
        } else if (held) { render_tank(&tank, fb, TANK_W); if (++held > (getenv("PT_STR_HOLD") ? atoi(getenv("PT_STR_HOLD")) : 4)) break; }
        else memset(fb, 0, sizeof fb);
        if (tried) {
            long lp = 0, lt = 0; for (int dx = -3; dx <= 3; dx++) { uint16_t a = FB_SWAP16(fb[sy * TANK_W + px_ + dx]), b = FB_SWAP16(fb[sy * TANK_W + tx_ + dx]);
                lp += ((a >> 11) << 3) * 30 + (((a >> 5) & 63) << 2) * 59 + ((a & 31) << 3) * 11; lt += ((b >> 11) << 3) * 30 + (((b >> 5) & 63) << 2) * 59 + ((b & 31) << 3) * 11; }
            if (fr % 3 == 0 || (held && held % 10 == 2)) printf("str F[%d]: frame %3d show t %.2f%s: sand lum beside the pumpkin %ld, beside the tree %ld\n", which, fr, (double)ts, held ? " (the tank)" : "", lp / 700, lt / 700); if (held && held % 10 == 2) { int it_[2]; int nl_ = render_night_lights(it_); printf("   lights %d (%d %d) night %d light_on %d\n", nl_, it_[0], it_[1], tank.night, tank.light_on); }
            if (held) strb_scene(sy, px_, tx_, g_strb_after);
            if (prefix) { snprintf(path, sizeof path, "%s_F%d_%03d.ppm", prefix, which, fr); write_ppm(path, fb); }
        }
    }
    render_grass_loop_on(false);
    return 0;
}
/* --selftest-boot-show-lights (0.4.4 audit r1, STR-1): the boot show at night on MEDIUM with the pumpkin and the tree lit, as main.c's
   loading path plays it; the scene's sand beside each piece after the show against after the loading frame (the scene baked with both
   lights). STR-1 (render_boot_scene_done baked the scene with no light and the signature never saw it: the glow gone for the night) was
   red in r1 and is fixed in RC9 (MEDIUM and LOW): in make check on the pocket worlds since r2. It decides `loading` after the loading
   frame, which main.c does not: --selftest-str2-boot is the main.c-order case, at every GRAPHICS level (STR2-1, HIGH) */
static int selftest_boot_show_lights(void) {
#ifdef TANK_P4
    printf("selftest-boot-show-lights: the big screens have no GRAPHICS levels (no MEDIUM night loop)\n"); return 0;
#else
    setenv("PT_STR_HOLD", "40", 0);
    str_boot(NULL, 1 | 2 | 8);
    printf("boot-show-lights: the sand beside the pumpkin %ld -> %ld, beside the tree %ld -> %ld (after the loading frame -> after the show)\n",
           g_strb_load[0], g_strb_after[0], g_strb_load[1], g_strb_after[1]);
    int bad = 0;
    if (g_strb_load[0] < 0 || g_strb_after[0] < 0) { printf("FAIL: boot-show-lights: (the test) no show / no tank frame after it\n"); bad++; }
    else if (g_strb_after[0] * 4 < g_strb_load[0] * 3 || g_strb_after[1] * 4 < g_strb_load[1] * 3) {
        printf("FAIL: boot-show-lights: (STR-1 back) after the boot show at night the pieces' light is gone from the scene (pumpkin %ld -> %ld, tree %ld -> %ld)\n",
               g_strb_load[0], g_strb_after[0], g_strb_load[1], g_strb_after[1]); bad++; }
    printf("selftest-boot-show-lights: %s\n", bad ? "FAIL" : "PASS");
    return bad;
#endif
}
/* G: how often does the seahorse take the tree's post (the topper)? A tank with the tree at its default spot, the seahorse, the grass at
   `grass` of its height (beds), optional castle; 4 h of the tank's time at 10 ticks a second; the share of time on each kind of hold */
static int str_topper_rate(float grass, int castle) {
    str_fresh(77); progression_buy(&tank, 12); progression_buy(&tank, SD_ITEM_INDEX_SEAHORSE_STR);
    if (castle) progression_buy(&tank, 2);
    if (!tank_crit_in(&tank, SD_ITEM_SEAHORSE)) tank_seahorse_place(&tank);
    for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, grass);
    long tot = 0, on_tree = 0, on_blade = 0, on_post = 0, sand = 0, other = 0; int takes_tree = 0, takes = 0; int last_item = -99, last_kind = -1;
    const long hrs_ = getenv("PT_STR_HOURS") ? atol(getenv("PT_STR_HOURS")) : 4; for (long k = 0; k < hrs_ * 3600 * 10; k++) {
        tank_tick(&tank, 0.1f, advisor_rules);
        if (k % 600 == 0) for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, grass);   /* (held at that height) */
        tot++;
        if (tank.sh_mode == SH_PERCH) {
            if (tank.sh_akind == SH_ANCHOR_POST) { on_post++; if (tank.sh_aitem == 12) on_tree++; }
            else if (tank.sh_akind == SH_ANCHOR_BLADE) on_blade++; else if (tank.sh_akind == SH_ANCHOR_SAND) sand++; else other++;
        } else other++;
        if (tank.sh_akind != last_kind || tank.sh_aitem != last_item) { takes++; if (tank.sh_akind == SH_ANCHOR_POST && tank.sh_aitem == 12) takes_tree++; last_kind = tank.sh_akind; last_item = tank.sh_aitem; }
    }
    printf("str G: grass %.2f%s: %ld h - on the tree %.1f%% (%d of %d holds), other posts %.1f%%, blades %.1f%%, sand %.1f%%, moving %.1f%%\n", (double)grass, castle ? " + the castle" : "", hrs_,
           100.0 * on_tree / tot, takes_tree, takes, 100.0 * (on_post - on_tree) / tot, 100.0 * on_blade / tot, 100.0 * sand / tot, 100.0 * other / tot);
    return 0;
}
/* A3: the grass in front of the tree at its default spot, the light off: (0) the tree alone, (1) + the pumpkin lit far off, (2) + every
   other piece, no pumpkin, (3) every piece and the pumpkin (as A's), (4) the pumpkin alone at the tree's spot. The brightest frond pixel
   above the halo's reach over the tree (rows 180..400 px over its floor line, x within 40 px of it) */
static int str_fronds(const char *prefix, float grass) {
    static uint16_t fb[TANK_W * TANK_H];
    render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf); render_set_dirty_mask(dirty_buf);
    for (int cs = 0; cs < 6; cs++) {
        str_fresh(2024);
        if (cs != 4) progression_buy(&tank, 12);
        if (cs == 2 || cs == 3) for (int item = 0; item < SD_ITEM_COUNT; item++) if (item != 12) progression_buy(&tank, item);
        if (cs == 1 || cs == 3 || cs == 4 || cs == 5) { own_pumpkin_str(); tank_decor_set(&tank, 8, cs == 4 ? TREE_X_DEFAULT : TANK_FX0 + TANK_FW * 0.5f, DECOR_Z_BACK); }
        if (cs == 5) render_debug_lights_off(true);
        for (int b = 0; b < tank_veg_beds(&tank); b++) tank_veg_set(&tank, b, grass);
        for (int i = 0; i < tank.n_fish; i++) { tank.fish[i].x = TANK_FX1 - 40; tank.fish[i].y = 40; }
        tank.night = true; tank.light_override = true; tank.light_on = false;
        for (int k = 0; k < 30; k++) { tank_tick(&tank, 1.0f / 30.0f, advisor_rules); tank.night = true; for (int i = 0; i < tank.n_fish; i++) { tank.fish[i].x = TANK_FX1 - 40; tank.fish[i].y = 40; } render_tank(&tank, fb, TANK_W); }
        render_debug_lights_off(false);
        const int cx = (int)TREE_X_DEFAULT, fy = DECOR_FY_BACK; int best = 0, by = -1, bx = -1; long sum = 0; int n = 0;
        for (int y = fy - 400; y <= fy - 180; y++) { if (y < 0) continue; for (int x = cx - 40; x <= cx + 40; x++) { if (x < 0 || x >= TANK_W) continue;
            uint16_t q = FB_SWAP16(fb[y * TANK_W + x]); int g = ((q >> 5) & 63) << 2; sum += g; n++; if (g > best) { best = g; by = y; bx = x; } } }
        printf("str A3 (grass %.2f) case %d: brightest green over the tree's spot %d at (%d,%d), mean %.1f, lights %d\n", (double)grass, cs, best, bx, by, n ? (double)sum / n : 0.0, render_night_light_item());
        char nm[64]; snprintf(nm, sizeof nm, "A3_g%02d_c%d", (int)(grass * 100), cs); str_png(prefix, nm, fb);
    }
    return 0;
}
/* H: THE MOVERS' TOUCH on a visitor and on a fry: beside the tree (BEHIND, the middle of the floor), the light off - each one's pixels
   lit against the same frame with no light at all (render_debug_lights_off), and the water beside it */
static int str_visitor(const char *prefix) {
    static uint16_t a[TANK_W * TANK_H], b[TANK_W * TANK_H], m0[TANK_W * TANK_H], m1[TANK_W * TANK_H];
    render_set_scene_cache(scene_buf); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf); render_set_dirty_mask(dirty_buf);
    for (int who = 0; who < 3; who++) {   /* 0 our fish, 1 a visitor, 2 a fry */
        str_fresh(91); progression_buy(&tank, 12);
        const float X = TANK_FX0 + TANK_FW * 0.5f; tank_decor_set(&tank, 12, X, DECOR_Z_BACK);
        for (int bb = 0; bb < tank_veg_beds(&tank); bb++) tank_veg_set(&tank, bb, 0.02f);
        int idx = 0;
        if (who == 1) { idx = N_FISH_MAX; tank.fish[idx] = tank.fish[0]; tank.fish[idx].color = 0xffd166; tank.fish[idx].accent = 0x4da3ff; tank.vis_used[0] = true; tank.vis_badge[0] = 2; }
        if (who == 2) { progression_set_age(&tank, 0, 60.0f); }
        tank.night = true; tank.light_override = true; tank.light_on = false;
        uint16_t *out[4] = { a, b, m0, m1 };
        for (int pass = 0; pass < 4; pass++) {   /* lit with it, none with it, lit without it, none without it */
            render_debug_lights_off(pass & 1);
            for (int f = 0; f < 6; f++) {
                for (int i = 0; i < N_FISH_SLOTS; i++) { tank.fish[i].x = TANK_FX0 + 20; tank.fish[i].y = 30; }
                fish_t *fi = &tank.fish[idx];
                fi->x = pass < 2 ? X - 50 : TANK_FX0 + 20; fi->y = pass < 2 ? TANK_BOT - 80 : 30; fi->heading = 0.05f;
                for (int i = 0; i < N_FISH_SLOTS; i++) tank_fish_face(&tank.fish[i]);
                tank.clock = 1.0f; render_tank(&tank, out[pass], TANK_W);
            }
        }
        render_debug_lights_off(false);
        long la = 0, lb = 0; int n = 0; long wa = 0, wb = 0; int wn = 0;
        for (int i = 0; i < TANK_W * TANK_H; i++) {
            const int y = i / TANK_W, x = i % TANK_W;
            if (x < X - 110 || x > X + 10 || y < TANK_BOT - 120 || y > TANK_BOT - 40) continue;
            uint16_t qa = FB_SWAP16(a[i]), qb = FB_SWAP16(b[i]), q0 = FB_SWAP16(m0[i]), q1 = FB_SWAP16(m1[i]);
            int L[4]; uint16_t Q[4] = { qa, qb, q0, q1 };
            for (int k = 0; k < 4; k++) L[k] = ((Q[k] >> 11) << 3) * 30 + (((Q[k] >> 5) & 63) << 2) * 59 + ((Q[k] & 31) << 3) * 11;
            if (a[i] != m0[i]) { la += L[0]; lb += L[1]; n++; }          /* its pixels */
            else { wa += L[2]; wb += L[3]; wn++; }
        }
        printf("str H: %s by the tree: %d px, the animal +%.1f a px with the light, the water beside it +%.1f\n", who == 0 ? "our fish" : who == 1 ? "a visitor" : "a fry",
               n, n ? (la - lb) / 100.0 / n : 0.0, wn ? (wa - wb) / 100.0 / wn : 0.0);
        if (who == 1) { str_png(prefix, "H_visitor_lit", a); str_png(prefix, "H_visitor_none", b); tank.vis_used[0] = false; }
    }
    return 0;
}
