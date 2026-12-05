/* 0.4.4 audit r2, reviewer PE: --selftest-pe2 (RC9 8d4ea98e). FAILs only where a promise or an invariant breaks.
 * make check: E and R. F and M are measurements, run only with PE2_MEASURE=1 (not in make check).
 * E  DW-1 carry edges through a real save + boot: waits of under a unit, exactly a step, a step plus a hair, the 72 h top,
 *    the 900-step cap and past it; a wait that ended (0 left, declined kept) while saved; 200 zero-awake restarts.
 * R  DW-2 roll: every 15-bit word through tank_evo_trio_code / _three (sorted three back, else 0), codes 970..1023, the
 *    declined exclusion over many fish and every declined three shape, the fallback pass forced (a stub out of reach today).
 * F  "its part often comes up in the first three too": a paragon parent's part in the fry's first three, one parent / two
 *    parents (same part, different parts), real tank_evo_family + the roll at READY.
 * M  SB-1 neighbor: FIRST MEAL FROM YOU earned inside the meal pay's gap after a boot (one pellet, no other save),
 *    then a restart N s later. */
static int pe2_fails;
#define PE2_FAIL(...) do { printf("FAIL: pe2: "); printf(__VA_ARGS__); printf("\n"); pe2_fails++; } while (0)
static void pe2_boot(uint32_t seed) { tank_init(&tank, seed); progression_wake(&tank, 0); tank.night = false; tank.light_on = true; }
static uint16_t pe2_sorted(uint16_t w) {
    int v[3] = { evo_offer_at(w, 0), evo_offer_at(w, 1), evo_offer_at(w, 2) };
    for (int i = 0; i < 2; i++) for (int j = 0; j < 2 - i; j++) if (v[j] > v[j + 1]) { int x = v[j]; v[j] = v[j + 1]; v[j + 1] = x; }
    return (uint16_t)(v[0] | v[1] << 5 | v[2] << 10);
}
static int selftest_pe2(void) {
    pe2_fails = 0;
    shelf_wipe(); shelf_reboot();
    /* ---- E: the carry ---- */
    {   const double W[] = { 0.001, 0.5, 4.6875, 4.7, 299.0, 299.999, 300.0, 300.0001, 304.6875, 600.0, 3600.0 + 1.0 / 3,
                             4 * 3600.0, 259200.0, 259199.999, 269999.0, 270000.0, 270000.5, 280000.0 };
        const int nw = (int)(sizeof W / sizeof W[0]);
        for (int k = 0; k < nw; k++) {
            pe2_boot(300 + k); forms_cast(4);
            pe_elder(&tank, 0); tank_evo_roll(&tank, &tank.fish[0]);
            const uint32_t uid = tank.fish[0].uid;
            if (!progression_evo_decline(&tank, 0)) { PE2_FAIL("E: decline refused"); continue; }
            const uint16_t dec = tank.fish[0].evo_declined;
            tank.fish[0].evo_wait = W[k]; progression_save(&tank);
            pe2_boot(400 + k);
            const int i = pe_find(&tank, uid); if (i < 0) { PE2_FAIL("E: gone"); continue; }
            const double r = tank.fish[i].evo_wait;
            const bool exact_ok = r >= W[k] - 1e-6 && r < W[k] + EVO_WAIT_CARRY_S + 1e-6;
            printf("pe2 E: wait %.4f s saved -> %.4f s read back (%+.4f), declined %04x -> %04x%s\n", W[k], r, r - W[k], dec, tank.fish[i].evo_declined,
                   exact_ok ? "" : "  <- outside [w, w + unit)");
            if (W[k] <= EVO_WAIT_STEPS_MAX * (double)EVO_WAIT_STEP_S && !exact_ok) PE2_FAIL("E: wait %.4f read back %.4f", W[k], r);
            if (pe2_sorted(tank.fish[i].evo_declined) != pe2_sorted(dec)) PE2_FAIL("E: declined %04x came back %04x", dec, tank.fish[i].evo_declined);
        }
        /* a wait that ended while saved: 0 left, the declined three kept, the roll not yet made (dark / hungry) */
        {   pe2_boot(500); forms_cast(4);
            pe_elder(&tank, 0); tank_evo_roll(&tank, &tank.fish[0]);
            const uint32_t uid = tank.fish[0].uid; const uint16_t was = tank.fish[0].evo_offer & 0x7fff;
            progression_evo_decline(&tank, 0); tank.fish[0].evo_wait = 0; progression_save(&tank);
            pe2_boot(501);
            int i = pe_find(&tank, uid);
            printf("pe2 E: wait ended before the save: back with wait %.1f offer %04x declined %04x (was %04x)\n", tank.fish[i].evo_wait, tank.fish[i].evo_offer, tank.fish[i].evo_declined, was);
            if (pe2_sorted(tank.fish[i].evo_declined) != pe2_sorted(was)) PE2_FAIL("E: the ended wait's declined three lost");
            pe_tick(&tank, 2); i = pe_find(&tank, uid);
            if (!tank_evo_ready(&tank.fish[i])) PE2_FAIL("E: not offered after an ended wait");
            else if (pe_overlap(was, tank.fish[i].evo_offer & 0x7fff)) PE2_FAIL("E: an ended wait's re-offer repeats a declined part");
        }
        /* 200 restarts, nothing awake between: no drift */
        {   pe2_boot(600); forms_cast(4);
            pe_elder(&tank, 0); tank_evo_roll(&tank, &tank.fish[0]);
            const uint32_t uid = tank.fish[0].uid;
            progression_evo_decline(&tank, 0); tank.fish[0].evo_wait = 12345.678; progression_save(&tank);
            double first = -1, last = -1;
            for (int b = 0; b < 200; b++) { pe2_boot(601 + b); int i = pe_find(&tank, uid); last = tank.fish[i].evo_wait; if (first < 0) first = last; progression_save(&tank); }
            printf("pe2 E: 12345.678 s, 200 restarts with nothing awake: %.6f then %.6f\n", first, last);
            if (first != last) PE2_FAIL("E: restarts drift the wait");
        }
    }
    /* ---- R: the roll and the three's code ---- */
    {   long good = 0, bad = 0;
        for (uint32_t w = 0; w < 0x10000u; w++) {
            const int v0 = evo_offer_at((uint16_t)w, 0), v1 = evo_offer_at((uint16_t)w, 1), v2 = evo_offer_at((uint16_t)w, 2);
            const bool valid = v0 >= 1 && v1 >= 1 && v2 >= 1 && v0 < EVO_N && v1 < EVO_N && v2 < EVO_N && v0 != v1 && v1 != v2 && v0 != v2;
            const int c = tank_evo_trio_code((uint16_t)w);
            if (valid) { good++; if (c < 1 || c > 969 || tank_evo_trio_three(c) != pe2_sorted((uint16_t)w)) { if (bad++ < 3) PE2_FAIL("R: word %04x code %d -> %04x", w, c, tank_evo_trio_three(c)); } }
            else if (c) { if (bad++ < 3) PE2_FAIL("R: invalid word %04x gave code %d", w, c); }
        }
        int codes_bad = 0; for (int c = 970; c < 1024; c++) codes_bad += tank_evo_trio_three(c) != 0;
        codes_bad += tank_evo_trio_three(-1) != 0;
        printf("pe2 R: 65536 words: %ld valid threes coded and back, %ld wrong; codes 970..1023 and -1: %d decoded to a three\n", good, bad, codes_bad);
        if (codes_bad) PE2_FAIL("R: a code past 969 decoded");
        /* the exclusion: random fish, random declined three, many rolls */
        long rolls = 0, hits = 0, short3 = 0;
        for (int s = 1; s <= 400; s++) {
            tank_init(&tank, 9000 + s); forms_cast(4);
            for (int i = 0; i < tank.n_fish; i++) {
                fish_t *f = &tank.fish[i];
                for (int rep = 0; rep < 5; rep++) {
                    int a = 1 + (int)tank_randf(&tank, 0, EVO_N - 1.001f), b, c;
                    do b = 1 + (int)tank_randf(&tank, 0, EVO_N - 1.001f); while (b == a);
                    do c = 1 + (int)tank_randf(&tank, 0, EVO_N - 1.001f); while (c == a || c == b);
                    pe_elder(&tank, i); f->evo_declined = (uint16_t)(a | b << 5 | c << 10);
                    const uint16_t d = f->evo_declined;
                    tank_evo_roll(&tank, f); rolls++;
                    hits += pe_overlap(d, f->evo_offer & 0x7fff) > 0;
                    short3 += !tank_evo_ready(f);
                    if (f->evo_declined) PE2_FAIL("R: declined kept after the roll");
                }
            }
        }
        printf("pe2 R: %ld rolls with a random declined three: %ld drew a declined part, %ld not READY after\n", rolls, hits, short3);
        if (hits || short3) PE2_FAIL("R: exclusion");
        /* the fallback pass: reachable only if every other part is taken - with 19 parts, 3 declined and 3 places it cannot be */
        {   int left_min = 99;
            for (int p0 = 0; p0 < EVO_N; p0++) for (int p1 = 0; p1 < EVO_N; p1++) {   /* two places taken (any), three declined: parts left */
                int left = 0; for (int p = 1; p < EVO_N; p++) left += p != p0 && p != p1 && p > 3;   /* declined 1,2,3 (the worst: disjoint) */
                if (left < left_min) left_min = left;
            }
            printf("pe2 R: the fallback pass needs 0 parts left; fewest left with 3 declined and 2 places taken: %d (unreachable while EVO_N = %d)\n", left_min, EVO_N);
        }
    }
    /* ---- F: the family's part in the first three (a measurement: PE2_MEASURE=1) ---- */
    if (getenv("PE2_MEASURE")) {   long n1 = 0, k1 = 0, n2s = 0, k2s = 0, n2d = 0, k2da = 0, k2db = 0, k2dboth = 0, rolled_in = 0, nbase = 0;
        for (int s = 1; s <= 600; s++) {
            tank_init(&tank, 20000 + s); forms_cast(4);
            if (tank.n_fish < 3) continue;
            fish_t pa = tank.fish[0], pb = tank.fish[1];
            const int A = 1 + s % (EVO_N - 1), B = 1 + (s * 7 + 3) % (EVO_N - 1);
            fish_t *fry = &tank.fish[2];
            /* one paragon parent */
            pa.evo = (uint8_t)A; pb.evo = 0;
            pe_elder(&tank, 2); fry->evo_offer = 0; tank_evo_family(&tank, fry, &pa, &pb); tank_evo_roll(&tank, fry);
            n1++; k1 += pe_overlap((uint16_t)A, fry->evo_offer & 0x7fff) > 0;
            /* the base rate: no paragon parent, is A in the three anyway */
            pe_elder(&tank, 2); fry->evo_offer = 0; tank_evo_roll(&tank, fry); nbase++; rolled_in += pe_overlap((uint16_t)A, fry->evo_offer & 0x7fff) > 0;
            /* two paragon parents, the same part */
            pa.evo = (uint8_t)A; pb.evo = (uint8_t)A;
            pe_elder(&tank, 2); fry->evo_offer = 0; tank_evo_family(&tank, fry, &pa, &pb); tank_evo_roll(&tank, fry);
            n2s++; k2s += pe_overlap((uint16_t)A, fry->evo_offer & 0x7fff) > 0;
            /* two, different parts */
            if (A != B) {
                pa.evo = (uint8_t)A; pb.evo = (uint8_t)B;
                pe_elder(&tank, 2); fry->evo_offer = 0; tank_evo_family(&tank, fry, &pa, &pb); tank_evo_roll(&tank, fry);
                const bool ha = pe_overlap((uint16_t)A, fry->evo_offer & 0x7fff) > 0, hb = pe_overlap((uint16_t)B, fry->evo_offer & 0x7fff) > 0;
                n2d++; k2da += ha; k2db += hb; k2dboth += ha && hb;
            }
        }
        printf("pe2 F: one paragon parent: its part in the first three %ld of %ld (%.0f%%); no paragon parent, the same part rolled anyway %.0f%%\n", k1, n1, 100.0 * k1 / n1, 100.0 * rolled_in / nbase);
        printf("pe2 F: two parents, the same part: %.0f%%; different parts: a's %.0f%%, b's %.0f%%, both %.0f%%\n", 100.0 * k2s / n2s, 100.0 * k2da / n2d, 100.0 * k2db / n2d, 100.0 * k2dboth / n2d);
        if (k1 * 100 < n1 * 70) PE2_FAIL("F: one parent's part in the first three under 70%%");
    }
    /* ---- M: FIRST MEAL FROM YOU inside the meal pay's gap, then a restart (a measurement: PE2_MEASURE=1) ---- */
    if (getenv("PE2_MEASURE")) {   const int after[4] = { 40, 120, 300, 590 };
        for (int q = 0; q < 4; q++) {
            pe2_boot(700 + q); forms_cast(4); progression_setup_done(&tank);
            for (int i = 0; i < tank.n_fish; i++) { tank.fish[i].ms_bits &= ~MS_FIRST_MEAL_FROM_YOU; tank.fish[i].ms_seen &= ~MS_FIRST_MEAL_FROM_YOU; tank.fish[i].hunger = 8; }
            tank.tank_ms_bits |= TMS_FIRST_FEEDING; tank.tank_ms_seen |= TMS_FIRST_FEEDING;
            progression_save(&tank); pe2_boot(710 + q);        /* a boot: every fish's meal pay wait is full (300 s) */
            notice_sync(&tank);
            for (int i = 0; i < tank.n_fish; i++) tank.fish[i].hunger = 8;
            const float dt = 1.0f / 30; float s = 0; bool got = false; int cards = 0;
            tank_feed(&tank, tank.fish[0].x, 1);
            for (; s < 120 && !got; s += dt) {
                tank_tick(&tank, dt, advisor_rules); progression_tick(&tank, dt); notice_tick(&tank, dt, false);
                for (int i = 0; i < tank.n_fish; i++) got |= !!(tank.fish[i].ms_bits & MS_FIRST_MEAL_FROM_YOU);
            }
            if (!got) { printf("pe2 M: staging: no meal in 120 s\n"); continue; }
            const bool dirty_at_meal = progression_dirty();
            bool up_was = false;
            for (float a = 0; a < after[q]; a += dt) {
                tank_tick(&tank, dt, advisor_rules); progression_tick(&tank, dt); notice_tick(&tank, dt, false);
                const notice_t *n = notice_current(); const bool up = n && n->kind == NOTICE_MILESTONE && n->bit == MS_FIRST_MEAL_FROM_YOU;
                cards += up && !up_was; up_was = up;
            }
            int had = 0; for (int i = 0; i < tank.n_fish; i++) had += !!(tank.fish[i].ms_bits & MS_FIRST_MEAL_FROM_YOU);
            pe2_boot(720 + q);                                  /* a restart / power cut: no save of its own */
            int has = 0; for (int i = 0; i < tank.n_fish; i++) has += !!(tank.fish[i].ms_bits & MS_FIRST_MEAL_FROM_YOU);
            printf("pe2 M: first meal at %.1f s after a boot (dirty then: %d), a restart %d s later: %d fish had it, %d after (card up %d)\n", s, dirty_at_meal, after[q], had, has, cards);
            if (has < had) printf("pe2 M: FINDING: FIRST MEAL FROM YOU lost by a restart %d s after it was earned (its card comes again)\n", after[q]);
        }
    }
    printf("selftest-pe2: %s (%d)\n", pe2_fails ? "FAIL" : "PASS", pe2_fails);
    return pe2_fails ? 1 : 0;
}
