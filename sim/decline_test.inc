/* DECLINED (0.4.4, Strato 11-25 / 11-28; docs/release-0.4.4.md "Declining a paragon evolution"): NONE on CHOOSE ONE.
 * --decline-page <prefix>: the pictures for his yes (<prefix>_dcl_NN_<what>.ppm): CHOOSE ONE with NONE, a part tried on,
 * NONE OF THESE? and its HOLD half done, KEEP's question beside it (how the two differ), the fish card while it waits and in
 * its last hour. */
static bool dcl_find(int id, float *px, float *py) {   /* a point on the glass whose page hit is `id` (the big screens: at 2x) */
    extern int setup_hit(float x, float y);
    for (int y = 0; y < TANK_H; y += 2) for (int x = 0; x < TANK_W; x += 2) if (setup_hit(x, y) == id) {
        float hx = x + 6, hy = y + 6;
#ifdef TANK_P4
        if (setup_zoomed()) { hx = (hx - PAGE_X) * 2 + (TANK_W - PAGE_W * 2) / 2; hy = (hy - PAGE_Y) * 2 + (TANK_H - PAGE_H * 2) / 2; }
#endif
        *px = hx; *py = hy; return true;
    }
    return false;
}
static void dcl_ready(tank_t *tk, int i) {               /* fish i READY with three, the spin seen */
    fish_t *f = &tk->fish[i];
    progression_set_age(tk, i, EVO_AGE + 60); f->evo = 0; f->evo_wait = 0;
    f->evo_offer = (uint16_t)(EVO_LURE | EVO_WHISKERS << 5 | EVO_BANNER << 10 | EVO_SHOWN);
}
static int decline_page_shot(const char *prefix) {
    static uint16_t fb[TANK_W * TANK_H], scene[TANK_W * TANK_H];
    char path[512]; int n = 0;
#define DS(what) do { snprintf(path, sizeof path, "%s_dcl_%02d_%s.ppm", prefix, n++, what); write_ppm(path, fb); } while (0)
    tank_init(&tank, 2024);
    forms_cast(4);
    tank_veg_set(&tank, 0, 0.5f); tank_veg_set(&tank, 1, 0.4f); tank_veg_set(&tank, 2, 0.5f);
    render_set_scene_cache(scene); render_set_vignette_cache(vig_buf);
    render_set_card_cache(card_buf); render_set_modal_cache(give_buf, gift_buf); render_set_dirty_mask(dirty_buf);
    for (int i = 0; i < 8 * 60; i++) { for (int k = 0; k < tank.n_fish; k++) { tank.fish[k].hunger = 2; tank.fish[k].stress = 1; } tank_tick(&tank, 1.0f / 60.0f, advisor_rules); }
    memset(tank.algae, 0, sizeof tank.algae); tank.night = false;
    fish_t *f = &tank.fish[0];
    snprintf(f->name, sizeof f->name, "MIRA");
    dcl_ready(&tank, 0);
    setup_begin_evolve(&tank, 0);
    if (!setup_is_evolve()) { printf("decline-page: the page did not open\n"); return 1; }
    tank.clock += 1.0;
#define DPAGE(what) do { render_tank(&tank, fb, TANK_W); render_setup(&tank, fb, TANK_W, tank.clock); DS(what); } while (0)
    DPAGE("choose");
    setup_activate(&tank, SETUP_HIT_SLOT0 + 2); DPAGE("choose_tried");
    setup_activate(&tank, SETUP_HIT_NEXT); DPAGE("keep_asked");
    setup_activate(&tank, SETUP_HIT_BACK); tank.clock += 1.0;
    setup_activate(&tank, SETUP_HIT_NONE); DPAGE("none_asked");
    float hx, hy;
    if (!dcl_find(SETUP_HIT_NEXT, &hx, &hy)) { printf("decline-page: no HOLD on the glass\n"); return 1; }
    tank.clock += 1.0;
    for (int k = 0; k <= 5; k++) { setup_touch(&tank, hx, hy, true); tank.clock += 0.05; }
    DPAGE("none_hold_half");
    for (int k = 0; k <= 10 && setup_is_evolve(); k++) { setup_touch(&tank, hx, hy, true); tank.clock += 0.05; }
    setup_touch(&tank, hx, hy, false);
    if (setup_is_evolve() || f->evo_wait <= 0) { printf("decline-page: the HOLD did not decline (page %d, wait %.0f)\n", setup_is_evolve(), f->evo_wait); return 1; }
    printf("decline-page: declined, %.1f awake hours to wait\n", f->evo_wait / 3600);
    (void)setup_take_renamed();
    for (int k = 0; k < 90; k++) { tank_tick(&tank, 1.0f / 60.0f, advisor_rules); render_tank(&tank, fb, TANK_W); }
    DS("tank_waiting");
    render_milestones(&tank, fb, TANK_W); render_milestones_show_fish(&tank, 0); render_milestones(&tank, fb, TANK_W); DS("fishcard_waiting");
    render_milestones_leave();
    f->evo_wait = 1800;                                 /* its last hour: the sparkles again */
    for (int k = 0; k < 90; k++) { tank_tick(&tank, 1.0f / 60.0f, advisor_rules); render_tank(&tank, fb, TANK_W); }
    DS("tank_last_hour");
    render_milestones(&tank, fb, TANK_W); render_milestones_show_fish(&tank, 0); render_milestones(&tank, fb, TANK_W); DS("fishcard_last_hour");
    render_milestones_leave();
#undef DPAGE
#undef DS
    printf("decline-page: wrote %d frames, %s_dcl_*.ppm\n", n, prefix);
    return 0;
}

/* --selftest-decline (0.4.4): the rule. D1 the draw (4..72 h, spread), D2 awake time counts, sleep and next door do not, D3 the
 * sparkle only in its last hour, READY not early, then a fresh three and its READY card, D4 several elders each on its own, D5 the
 * word (pack / unpack, every 0.4.3 word waits for nothing, a wait never reads as a kept part on 0.4.3), the passport carries it,
 * D6 the page (NONE asks, BACK costs nothing, the second ask declines; refused next door / in the doorway). The power cut at each
 * write, restarts and deep sleep: --selftest-pw case N. The touch port's taps and HOLD: --selftest-touch-port (rt_none). */
static int dcl_fails;
#define DC_FAIL(...) do { printf("FAIL: decline: "); printf(__VA_ARGS__); printf("\n"); dcl_fails++; } while (0)
static void dcl_tick(tank_t *tk, int secs) { for (int k = 0; k < secs; k++) { for (int i = 0; i < tk->n_fish; i++) tk->fish[i].hunger = 2; progression_tick(tk, 1.0f); } }
#ifdef CONFIG_POCKET_TANK_320X240
/* D7's frames (this fork): the reveal as a board holds it - two buffers swapped every frame, render_evo_held - with a
   finger at page (px, py), down or not */
static uint16_t dcl_hb[2][TANK_W * TANK_H], dcl_was[2][TANK_W * TANK_H], dcl_ref[TANK_W * TANK_H];
static int dcl_hn;
static void dcl_frame(float px, float py, bool down) {
    render_frame_begin(); tank.clock += 1.0 / 30; pg_touch(px, py, down);
    render_evo_held(&tank, dcl_hb[++dcl_hn & 1], TANK_W, tank.clock);
}
/* n frames with nothing new on the page: none draws it whole, nothing outside its moving boxes changes in either buffer, and
   then the held page is the page drawn whole at the same clock (--selftest-evo-kept's K2 and K3, for NONE's page) */
static void dcl_held(const char *what, int n, float px, float py, bool down) {
    dcl_frame(px, py, down); dcl_frame(px, py, down);         /* (a change just made: each buffer drawn whole once) */
    memcpy(dcl_was, dcl_hb, sizeof dcl_was);
    int b0, w0, b1, w1; render_evo_held_counts(&b0, &w0);
    for (int k = 0; k < n; k++) dcl_frame(px, py, down);
    render_evo_held_counts(&b1, &w1);
    if (w1 != w0 || b1 != b0 + n) DC_FAIL("D7: %s: %d frames drew the page whole %d times, the boxes alone %d (want 0, %d)", what, n, w1 - w0, b1 - b0, n);
    int bx[SETUP_EVO_BANDS][4]; const int nb = setup_evo_bands(&tank, bx);
    int out = 0, ox = 0, oy = 0;
    for (int j = 0; j < 2; j++) for (int y = 0; y < TANK_H; y++) for (int x = 0; x < TANK_W; x++) {
        if (dcl_hb[j][y * TANK_W + x] == dcl_was[j][y * TANK_W + x]) continue;
        bool in = false;
        for (int i = 0; i < nb && !in; i++) in = x - PAGE_X >= bx[i][0] && x - PAGE_X <= bx[i][2] && y - PAGE_Y >= bx[i][1] && y - PAGE_Y <= bx[i][3];
        if (!in && !out++) { ox = x; oy = y; }
    }
    if (out) DC_FAIL("D7: %s: %d px outside the moving boxes changed (first at %d,%d)", what, out, ox, oy);
    render_setup(&tank, dcl_ref, TANK_W, tank.clock);        /* (a buffer nobody keeps: the page whole, at this clock) */
    int d = 0, fx = 0, fy = 0;
    for (int i = 0; i < TANK_W * TANK_H; i++) if (dcl_hb[dcl_hn & 1][i] != dcl_ref[i]) { if (!d) { fx = i % TANK_W; fy = i / TANK_W; } d++; }
    if (d) DC_FAIL("D7: %s: the held page differs from the page drawn whole at the same clock (%d px, first at %d,%d)", what, d, fx, fy);
    dcl_frame(px, py, down); dcl_frame(px, py, down);         /* (the reference draw spoiled both kept buffers: each drawn whole again) */
}
#endif
static int selftest_decline(void) {
    dcl_fails = 0;
    shelf_wipe(); shelf_reboot();
    tank_init(&tank, 4404); forms_cast(4);
    tank.night = false; tank.light_on = true;
    for (int i = 0; i < tank.n_fish; i++) { tank.fish[i].hunger = 2; tank.fish[i].evo = 0; tank.fish[i].evo_offer = 0; tank.fish[i].evo_wait = 0; }
    fish_t *f = &tank.fish[0];
    /* D1: the draw */
    double lo = 1e9, hi = 0, sum = 0; int under8 = 0, over68 = 0; const int N = 2000;
    for (int k = 0; k < N; k++) {
        dcl_ready(&tank, 0);
        if (progression_evo_decline(&tank, 0) != true) { DC_FAIL("D1: decline refused on a READY fish"); break; }
        const double w = f->evo_wait;
        if (w < EVO_DECLINE_MIN_S || w > EVO_DECLINE_MAX_S || f->evo_offer || f->evo || tank_evo_ready(f)) DC_FAIL("D1: drew %.0f s, offer %04x, evo %d", w, f->evo_offer, f->evo);
        lo = fmin(lo, w); hi = fmax(hi, w); sum += w; under8 += w < 8 * 3600; over68 += w > 68 * 3600;
    }
    printf("decline D1: %d draws: %.2f..%.2f h, mean %.1f h (uniform 4..72: 38), %d under 8 h, %d over 68 h (each ~%d)\n", N, lo / 3600, hi / 3600, sum / N / 3600, under8, over68, N * 4 / 68);
    if (lo > 4.5 * 3600 || hi < 71.5 * 3600 || fabs(sum / N / 3600 - 38) > 2.5 || under8 < N / 34 || over68 < N / 34) DC_FAIL("D1: the draw is not 4..72 h uniform");
    f->evo_wait = 0; f->evo_offer = 0;
    if (progression_evo_decline(&tank, 0) || f->evo_wait) DC_FAIL("D1: a fish that is not READY was declined");
    dcl_ready(&tank, 0); f->away = true;
    if (progression_evo_decline(&tank, 0) || f->evo_wait) DC_FAIL("D1: declined next door");
    f->away = false; f->door = DOOR_PASSING;
    if (progression_evo_decline(&tank, 0) || f->evo_wait) DC_FAIL("D1: declined in the doorway");
    f->door = DOOR_NONE;
    /* D2 + D3: the clock, the sparkle, the re-offer */
    notice_sync(&tank);
    dcl_ready(&tank, 0); progression_evo_decline(&tank, 0);
    f->evo_wait = 2 * 3600 + 30;
    dcl_tick(&tank, 600);
    if (fabs(f->evo_wait - (2 * 3600 + 30 - 600)) > 0.5) DC_FAIL("D2: ten awake minutes took %.1f s off", 2 * 3600 + 30 - f->evo_wait);
    double w0 = f->evo_wait;
    progression_slept(&tank, 6 * 3600.0f);
    if (f->evo_wait != w0) DC_FAIL("D2: six hours of sleep took %.1f s off", w0 - f->evo_wait);
    tank.night = true; dcl_tick(&tank, 60); tank.night = false;          /* the light off: still awake time (the 120-hour rule's clock) */
    if (fabs(w0 - 60 - f->evo_wait) > 0.5) DC_FAIL("D2: a dark awake minute took %.1f s off, want 60", w0 - f->evo_wait);
    w0 = f->evo_wait; f->away = true; dcl_tick(&tank, 120); f->away = false;
    if (f->evo_wait != w0) DC_FAIL("D2: two minutes next door took %.1f s off", w0 - f->evo_wait);
    if (progression_evo_sparkle(&tank, 0) || tank_evo_ready(f)) DC_FAIL("D3: %.0f s before the offer: sparkle %d, ready %d", f->evo_wait, progression_evo_sparkle(&tank, 0), tank_evo_ready(f));
    int spk = -1, rdy = -1, card = -1; const double start = f->evo_wait;
    for (int s = 0; s < (int)start + 5 && rdy < 0; s++) {
        dcl_tick(&tank, 1); notice_tick(&tank, 1.0f, false);
        if (spk < 0 && progression_evo_sparkle(&tank, 0)) spk = s;
        if (tank_evo_ready(f)) rdy = s;
        const notice_t *nt = notice_current();
        if (card < 0 && nt && nt->kind == NOTICE_EVOLVE && nt->fish == 0) card = s;
    }
    for (int s = 0; s < 30 && card < 0; s++) { dcl_tick(&tank, 1); notice_tick(&tank, 1.0f, false); const notice_t *nt = notice_current(); if (nt && nt->kind == NOTICE_EVOLVE && nt->fish == 0) card = rdy + s; }
    printf("decline D3: %.0f s left: sparkles from %d s (want %.0f), offered at %d s, its READY card at %d s; the three %d %d %d\n",
           start, spk, start - EVO_SPARKLE_S, rdy, card, evo_offer_at(f->evo_offer, 0), evo_offer_at(f->evo_offer, 1), evo_offer_at(f->evo_offer, 2));
    if (spk < (int)(start - EVO_SPARKLE_S) - 1 || spk > (int)(start - EVO_SPARKLE_S) + 1) DC_FAIL("D3: the sparkle came at %d s, want its last hour (%.0f)", spk, start - EVO_SPARKLE_S);
    if (rdy < (int)start - 1 || rdy > (int)start + 1) DC_FAIL("D3: offered again at %d s, want %.0f", rdy, start);
    if (card < rdy) DC_FAIL("D3: the READY card came at %d s, before the offer (%d) or never", card, rdy);
    if (!tank_evo_ready(f) || (f->evo_offer & EVO_SHOWN) || f->evo_wait) DC_FAIL("D3: the re-offer: ready %d, shown %d, wait %.0f - want three new, the spin to play", tank_evo_ready(f), !!(f->evo_offer & EVO_SHOWN), f->evo_wait);
    {   int differ = 0;                                     /* a fresh roll: over many declines, not always the old three */
        for (int k = 0; k < 40; k++) { const uint16_t was = f->evo_offer & 0x7fff; f->evo_offer |= EVO_SHOWN; progression_evo_decline(&tank, 0); f->evo_wait = 1; dcl_tick(&tank, 1); dcl_tick(&tank, 1); differ += (f->evo_offer & 0x7fff) != was; }
        if (differ < 30) DC_FAIL("D3: the re-offer is a fresh roll only %d of 40 times", differ);
    }
    {   /* the READY card queued when the keeper declines (opened from the fish card) is not said */
        notice_sync(&tank); dcl_ready(&tank, 1); f = &tank.fish[0];
        tank.fish[1].evo_offer &= (uint16_t)~EVO_SHOWN; notice_tick(&tank, 0.1f, true);   /* (blocked: queued, not up) */
        progression_evo_decline(&tank, 1);
        int said = 0; for (int s = 0; s < 40; s++) { notice_tick(&tank, 1.0f, false); const notice_t *nt = notice_current(); said += nt && nt->kind == NOTICE_EVOLVE && nt->fish == 1; }
        if (said) DC_FAIL("D3: a READY card queued before NONE came up after it");
        tank.fish[1].evo_wait = 0; tank.fish[1].evo_offer = 0; tank.fish[1].evo = EVO_LURE;
    }
    /* D4: several elders, each on its own */
    for (int i = 0; i < 3; i++) { dcl_ready(&tank, i); tank.fish[i].evo = 0; }
    progression_evo_decline(&tank, 0); progression_evo_decline(&tank, 1);
    tank.fish[0].evo_wait = 600; tank.fish[1].evo_wait = 7200;
    dcl_tick(&tank, 700);
    if (!tank_evo_ready(&tank.fish[0]) || tank_evo_ready(&tank.fish[1]) || progression_evo_sparkle(&tank, 1) || !tank_evo_ready(&tank.fish[2]))
        DC_FAIL("D4: after 700 s: 0 ready %d (want 1), 1 ready %d sparkle %d (want 0, 0), 2 ready %d (never declined: want 1)",
                tank_evo_ready(&tank.fish[0]), tank_evo_ready(&tank.fish[1]), progression_evo_sparkle(&tank, 1), tank_evo_ready(&tank.fish[2]));
    if (fabs(tank.fish[1].evo_wait - 6500) > 1) DC_FAIL("D4: the second fish's wait %.0f, want 6500", tank.fish[1].evo_wait);
    /* D5: the word */
    {   fish_t a = tank.fish[2], b;
        for (int n = 1; n <= EVO_WAIT_STEPS_MAX; n++) {
            a.evo = 0; a.evo_offer = 0; a.evo_wait = n * (double)EVO_WAIT_STEP_S - 0.5;
            const uint16_t w = tank_evo_pack(&a); b = a; tank_evo_unpack(&b, w);
            if (b.evo_wait != n * (double)EVO_WAIT_STEP_S || b.evo || b.evo_offer) { DC_FAIL("D5: %.1f s packed %04x read back %.0f s (evo %d offer %04x)", a.evo_wait, w, b.evo_wait, b.evo, b.evo_offer); break; }
            if ((w >> 5 & 31) == 31 && (w >> 10 & 31) == 31) { DC_FAIL("D5: the wait word %04x reads as a kept part on 0.4.3", w); break; }
            if (w & EVO_SHOWN) { DC_FAIL("D5: the wait word %04x has the shown bit", w); break; }
        }
        a.evo_wait = 0.4; b = a; tank_evo_unpack(&b, tank_evo_pack(&a)); if (b.evo_wait != EVO_WAIT_STEP_S) DC_FAIL("D5: 0.4 s left read back as %.1f s (a wait never ends at a restart)", b.evo_wait);
        a.evo_wait = 80 * 3600.0; b = a; tank_evo_unpack(&b, tank_evo_pack(&a)); if (b.evo_wait != EVO_WAIT_STEPS_MAX * (double)EVO_WAIT_STEP_S) DC_FAIL("D5: 80 h read back as %.0f s", b.evo_wait);
        int bad = 0;                                         /* every word a 0.4.3 build can write (or anything without the mark) waits for nothing */
        for (uint32_t w = 0; w <= 0xffff; w++) { if ((w & 31) == EVO_WAIT_MARK && !(w & EVO_SHOWN)) continue; b = a; b.evo_wait = 99; tank_evo_unpack(&b, (uint16_t)w); bad += b.evo_wait != 0; }
        if (bad) DC_FAIL("D5: %d words with no wait mark read back a wait", bad);
        a.evo = EVO_LURE; a.evo_wait = 3600; if (tank_evo_pack(&a) != (uint16_t)(EVO_LURE | 31u << 5 | 31u << 10)) DC_FAIL("D5: a paragon's word changed");
        /* the passport carries it: a fish given while it waits waits there too */
        a = tank.fish[1]; a.evo = 0; a.evo_offer = 0; a.evo_wait = 5 * 3600 + 17;
        passport_t pp, qq; uint8_t buf[200];
        passport_from_fish(&pp, &a, 0x1234u, (float)EVO_AGE + 99); const int n = passport_write(&pp, buf, sizeof buf);
        if (!passport_read(&qq, buf, n)) DC_FAIL("D5: the passport of a waiting fish did not read");
        else { fish_t g; memset(&g, 0, sizeof g); g.stage = STAGE_ELDER; passport_to_fish(&qq, &g);
               if (g.evo_wait != 5 * 3600 + 300 || g.evo || g.evo_offer) DC_FAIL("D5: through the passport the wait is %.0f s (want 18300), evo %d offer %04x", g.evo_wait, g.evo, g.evo_offer); }
        tank_evo_unpack(&b, (uint16_t)(EVO_WAIT_MARK | 40 << 5)); b.stage = STAGE_ADULT; tank_evo_fit(&b);
        if (b.evo_wait) DC_FAIL("D5: an adult kept a wait (%.0f)", b.evo_wait);
    }
    /* D6: the page */
    for (int i = 0; i < tank.n_fish; i++) { tank.fish[i].evo_wait = 0; }
    f = &tank.fish[0]; dcl_ready(&tank, 0);
    const uint16_t three = f->evo_offer;
    (void)setup_take_renamed();
    setup_begin_evolve(&tank, 0); if (!setup_is_evolve()) DC_FAIL("D6: the page did not open");
    tank.clock += 1;
    setup_activate(&tank, SETUP_HIT_NONE);
    if (setup_evo_phase(&tank) != SETUP_EVO_KEEP || f->evo_wait) DC_FAIL("D6: NONE: phase %d, wait %.0f - want the question, no wait", setup_evo_phase(&tank), f->evo_wait);
    setup_activate(&tank, SETUP_HIT_BACK);                   /* BACK */
    if (setup_evo_phase(&tank) != SETUP_EVO_CHOOSE || f->evo_offer != three || f->evo_wait) DC_FAIL("D6: BACK: phase %d offer %04x (was %04x) wait %.0f", setup_evo_phase(&tank), f->evo_offer, three, f->evo_wait);
    {   /* (integration review) NONE answers over its whole face: its edge pixels, corners included; LATER's and KEEP THIS's own
           edge pixels stay theirs; the gaps split 3 + 3 */
        /* (this fork: the probes stand at evo_hit's slops through UI(), upstream's 9, 3 and 4 px on its boards - the labels'
           3 px are theirs. On a 320 x 240 board NONE's slop is UI(10), 7 px, above and below, and the gaps are UI(6), 4 px, split
           2 + 2: upstream's 9 px fell on a tile above NONE and on nothing below it, its 3 px to the side on LATER and KEEP THIS) */
        const float cy = EVP_BTN_Y + EVP_BTN_H / 2, x0 = EVP_NONE_X, x1 = EVP_NONE_X + EVP_NONE_W - 1, y0 = EVP_BTN_Y, y1 = EVP_BTN_Y + EVP_BTN_H - 1;
        const struct { float x, y; int want; const char *what; } hp[] = {
            { x0, cy, SETUP_HIT_NONE, "NONE's left edge" }, { x1, cy, SETUP_HIT_NONE, "NONE's right edge" },
            { x0, y0, SETUP_HIT_NONE, "NONE's top left" }, { x1, y1, SETUP_HIT_NONE, "NONE's bottom right" },
            { x0, y0 - (UI(10) - 1), SETUP_HIT_NONE, "just above NONE" }, { x1, y1 + (UI(10) - 1), SETUP_HIT_NONE, "just below NONE" },
            { x0 - UI(6) / 2, cy, SETUP_HIT_NONE, "NONE's 3 px left" }, { x1 + UI(6) / 2, cy, SETUP_HIT_NONE, "NONE's 3 px right" },
            { x0 - UI(6) / 2 - 1, cy, SETUP_HIT_BACK, "the gap's LATER half" }, { x1 + UI(6) / 2 + 1, cy, SETUP_HIT_NEXT, "the gap's KEEP half" },
            { EVP_BACK_X + EVP_BACK_W - 1, cy, SETUP_HIT_BACK, "LATER's right edge" }, { EVP_KEEP_X, cy, SETUP_HIT_NEXT, "KEEP THIS's left edge" },
#ifdef CONFIG_POCKET_TANK_320X240
            /* (this fork) a tile's last row is the tile's: the buttons stand UI(10) under the tiles (render.h), so LATER's, NONE's
               and KEEP THIS's slop above ends at the tiles' foot, as upstream's 10 px does on its boards. At UI(278) the buttons
               stood a row higher, and their slop took that row */
            { EVP_TILE_X(0) + EVP_TILE_W / 2, EVP_TILE_Y + EVP_TILE_H - 1, SETUP_HIT_SLOT0, "the left tile's last row, over LATER" },
            { EVP_NONE_X + EVP_NONE_W / 2, EVP_TILE_Y + EVP_TILE_H - 1, SETUP_HIT_SLOT0 + 1, "the middle tile's last row, over NONE" },
            { EVP_TILE_X(2) + EVP_TILE_W / 2, EVP_TILE_Y + EVP_TILE_H - 1, SETUP_HIT_SLOT0 + 2, "the right tile's last row, over KEEP THIS" },
#endif
        };
        for (unsigned k = 0; k < sizeof hp / sizeof hp[0]; k++) {
            const int got = setup_hit(PAGE_X + hp[k].x, PAGE_Y + hp[k].y);
            if (got != hp[k].want) DC_FAIL("D6: a tap on %s (page x %.0f y %.0f) answered %d, want %d", hp[k].what, hp[k].x, hp[k].y, got, hp[k].want);
        }
    }
    setup_activate(&tank, SETUP_HIT_SLOT0 + 1); setup_activate(&tank, SETUP_HIT_NONE);   /* a part tried on, then NONE: still none */
    if (setup_hit(PAGE_X + EVP_NONE_X, PAGE_Y + EVP_BTN_Y + EVP_BTN_H / 2) == SETUP_HIT_NONE) DC_FAIL("D6: NONE still answered under NONE OF THESE?");
    setup_activate(&tank, SETUP_HIT_NEXT);
    if (setup_active() || f->evo || f->evo_offer || f->evo_wait < EVO_DECLINE_MIN_S || tank_evo_ready(f)) DC_FAIL("D6: NONE's second ask: page %d, evo %d, offer %04x, wait %.0f", setup_active(), f->evo, f->evo_offer, f->evo_wait);
    (void)setup_take_renamed();
    setup_begin_evolve(&tank, 0); if (setup_active()) DC_FAIL("D6: the page opened for a fish that waits");
    f->evo_wait = 0; dcl_ready(&tank, 0);
    setup_begin_evolve(&tank, 0); tank.clock += 1; f->away = true;
    setup_activate(&tank, SETUP_HIT_NONE); setup_activate(&tank, SETUP_HIT_NEXT);
    if (f->evo_wait) DC_FAIL("D6: declined next door");
    f->away = false; setup_cancel(&tank); (void)setup_take_renamed();
#ifdef CONFIG_POCKET_TANK_320X240
    {   /* D7 (this fork): NONE's page held as the boards hold the reveal (render_evo_held) - NONE pressed and held on CHOOSE ONE,
           NONE OF THESE? at rest, its HOLD held part way and full in the doorway, BACK to CHOOSE ONE: each frame draws inside
           the moving boxes alone, and leaves nothing the page drawn whole does not have. --selftest-evo-kept holds KEEP's
           question so (K2, K3, K9); NONE's has words, BACK and a bare fish of its own, in boxes render.h's 320 x 240 block
           places */
        const float nx = EVP_NONE_X + EVP_NONE_W / 2, kx = EVP_KEEP_X + EVP_KEEP_W / 2, bx = EVP_BACK_X + EVP_BACK_W / 2, by = EVP_BTN_Y + EVP_BTN_H / 2;
        f->evo_wait = 0; dcl_ready(&tank, 0);
        setup_begin_evolve(&tank, 0); tank.clock += 1;
        if (setup_evo_phase(&tank) != SETUP_EVO_CHOOSE) DC_FAIL("D7: CHOOSE ONE is not up (phase %d)", setup_evo_phase(&tank));
        tank.clock += 0.3; dcl_held("NONE held down on CHOOSE ONE", 12, nx, by, true);
        dcl_frame(nx, by, false);                                                   /* (let go on NONE: its question) */
        if (setup_evo_phase(&tank) != SETUP_EVO_KEEP) DC_FAIL("D7: NONE let go: phase %d, want its question", setup_evo_phase(&tank));
        dcl_held("NONE OF THESE? at rest", 12, 0, 0, false);
        tank.clock += 0.3; dcl_held("NONE's HOLD held part way", 6, kx, by, true);   /* (0.33 s of its 0.5) */
        if (f->evo_wait || !(setup_evo_bar(&tank) > 0)) DC_FAIL("D7: NONE's HOLD part way: wait %.0f, bar %.2f - want the bar part filled, nothing declined", f->evo_wait, setup_evo_bar(&tank));
        dcl_frame(kx, by, false);
        f->door = DOOR_ASKED;                                                       /* (in the doorway: full, refused, the bar short of its end) */
        tank.clock += 0.3; dcl_held("NONE's HOLD full in the doorway", 24, kx, by, true);
        dcl_frame(kx, by, false); f->door = DOOR_NONE;
        if (f->evo_wait || setup_evo_phase(&tank) != SETUP_EVO_KEEP) DC_FAIL("D7: NONE's HOLD let go in the doorway: wait %.0f, phase %d - want nothing declined, the question up", f->evo_wait, setup_evo_phase(&tank));
        tank.clock += 0.3; dcl_frame(bx, by, true); dcl_frame(bx, by, false);       /* BACK */
        if (setup_evo_phase(&tank) != SETUP_EVO_CHOOSE) DC_FAIL("D7: BACK: phase %d, want CHOOSE ONE", setup_evo_phase(&tank));
        dcl_held("BACK, CHOOSE ONE again", 6, 0, 0, false);
        setup_cancel(&tank); (void)setup_take_renamed();
    }
#endif
    printf("selftest-decline: %s (%d failed)\n", dcl_fails ? "FAIL" : "ok", dcl_fails);
    return dcl_fails ? 1 : 0;
}
#undef DC_FAIL
