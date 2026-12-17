/* upgrade044_dump.inc - one board as text, the same in the 0.4.4 writer (testdata/upgrade-044/write044.c) and the 0.4.5
 * test (selftest_upgrade044.c): the tank on the glass, then each tank on the shelf in turn (SWAP IN), then back. Every
 * tank's save after its boot is kept as sav-<shelf id>.bin in the board's directory (`pre` "sav": the writer's; the test
 * writes got-<id>.bin). upgrade042_dump.inc's read, and what 0.4.3 and 0.4.4 added to a tank: the castle's stage, THE FISH
 * LAB, the octopus (its name, growth, finds), the festive tree, and per fish its paragon part, its three offered, a
 * declined three and their wait, its body and fin values and a lab fish's FROM. Needs T, swap_to and the 0.4.4 API only. */
static void up_tank(FILE *o) {
    const shelf_tank_t *g = shelf_now();
    fprintf(o, "tank id %u type %d variant %d time %d name %s\n", g->id, g->type, g->variant, g->time_mode, g->name);
    fprintf(o, "sd balance %d earned %d unlocks %08x shelved %08x locked %08x bg %d\n", (int)T.sd_balance, (int)T.sd_earned,
            T.sd_unlocks, T.sd_shelved, T.sd_locked, (int)T.bg_now);
    for (int k = 0; k < CRIT_NAME_N; k++) fprintf(o, "critter %d name %s\n", k, T.crit_name[k]);
    fprintf(o, "breed owned %d slot0 %d slot1 %d lab %d\n", progression_breed_owned(&T), progression_breed_slot(&T, 0), progression_breed_slot(&T, 1),
            progression_lab_owned(&T));
    fprintf(o, "castle stage %d octopus growth %u found %u paid %u fav %u\n", T.castle_stage, (unsigned)T.oc_growth, (unsigned)T.oc_found,
            (unsigned)T.oc_found_paid, (unsigned)T.oc_fav);
    fprintf(o, "pieces castle %.1f %d coral %.1f %d %06x plant %.1f volcano %.1f cluster %.1f tree %.1f %d\n", T.castle_x, T.castle_z,
            T.coral_x, T.coral_z, T.coral_rgb & 0xffffff, T.plant_x, T.volcano_x, T.cluster_x, T.tree_x, T.tree_z);
    fprintf(o, "fish %d\n", T.n_fish);
    for (int i = 0; i < T.n_fish; i++) {
        const fish_t *f = &T.fish[i];
        fprintf(o, "fish %d name %s uid %08x parents %08x %08x preset %d stage %d genes %d %d %d color %06x fin %06x away %d eaten %d ms %08x"
                   " evo %d offer %04x declined %04x wait %.0f body %d %d finl %d %d %d lab %d trust %.3f from %u lived %.0f\n",
                i, f->name, f->uid, f->parent_uid[0], f->parent_uid[1], f->preset, f->stage, f->shape, f->fins, f->pattern,
                f->color & 0xffffff, f->fin & 0xffffff, f->away, (int)f->eaten, f->ms_bits,
                f->evo, f->evo_offer, f->evo_declined, progression_evo_wait_s(&T, i), f->body[0], f->body[1], f->finl[0], f->finl[1], f->finl[2],
                progression_from_lab(&T, i), f->trust, progression_fish_from(&T, f), progression_lived_s(&T, i));
    }
    fprintf(o, "collection %d\n", collection_count());
    for (int i = 0; i < collection_count(); i++) { const coll_entry_t *e = collection_get(i); fprintf(o, "visitor %d uid %08x visits %u color %06x\n", i, e->uid, (unsigned)e->visits, e->color & 0xffffff); }
}
static void up_keep(const char *dir, const char *pre) {   /* this tank's save, as it stands after its boot */
    progression_save(&T);
    char cmd[1600]; snprintf(cmd, sizeof cmd, "cp '%s' '%s/%s-%u.bin'", getenv("POCKET_TANK_SAVE"), dir, pre, shelf_now()->id); (void)system(cmd);
}
static void up_board_as(FILE *o, const char *dir, bool (*swap)(int), const char *pre) {
    uint32_t home = shelf_now()->id, ids[16]; int n = shelf_count() < 16 ? shelf_count() : 16;
    for (int i = 0; i < n; i++) ids[i] = shelf_get(i)->id;
    fprintf(o, "glass %u shelf %d\n", home, n);
    up_tank(o); up_keep(dir, pre);
    for (int k = 0; k < n; k++) {
        int at = -1; for (int i = 0; i < shelf_count(); i++) if (shelf_get(i)->id == ids[k]) at = i;
        if (at < 0 || !swap(at)) { fprintf(o, "SWAP %u FAILED\n", ids[k]); continue; }
        up_tank(o); up_keep(dir, pre);
    }
    int at = -1; for (int i = 0; i < shelf_count(); i++) if (shelf_get(i)->id == home) at = i;
    if (n && (at < 0 || !swap(at))) fprintf(o, "SWAP BACK %u FAILED\n", home);
    fprintf(o, "back on %u\n", shelf_now()->id);
}
static inline void up_board(FILE *o, const char *dir, bool (*swap)(int)) { up_board_as(o, dir, swap, "sav"); }
