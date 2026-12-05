/* --keeper-fps-probe [prefix] / --selftest-keeper-panes (0.4.4, Strato 11-29: the keeper page's frame rate on the big screens): the keeper page as the
   port draws it - two framebuffers in turn, render_frame_begin each frame - on each of its panes (a fish, NEW FRY,
   TANK). Per pane: frames kept / drawn whole, the host's ms for render_milestones, the pixels the port turns (the
   moving boxes; a whole frame = the glass). Every kept frame is held against the page drawn whole. The selftest fails a
   pane kept in fewer than 236 of 240 frames (red before 0.4.4: NEW FRY and TANK were drawn whole, every frame). */
static uint16_t kfp_buf[2][TANK_W * TANK_H];
static double kfp_ms(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6; }
static uint16_t kfp_ref[TANK_W * TANK_H];
#ifdef TANK_P4
/* a tank of nf fish (the youngest a fry: GROW's gate); old: the others elders at the largest size a fish reaches (the
   roster's biggest, fully fed: the school's and the rows' boxes at their fullest) */
static void kfp_stage(int nf, bool old) {
    tank_init(&tank, 305); progression_boot(&tank); progression_setup_done(&tank);
    while (tank.n_fish < nf) { progression_force_arrival(&tank); progression_newborn_done(&tank); }
    float big = 0; for (int r = 0; r < tank_roster_count(); r++) big = fmaxf(big, tank_roster_size(r));
    for (int i = 0; i < tank.n_fish; i++) {
        if (i == tank.n_fish - 1) { progression_set_age(&tank, i, 60); continue; }
        if (!old) continue;
        progression_set_age(&tank, i, STAGE_ELDER_AGE + 60 + i * 30);
        tank.fish[i].base_size = big; tank.fish[i].eaten = 60;
    }
    progression_tick(&tank, 0.04f);
    if (old) for (int i = 0; i < tank.n_fish - 1; i++) tank.fish[i].size = big * 1.23f * 1.18f;   /* (apply_growth's elder, fully fed) */
}
static int kfp_run(const char *shot, bool judge, int nf, bool old) {
    int fails = 0;
    extern void render_big_keeper_counts(unsigned *kept, unsigned *whole);
    kfp_stage(nf, old);
    fry_req_t req[FRY_REQ_MAX]; bool staged; int nreq = progression_next_fry(&tank, req, &staged);
    const int nrows = tank.n_fish + (nreq > 0);
    int grow = 0; for (int k = 0; k < nreq; k++) grow += req[k].kind == FRY_REQ_GROW;
    printf("keeper-fps: %d fish (%s), NEW FRY row %s, %d gates, GROW %s\n", tank.n_fish, old ? "elders at full size" : "as they came", nreq > 0 ? "up" : "off", nreq, grow ? "in" : "out");
    const struct { const char *name; int row; } pane[3] = { { "a fish", 0 }, { "NEW FRY", nreq > 0 ? tank.n_fish : -1 }, { "TANK", nrows } };
    int cur = 0;
    for (int p = 0; p < 3; p++) {
        if (pane[p].row < 0) continue;
        render_milestones_leave();
        const int y = 48 + pane[p].row * WL_ROW_H_PROBE + WL_ROW_H_PROBE / 2 + (p == 2 ? 24 : 0);
        render_frame_begin(); render_milestones(&tank, kfp_buf[cur], TANK_W); cur ^= 1;
        (void)render_milestones_tap(&tank, 264 + 150, (float)y);
        unsigned k0, w0, k1, w1; render_big_keeper_counts(&k0, &w0);
        double ms = 0, px = 0; const int N = 240;
        for (int i = 0; i < N; i++) {
            tank.clock += 1.0 / 24;
            render_frame_begin();
            const double a = kfp_ms(); render_milestones(&tank, kfp_buf[cur], TANK_W); ms += kfp_ms() - a; cur ^= 1;
            const short *xy; const int n = render_milestones_changed(&xy);
            render_debug_page_whole(true); render_milestones(&tank, kfp_ref, TANK_W); render_debug_page_whole(false);
            int bad = 0; for (int j = 0; j < TANK_W * TANK_H; j++) bad += kfp_buf[cur ^ 1][j] != kfp_ref[j];
            if (bad) { printf("FAIL: keeper-fps: %s pane, frame %d: the kept frame differs from the whole one in %d px\n", pane[p].name, i, bad); return 1; }
            if (n < 0) px += (double)TANK_W * TANK_H;
            else for (int b = 0; b < n; b++) px += (double)(xy[b * 4 + 2] - xy[b * 4] + 1) * (xy[b * 4 + 3] - xy[b * 4 + 1] + 1);
        }
        render_big_keeper_counts(&k1, &w1);
        if (judge && k1 - k0 < N - 4) { printf("FAIL: keeper-fps: %s pane: only %u of %d frames kept - the whole glass turned every frame\n", pane[p].name, k1 - k0, N); fails++; }
        if (shot) { char path[256]; snprintf(path, sizeof path, "%s_%d.ppm", shot, p); write_ppm(path, kfp_ref); }
        printf("keeper-fps: %-8s pane: %u of %d frames kept, %u whole | render_milestones %.2f ms a frame (host) | %.0f px turned a frame (%.1f%% of the glass)\n",
               pane[p].name, k1 - k0, N, w1 - w0, ms / N, px / N, 100.0 * px / N / (TANK_W * TANK_H));
    }
    return fails;
}
#endif
static int keeper_fps_probe(const char *shot, bool judge) {
#ifdef TANK_P4
    static uint16_t scene[TANK_W * TANK_H];
    setenv("POCKET_TANK_SAVE", "/tmp/pocket-tank-keeper-fps.sav", 1); remove("/tmp/pocket-tank-keeper-fps.sav");
    render_set_scene_cache(scene); render_set_vignette_cache(vig_buf); render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf); render_set_dirty_mask(dirty_buf);
    int fails = 0;
    if (!judge) return kfp_run(shot, false, getenv("PT_KFP_FISH") ? atoi(getenv("PT_KFP_FISH")) : 4, getenv("PT_KFP_OLD") != NULL);
    fails += kfp_run(NULL, true, 4, false);
    fails += kfp_run(NULL, true, POP_CAP, true);          /* (a full tank, its elders at their largest: ten on the big screens, two school rows) */
    printf("selftest-keeper-panes: %s\n", fails ? "FAIL" : "PASS (each pane kept, every kept frame the whole one pixel for pixel; 4 young fish, a full tank of the largest elders)");
    return fails ? 1 : 0;
#else
    (void)shot; (void)judge; printf("keeper-fps: the big screens only\n"); return 0;
#endif
}
