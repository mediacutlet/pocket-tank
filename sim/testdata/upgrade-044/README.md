# 0.4.4 boards, frozen (the 0.4.5 upgrade)

Whole sim boards written by the **0.4.4 build itself** (rel-0.4.4 17bef0e7, the source of public v0.4.4), in the
rectangle's world, on 2026-12-16. `./fishsim --selftest-upgrade-044` (run from `sim/`, in `make check`) boots each one on
today's build and checks it against 0.4.4's own read of it. Never edit or delete a file here: a board that stops loading is
a bug in the code, not in the fixture. The same way as `../upgrade-042/` (its README says more).

Each directory is everything a sim board keeps: `tank.sav` (and `tank.sav.visitors`), `storage.bin.gz` (the shelf's
storage: every tank on it and its save; gzipped, the test unpacks a copy), `frame/` (the NVS records), and what the
writer left beside it:

- `want.txt`: 0.4.4's read of the board after a boot: the tank on the glass, then each tank on the shelf by SWAP IN,
  then back (`sim/upgrade044_dump.inc`: the same text the test writes from its own read; 0.4.2's read and what 0.4.3 and
  0.4.4 added: the castle's stage, THE FISH LAB, the octopus, the tree, each fish's paragon part, its three, a declined
  three and their wait, its body and fin values). The first line is the writer's clock; the test sets the sim clock there.
- `sav-<shelf id>.bin`: each tank's save as 0.4.4 wrote it after that boot (2320 bytes: SAVE_MAIN_END).

| board | what is on it |
| --- | --- |
| `plain` | a new tank: the two starter fish named, an hour lived |
| `full` | five fish: otto a PARAGON (a part kept), mira READY TO EVOLVE (her three shown), pip DECLINED his three (the wait), lalo NEXT DOOR, labby made in THE FISH LAB (body and fins stretched); every item 0.4.4 sold (the pumpkin was out of the shop): the castle in all three stages and LOCKED, the coral SHELVED, the seahorse SHELVED (the critter cap) and the OCTOPUS bought and named, the FESTIVE TREE; every critter named, two backgrounds (one of 0.4.2's), SELECTIVE BREEDING with a pair set, a day lived |
| `jelly` | a crew board: the fish tank on the glass (plant and cluster shelved, volcano and tree LOCKED, the castle at its starter, the crab named, 14 visitors collected: a page and the book), a SUNSET jelly tank, a PIRANHA tank and a MINNOWS tank on the shelf |
| `jellyon` | the same board, the jelly tank on the glass |

To make them again: `git archive 17bef0e7 | tar -x -C <dir>`; copy `write044.c` and `../../upgrade044_dump.inc` into its
`sim/`, link `sim/lvgl`, add `APP_SRCS += write044.c` to the Makefile and
`if (strcmp(argv[a], "--write-044") == 0 && a + 1 < argc) { extern int write_044(const char *); return write_044(argv[a + 1]); }`
to main.c's options, build (SDL2), and run `./fishsim --write-044 <dir>` with HOME and TMPDIR pointed at a scratch folder;
then `gzip -9` each `storage.bin`. New fixtures go in a new directory (`upgrade-045/`, ...), never over these.
