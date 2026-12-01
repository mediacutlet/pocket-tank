# Golden saves

Real tank saves, frozen. `./fishsim --selftest-saves` (run from `sim/`) loads
every `*.sav` here, whole and cut to every older build's length, and checks
the tank that comes back against the file's own bytes (fish, names, badges,
sand dollars, unlocks, decorations). It is the test behind the installer's
promise: updating never loses your tank.

**Before every release, run the tank a bit and add its save here as
`<date>-<size>.sav`.** Never edit or delete a file here: a save that stops
loading is a bug in the code, not in the fixture.

- From the sim (the same bytes the board writes): play a while, quit, then
  `cp ~/.cache/pocket-tank/tank.sav sim/testdata/saves/$(date +%F)-$(wc -c < ~/.cache/pocket-tank/tank.sav | tr -d ' ').sav`
- From the board: run `tools/preflight.py` first (reading the flash resets the
  chip), then `python -m esptool --chip esp32s3 read_flash 0x9000 0x6000 nvs.bin`
  and pull out NVS `tank`/`save` with ESP-IDF's parser:

      import sys; sys.path.insert(0, "<esp-idf>/components/nvs_flash/nvs_partition_tool")
      from nvs_parser import NVS_Partition
      p = NVS_Partition("nvs", bytearray(open("nvs.bin", "rb").read()))
      chunks = {e.metadata["chunk_index"]: b"".join(c.raw for c in e.children)[:e.data["size"]]
                for pg in p.pages for e in pg.entries
                if e.state == "Written" and e.key == "save" and e.metadata["type"] == "blob_data"}
      open("save.sav", "wb").write(b"".join(chunks[k] for k in sorted(chunks)))

What is here:

| file | from |
| --- | --- |
| `2026-09-04-1304-device.sav` | the board's NVS dump of 2026-09-04 (4 fish, per-frond heights, before names) |
| `2026-09-13-1432-prebubble.sav` | the first public installer's layout: seen masks at 1404, no bubble_x (built from the 09-29 save) |
| `2026-09-24-1656-sim.sav` | Strato's sim tank as played on 2026-09-24 |
| `2026-09-29-1656.sav` | a synthetic tank with every tail set: 5 fish, names, a custom color, parents and a welcome still owed, every shop item placed, a colored coral, a cluster look, 271 sand dollars |
| `2026-09-29-1664-shrimp.sav` | the 1656 tank above, loaded and saved by the shrimp build: plus a school of 6 shrimp, 7 pellets toward the next, 321 s of cooldown |
| `2026-09-29-1672-v0.2.0.sav` | the release save for **v0.2.0**: the shrimp tank above loaded and saved by the 0.2.0 build (release stamp 0x000200 at 1664) |
| `2026-10-02-1688-urchin.sav` | the v0.2.0 save above grown to 1688 (built by hand from it: the watch's SCREEN byte 0, then the urchin tail): the urchin bought (unlock bit 6), at x 212, 4321.5 px of grass eaten |
| `2026-10-14-1688-fry.sav` | the release save for **v0.3.5**: the urchin save above loaded by 0.3.5, its welcome finished, the toolbox's LOCK shut (1685), the fry shop open (tank badge bit 14), fry 1 bought (blanks 0x02 at 1686, now 6 fish), offer seed 0x7ee7 (1646), 5 h on the offer's clock (300 min at 1654) |
| `2026-10-15-1880-seahorse.sav` | the 0.3.5 release save above grown to 1880 (built by hand from it, for **0.3.6**): the seahorse bought (unlock bit 7), 176 zero bytes at 1688 held for main's 0.4 tail (genes, IDs, prints, the link), then its tally at 1864: 2.5 days with the keeper, 7 hitches, +1.25 trust passed on |
| `2026-10-17-1904-pumpkin.sav` | the seahorse save above grown to 1904 (built by hand from it, for **0.3.6**): the pumpkin lantern bought (unlock bit 8), placed at x 180 IN FRONT (depth + 1 = 3 at 1896); the snack fields at 1876..1891 zeros |
| `2026-10-04-1760-genes.sav` | the 1688 urchin save above grown to 1760 (built by hand from it: the genes tail, 0.4): five fish of mixed forms, their carried copies, two mutations (a fry's fins, a body colour), the from-parent bits |
| `2026-10-04-1840-ids.sav` | the 1760 genes save above grown to 1840 (by hand: the identity tail, 76 B + 4 of padding, 0.4 - the tank link's layout): a tank ID, five fish IDs, parents by ID (fish 4's second parent an ID no longer in the tank, as after a sale) |
| `2026-10-05-1864-prints.sav` | the 1840 IDs save above loaded and saved by the 0.4 build with the prints (2026-10-05): each fish's print at 1836 (preset + bold0 + sociable0, FNV-1a), 4 B of padding - what a rollback's kept tail is matched by on the way back up |
| `2026-10-23-1928-lock.sav` | the shelf save above grown to 1928 (built by hand from it, for **0.3.9**): the volcano's tail zeros at 1912 (the default spot, BEHIND, no rank), the pumpkin - in the water - LOCKED in place (`sd_locked` 0x100 at 1920); the first save with the lock field |
| `2026-10-19-1912-shelf.sav` | a 0.3.9 sim tank (the shop selftest's shelf leg, `PT_SHELF_SHOT`): every placeable piece bought, the castle, the coral (color 7fe0a0, 0.63 grown), the cluster (look 2) and the sword plant ON THE SHELF (`sd_shelved` 0x1d at 1908), the pumpkin in the water; the first save with the shelf field |
| `2026-10-24-1936-crab.sav` | the release save for **0.3.9** (the shop selftest's crab leg, `PT_CRAB_SAVE_FIXTURE`): the crab bought (unlock bit 10) at x 109, pattern 0, 0 pellets eaten, 1 sand dollar dug up and paid (1932 / 1934); the first save with the crab |
| `2026-10-25-1944-findwait.sav` | the release save for **0.3.9.1** (the shop selftest's crab leg, `PT_CRAB_SAVE_FIXTURE`): the crab with three sand dollars dug up and paid (1932 / 1934), and the first save with the crab's WAIT for its next find at 1936 (`cr_find_wait` = seconds + 1: 25962, about 7.2 h of lived time) |
| `2026-10-08-1328-cyd.sav` | this fork: a save in the 2.8" CYD's layout from before v0.3.3 - its own 300 algae cells at 460..760, so everything after them 344 bytes early. Written by the fork's CYD build at 7f83b10: the v0.2.0 tank above, its grid cut to the CYD's 300 cells, loaded, run for a minute on the CYD's grid and saved. Only the CYD reads it (`load_save` moves the tail back past the 644 cells; `--selftest-saves` expects the moved bytes); the other boards' selftest skips it |
| `2026-11-25-2320-v0.4.4-tree.sav` | the first save with **0.4.4**'s festive tree (`--selftest-tree` C, `PT_TREE_SAVE_FIXTURE`): four fish, the tree bought (unlock bit 23) and placed IN FRONT at x 200, LOCKED (`sd_locked` bit 23 at 1920), its own record at 2308..2314 (x, depth + 1 = 3, rank, had = 5: owned and locked); a pumpkin owned (bit 8, BEHIND); the octopus's reserved mound 2304..2307 zero |
| (not here) `tools/testdata/2026-11-30-3336-v0.4.4-p4-ten.sav` | MOVED out of this folder 11-30 (RC9): `--selftest-saves` loads every save here on the pocket worlds, and a big screen's ten fish do not fit one. A **big screen's** save (0.4.4 audit r1 V1: `fishsim-p4 --selftest-ten`, `TEN_MAKE=10`): ten fish named V00..V09, fish 7..10 in THE FISH TAIL at 2560 ("PT10"), tank and fish IDs in the head and the tail, the tail fish's parents two of the head's; `tools/test_tankbackup.js` section 14 reads it, and makes its 7- and 8-fish tanks by lowering n_fish (byte 23) |
