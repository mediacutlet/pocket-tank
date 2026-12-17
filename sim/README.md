# The PC simulator

Build steps are in the [README](../README.md#try-it-pc-simulator). This page
has the controls, the flags and the self-tests.

The simulator runs the same `common/` code as the firmware, with the shipped
model as the brain, and keeps its own save between runs.

## One tank per board

`make` builds the 1.8's tank as `./fishsim`. The other shapes build beside it:

| Command | Tank | Binary |
|---|---|---|
| `make` | the 1.8, 448×368 | `fishsim` |
| `make ROUND=1` | the pendant, a 466 px circle | `fishsim-round` |
| `make WATCH=1` | the watch, 410×502 | `fishsim-watch` |
| `make SQUARE=1` | the square, 480×480 | `fishsim-square` |
| `make P4=1` | the home tank (in progress) | `fishsim-p4` |
| `make TAB5=1` | the Tab5 (in progress) | `fishsim-tab5` |

## The mouse is your finger

- Tap the water surface, or drag down from the top edge, to feed.
- Click a fish for its card; click the card (or MORE) for the keeper page.
- Hold the button to rest a finger on the glass.
- Two quick clicks toggle the light; three startle the fish.
- Drag across the glass to wipe algae; stroke sideways through a bed to trim it.
- Hold a decoration to open its page.

## Keys

| Key | What it does |
|---|---|
| **F** | feed at the mouse (with a crab: it also digs up a sand dollar) |
| **N** | the light, on or off |
| **A** | the light on auto |
| **H** | handle the tank (moving the mouse over the window counts too) |
| **L** | switch between the rule stub and the LLM brain |
| **U** | show or hide the overlays |
| **M** | the keeper page |
| **4** | the shop |
| **D** | fifty sand dollars, to try the shop |
| **C** **K** **I** | the castle, the coral, the reef cluster, free (again: the next look, then away) |
| **J** **O** | grow the coral, grow the reef cluster |
| **W** **Y** **7** **8** | the shrimp school, the urchin, the crab, the seahorse, free |
| **G** | grow the grass and the algae now |
| **Z** | jump through a night of sleep |
| **R** | force a birth (its pages open) |
| **S** | the first-run setup |
| **X** | the START OVER? page |
| **0** | the BOOT button (hold it) |
| **E** | update mode, as CHECK FOR UPDATES enters it |
| **T** | on the watch: turn the screen |
| **V** | volume |
| **B** | the low-battery notice |
| **P** | plug or unplug a pretend battery (click the battery for its page) |
| **Q** / **Esc** | save and quit |

## Flags

- `--fresh` starts a new random tank.
- `--fast N` runs tended time N× faster, so you can watch fish grow up.
- `--greedy` turns sampling off (the model always takes its top answer).
- `--narrate` prints every decision as it is made.
- `--battery N` starts the pretend battery at N%.
- `--bg N` sets the background.
- `--zoom N` and `--fullscreen` size the window.
- `--snapshot <prefix>` writes PPM pictures of the tank and its pages without
  opening a window.
- `--bench` measures the render cost.

## Self-tests

`make check` runs every headless self-test for one tank shape (about 190 of
them on a pocket board's shape, about 170 on a big screen's, listed as
`SELFTESTS` in the [Makefile](Makefile)); `make check-all`
runs them for every shape. Each is also a flag you can run alone, for
example `./fishsim --selftest-shop`. The ones that use the real model need
`model/out/model_q4.bin` and `tokenizer.bin`, which ship in the repo;
`make check-nomodel` skips them.

CI runs the same checks on Linux. `tools/check_linux.sh` reproduces that run
in Docker.
