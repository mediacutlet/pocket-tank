# pocket-tank PC simulator (SDL3)
#
# Builds for the host compiler's architecture (Apple Silicon on a current
# Mac). SDL3 is found with pkg-config (macOS: `brew install sdl3 pkgconf`).
# `make ARCH="-arch x86_64"` builds for Intel against an Intel SDL3.

CC      := cc
ARCH    ?=
SDL_CFLAGS := $(shell pkg-config --cflags sdl3)
SDL_LIBS   := $(shell pkg-config --libs sdl3)

# `make ROUND=1`: the round 466 px bowl (the Waveshare 1.75C's world) as
# ./fishsim-round, built beside the rectangle's in build-round/.
# `make WATCH=1`: the watch's 410 x 502 portrait tank (the Waveshare 2.06) as ./fishsim-watch
# `make SQUARE=1`: the square's 480 x 480 tank (the Waveshare 2.16) as ./fishsim-square
# `make P4=1`: the home tank's 640 x 400 world (the Waveshare P4 10.1, drawn 2x there) as ./fishsim-p4
# `make TAB5=1`: the small home tank's 1280 x 720 world (the M5Stack Tab5) as ./fishsim-tab5
ifdef ROUND
BUILD   := build-round
OUT     := fishsim-round
ROUNDF  := -DTANK_ROUND
else ifdef WATCH
BUILD   := build-watch
OUT     := fishsim-watch
ROUNDF  := -DTANK_WATCH
else ifdef SQUARE
BUILD   := build-square
OUT     := fishsim-square
ROUNDF  := -DTANK_SQUARE
else ifdef TAB5
BUILD   := build-tab5
OUT     := fishsim-tab5
ROUNDF  := -DTANK_P4 -DTANK_TAB5
else ifdef P4
BUILD   := build-p4
OUT     := fishsim-p4
ROUNDF  := -DTANK_P4
else
BUILD   := build
OUT     := fishsim
ROUNDF  :=
endif

CFLAGS  := $(ROUNDF) $(EXTRA_CFLAGS) -O2 -std=c11 $(ARCH) -I. -I../common -I../common/llm -DSOUNDS_BIN='"../assets/sounds/sounds.bin"' -DPT_VERSION='"$(shell git describe --always --dirty --exclude='*' 2>/dev/null || echo sim)"' $(SDL_CFLAGS) \
           -Wall -Wextra -Wno-unused-parameter -MMD -MP
LDFLAGS := $(ARCH) $(SDL_LIBS) -lm

APP_SRCS  := main.c selftest_link.c advisor_llm.c persist_port_sim.c net_port_sim.c ../common/tank.c ../common/update.c ../common/wifi_nets.c ../common/advanced.c ../common/shelf.c ../common/boot_show.c ../common/advisor.c ../common/render.c ../common/backgrounds.c ../common/icons.c ../common/icons4.c ../common/progression.c ../common/setup.c ../common/audio.c ../common/notice.c ../common/sounds.c ../common/battery.c ../common/passport.c ../common/link.c ../common/tank_link.c ../common/collection.c ../common/gift.c ../common/sdgift.c ../common/llm/q4_model.c ../common/llm/word_tok.c ../common/llm/advisor_core.c

APP_SRCS  += selftest_coll.c   # the visitor collection's pages (0.4)
APP_SRCS  += ../common/vicons.c vicon_bench.c   # THE FISH CARD'S ICONS DRAWN IN CODE (0.4.4 item 8) and the big screens' 2x card; --vicon-bench, --selftest-vicons
APP_SRCS  += pt_inflate.c selftest_bgt_pack.c   # THE APP'S ROOM (0.4.5): the big screens' background pictures packed; --selftest-bgt-pack (the sim's inflater: the boards use the ROM's)
CFLAGS    += -DPT_SIM_SWITCHES   # (the sim alone: PT_CARD2X=0 turns the 2x card off, the control; PT_VICONS_REVEAL=1 lights every trait for pictures)
APP_SRCS  += selftest_sdgift.c   # sand dollar gifts (0.4.2)
APP_SRCS  += ../common/swap.c selftest_swap.c   # FISH SWAP (0.4.3)
APP_SRCS  += selftest_clock_mode12.c   # a 12-hour clock chip after a soft restart: the next boot lives no hours that never happened (0.4.4 audit CK-1)
APP_SRCS  += selftest_clock_gate.c   # the boot's TIME CHECK gate (0.4.1, common/clock_gate.h)
APP_SRCS  += selftest_rtc_judge.c    # the boot's read of the clock chip: two reads alike (0.4.3, common/rtc_judge.h)
APP_SRCS  += selftest_homepower.c    # the Tab5's clock chip (RX8130CE) and battery meter (INA226) (0.4.4, rtc_judge.h rtcj_rx_*, gauge_2s.h)
APP_SRCS  += selftest_seam.c   # the 0.4.1 audit's link x progression soak (two tanks, two progressions)
APP_SRCS  += selftest_board_probe.c  # the firmware's board probe decision on the host (0.4.2, board_probe.h)
APP_SRCS  += selftest_old_keys.c  # 0.4.1's Wi-Fi keys while an update is not confirmed (0.4.2 audit r2 PW2-1, net_old_keys.h)
APP_SRCS  += selftest_charge_reason.c  # why the AXP2101's charger is stopped (0.4.2, axp2101_reason.h)
APP_SRCS  += selftest_blackbox.c  # THE BLACK BOX's ring in flash (0.4.3, firmware/main/blackbox_ring.c, built inside it)
APP_SRCS  += selftest_i2cguard.c  # THE I2C BUS GUARD's rule, the watch's night replayed (0.4.4, firmware/main/i2c_guard_rule.h)
APP_SRCS  += ../common/lib_thumbs.c   # ... and their two pictures in THE LIBRARY, baked (tools/gen_lib_thumbs.py)
APP_SRCS  += ../common/school.c ../common/piranha_spike.c   # THE MINNOWS and THE PIRANHA TANK (0.4.2: experimental tanks, shelf types 3 and 2)
APP_SRCS  += jelly_sim.c ../common/jelly.c   # THE JELLY TANK (habitat #2, the crew's experimental tank)
APP_SRCS  += selftest_xtclock.c   # the experimental tanks' clocks over days awake (0.4.2 audit r2, FW2-1)
APP_SRCS  += selftest_libload.c ../common/lib_pics.c   # THE LIBRARY opens at once, its pictures made behind it (0.4.2, common/lib_pics.h)
APP_SRCS  += selftest_xtnotice.c ../common/xt_notice.c   # THE EXPERIMENTAL TANK'S THANK-YOU, once per tank (0.4.3, common/xt_notice.h)
APP_SRCS  += selftest_jelly3.c   # UP TO THREE JELLY TANKS, one a theme (0.4.3, shelf_new_jelly)
APP_SRCS  += selftest_touch.c  # the FIRMWARE's touch port built on the host (0.4.1): touchhost/ stands in for ESP-IDF
APP_SRCS  += selftest_nightcards.c   # OWED CARDS: what the dark held, saved and said once the light is on (0.4.2, audit PW2-2 + PW2-3)
APP_SRCS  += selftest_night_badge.c   # FIRST FULL NIGHT'S SLEEP said at the boot that ends the night, in main.c's boot order (0.4.2, PR-2)
APP_SRCS  += selftest_dark_notices.c   # the dark holds notices; a fry's welcome waits for the light; a fish home from a visit saved at once (0.4.2)
APP_SRCS  += selftest_soc.c          # the audit's SOC seam harness: the octopus x the cap, the crab, dens, the shelf, the placement page (0.4.3 audit r1; the board's caches)
APP_SRCS  += selftest_octofw.c       # THE OCTOPUS'S PICTURE ON THE SECOND CORE against the portrait on the first (0.4.3 audit FW-1; a thread is core 1)
APP_SRCS  += selftest_octofind.c    # THE OCTOPUS'S NEXT FIND across a load, the find ledgers of a damaged save (0.4.3 audit PE-1, PE-5)
APP_SRCS  += selftest_octoclock.c   # THE OCTOPUS'S OWN CLOCK after days in the water: its picture where its body is (0.4.5 octoplace-045)
APP_SRCS  += selftest_shrimpclock.c  # THE SHRIMP'S PHASE after days awake: its legs neither race nor stop (0.4.5 octoplace-045)
APP_SRCS  += selftest_octokeep.c    # THE OCTOPUS bought and kept (0.4.3, docs/octopus.md)
APP_SRCS  += selftest_audit044.c   # the 0.4.4 audit's header-level findings, red until fixed (PW-2, PW-3, LK-2, TP-5): AUDIT044_FINDINGS=1, make audit044-findings
APP_SRCS  += selftest_svsweep.c   # DAMAGED BYTES in the 0.4.4 save: the tree's bytes, every paragon word (0.4.4 audit r1, SV; its findings: AUDIT044_FINDINGS=1)
APP_SRCS  += selftest_sh_share.c    # THE SEAHORSE'S SHARE OF THE PIECES in a grown tank (0.4.5, SPS-12); --sh-share measures
APP_SRCS  += selftest_tree.c        # THE FESTIVE TREE bought, kept, saved, its lights (0.4.4, docs/festive-tree.md)
APP_SRCS  += selftest_nightk.c      # THE LIGHT OFF ON THE BIG SCREENS: the picture takes off what the backlight's floor cannot (0.4.5)
APP_SRCS  += selftest_light_tap.c   # AUTO's double-tap puts the light out, movement hushed after (0.4.4, abumaia)
APP_SRCS  += selftest_boot_light.c   # a dark tank's boot / wake / swap plays no lights-out cue (0.4.3, C1704)
APP_SRCS  += selftest_critshelf.c   # THE CRITTER SHELF and the cap of five (0.4.2, docs/critter-shelf.md)
APP_SRCS  += selftest_full_reset.c   # the reset prompt's two choices: RESET THIS TANK, ERASE EVERYTHING (0.4.2)
APP_SRCS  += selftest_breedwait.c   # SELECTIVE BREEDING: a pair fish next door waits on every path; NEW FRY not staged while the pair cannot court (0.4.2 audit r2, SLP-1 / SPS-1)
APP_SRCS  += selftest_move.c   # THE TRAVEL BOWL: a fish moved between the tanks of one board (0.4.2, docs/move-fish-0.4.2.md)
APP_SRCS  += selftest_upgrade042.c   # THE 0.4.2 SAVE UPGRADE: whole boards written by 0.4.2 boot on this build with nothing lost (0.4.3 release prep)
APP_SRCS  += selftest_upgrade044.c   # THE 0.4.4 SAVE UPGRADE: whole boards written by 0.4.4 boot on this build with nothing lost (0.4.5 release prep)
APP_SRCS  += selftest_clock_rebase.c   # THE FIRST TIME SYNC: the shelf's stamps and a gift's day move with the clock (0.4.2 audit r2, PW2-4 / PW2-5)
APP_SRCS  += selftest_updhint.c       # A NEW VERSION NOTICED AT THE TIME CHECK: the DNS hint's reader and keeping (0.4.5, common/upd_hint.h)
APP_SRCS  += selftest_clock_check.c    # THE CLOCK CHECK: a chip that ran but is hours off is put right before the time away is lived (0.4.4, C1704)
APP_SRCS  += selftest_home.c   # A HARD BOOT LOADS THE MAIN TANK: which tank comes back, and the swap (0.4.2)
APP_SRCS  += selftest_pw.c   # (0.4.3 audit r1, reviewer PW: a harness)
APP_SRCS  += selftest_tab5save.c   # (0.4.5) --selftest-tab5-save: the Tab5 on battery saves every 120 s
APP_SRCS  += selftest_wifi3.c   # THREE SAVED NETWORKS (0.4.2, common/wifi_nets.h)
APP_SRCS  += selftest_ten.c   # TEN FISH on the big screens: the save's fish tail (0.4.3)
APP_SRCS  += updui_shot.c   # --selftest-updui and --updui-shot: the UPDATES page's two faces, and every state's picture (0.4.2)
APP_SRCS  += ../common/octopus.c ../common/octo.c   # THE OCTOPUS, a sim prototype (docs/octopus.md): --octopus, --octopus-shot
ifeq ($(strip $(P4)$(TAB5)),)   # THE POCKET BOARDS' PAGE ICONS (0.4.5, off by default): POCKET_ICONS_PAGED=1 builds icons_pz.c as tankcore's PT_POCKET_ICONS_PAGED does
APP_SRCS  += selftest_icon_page.c
ifneq ($(POCKET_ICONS_PAGED),)
APP_SRCS  := $(filter-out ../common/icons.c,$(APP_SRCS)) ../common/icons_pz.c
CFLAGS    += -DPT_POCKET_ICONS_PAGED=1 "-DICON_PAGED_Q="
SELFTESTS_PAGED := --selftest-icon-page
endif
endif
ifneq ($(strip $(P4)$(TAB5)),)   # THE BIG SCREENS' ICONS PACKED (0.4.5): their worlds build icons_z.c as the boards do; --selftest-icon-pack
APP_SRCS  := $(filter-out ../common/icons.c,$(APP_SRCS)) ../common/icons_z.c selftest_icon_pack.c
endif
OBJS      := $(patsubst %.c,$(BUILD)/%.o,$(filter-out ../common/%,$(APP_SRCS))) $(patsubst ../common/%.c,$(BUILD)/common/%.o,$(filter ../common/%,$(APP_SRCS)))

$(OUT): $(OBJS)
	$(CC) -o $@ $(OBJS) $(LDFLAGS)

SELFTESTS := --selftest-jelly --selftest-jelly-shelf --selftest --selftest-hunger --selftest-shop --selftest-battery \
             --selftest-pop --selftest-card --selftest-fishmore --selftest-keeper --selftest-fry --selftest-sleep --selftest-tend --selftest-llm \
             --selftest-saves --selftest-update --selftest-genes --selftest-passport --selftest-link --selftest-doors --selftest-fry-cap --selftest-visitors --selftest-r2soak --selftest-seam --selftest-give --selftest-swap --selftest-link-lk --selftest-advanced --selftest-model --selftest-restore --selftest-grasscache --selftest-floor --selftest-stack --selftest-shelf --selftest-shelf-safe --selftest-power-swap-noclock --selftest-shelf-away --selftest-temper --selftest-board --selftest-critter-nav --selftest-pumpkin-light --selftest-breather --selftest-hold --selftest-grassloop --selftest-grasspatch --selftest-touch-lock --selftest-shelf-rename --selftest-depth --selftest-footprint --selftest-bake-order --selftest-place --selftest-order-squares --square-boot --selftest-cave --selftest-roost --selftest-boot-show --selftest-front-keep --selftest-seahorse-stack --selftest-depth-pop --selftest-castle-keep --selftest-hold-emerge --selftest-seahorse-post --selftest-clock --selftest-under-card --selftest-fish-pair --selftest-crit-shelf
SELFTESTS += --selftest-coll-pages
SELFTESTS += --selftest-vicons --selftest-card2x-taps --selftest-card-golden   # the fish card's code-drawn icons pinned at 1x and 2x; the 2x card's taps; the whole card's golden (0.4.4, vicon_bench.c)
SELFTESTS += --selftest-coll-lab
SELFTESTS += --selftest-oldfish   # the creator leaves old fish exact: roster fish with no values run to the pre-creator hash (0.4.3)
SELFTESTS += --selftest-evo --selftest-evo-kept --selftest-sparkle --selftest-stretch --selftest-lab   # THE PARAGON (0.4.3): the roll, the family rule, the word, the passport, the gate, the page, the save
SELFTESTS += --selftest-linkver   # 0.4.3: the beacon carries the release (linkver_test.inc)
SELFTESTS += --selftest-linkclock   # 0.4.3: links past 24.86 days of uptime and across the ms wrap (linkclock_test.inc)
SELFTESTS += --selftest-decline   # DECLINED (0.4.4): NONE on the paragon's page, the 4-72 h awake wait, its sparkle hour, the re-offer, the word and the passport (decline_test.inc)
SELFTESTS += --selftest-linkfix   # the 0.4.3 audit r1 link fixes: SLB-2..5, SV-5, SLP-3, TP-7 (linkfix_test.inc)
SELFTESTS += --selftest-gaze   # MOVING EYES (0.4.3): only the pupil moves, never a stare behind, a glide, ahead out of every turn, on the finger
SELFTESTS += --selftest-look-once   # THE LOOK BACK, SIDE-ON (0.4.3): the model deciding - no part turn toward the glass, no stutter; the control still stutters
SELFTESTS += --selftest-nod   # THE NOD (0.4.3): the model deciding - a slow fish does not rock its pitch; the control still does; a climb still tilts
SELFTESTS += --selftest-nature-marks   # ITS NATURE's parent marks by shape and place, not colour alone (0.4.2 audit TP2-9)
SELFTESTS += --selftest-board-probe   # which board the chips say, the ES7210 at 0x40..0x43 (0.4.2: the 1.75C rev 1.1)
SELFTESTS += --selftest-old-keys   # 0.4.1's Wi-Fi keys stay while an update is not confirmed; a FORGET still erases them (0.4.2 audit r2 PW2-1)
SELFTESTS += --selftest-charge-reason   # the charger's stop reason from its registers (0.4.2: Hugo's pendant)
SELFTESTS += --selftest-blackbox   # THE BLACK BOX (0.4.3): the flash ring through wraps, reboots, a power cut, a stranger's bytes
SELFTESTS += --selftest-i2cguard   # THE I2C BUS GUARD (0.4.4): a held line, touch rests, the back-off, the watch's night of 671 useless recoveries replayed
SELFTESTS += --selftest-backgrounds   # THE BACKGROUNDS (0.4.1): each bakes the same twice, draws, has its layers, survives a save
SELFTESTS += --selftest-bg-golden     # the eight 0.4.1 backgrounds as main e8d49ea drew them, day and night, byte for byte (0.4.2 review)
SELFTESTS += --selftest-double-tap   # a double tap never buys: the shop, MY TANKS, a card's SELL (0.4 rc)
SELFTESTS += --selftest-sdgift   # sand dollar gifts: the book, the dial, the HUD's coin, two engines on a bad radio (0.4.2)
SELFTESTS += --selftest-gift-cut   # a given fish that comes back, the power cut at every write (0.4.1)
SELFTESTS += --selftest-buy-cut   # NEW TANK: a tank and its price, or neither, the power cut at every write (0.4.1)
SELFTESTS += --selftest-remove-cut   # REMOVE: the tank, or its refund, the power cut at every write (0.4.1)
SELFTESTS += --selftest-reset-farm   # the reset farm: a reset never pays the starting set again (0.4.1)
SELFTESTS += --selftest-reset-cut   # the reset: the wallet whole, the power cut at every write (0.4.1)
SELFTESTS += --selftest-fry-from   # where a fry came from: THE SHOP, or BORN TO ... NEXT DOOR. (0.4.1)
SELFTESTS += --selftest-audit-a   # the 0.4.1 audit's P1-P10 (docs/audit-0.4.1/README.md): each case fails before its fix
SELFTESTS += --selftest-audit-r1   # the 0.4.1 audit's round-1 fixes: each case fails before its fix
SELFTESTS += --selftest-audit-r2   # the 0.4.1 audit's round-2 saves fixes: each red before (docs/audit-0.4.1/round2/FIX-saves.md)
SELFTESTS += --selftest-farm --selftest-farm2   # the 0.4.1 audit's money loops (reviewer progression): every loop exact
SELFTESTS += --selftest-saves-audit   # round 1's saves harness, booting in main.c's order (reviewer saves)
SELFTESTS += --selftest-r2-saves   # refused shelf writes, the round-2 harness: ABDEF (C's and A's stuck runs are deferred R2S-3/R2S-6: reported)
SELFTESTS += --selftest-ss2   # every save path x round 2's fixes, X1-X8 (reviewer seam-saves; X9 deferred: SS2_X9=1)
SELFTESTS += --selftest-r2-marker   # the shelf's records read paid/applied by the marker, never the wallet (FIX-saves2.md): red before
SELFTESTS += --selftest-dr3 --selftest-dr3g --selftest-dr3h --selftest-dr3j   # the third review's probes (DLOQM; S, C and R by name): R1, R2 and the release candidate's journals, the reset's markers, the SWAP IN boot's refused save, swaps
SELFTESTS += --selftest-rv4 --selftest-rv4e   # the fourth review's: a carry left on the flash survives a later refused SWAP IN (R3's stamp reverted, F1; rv4d is R3 itself: by name)
SELFTESTS += --selftest-seam-saves   # every 0.4.1 save field across a save, a 0.4.0 upgrade, a swap (cut at every write), a reset (0.4.1 audit round 1)
SELFTESTS += --selftest-roost-pass   # the crab in its castle IN FRONT stays whole while an animal passes behind a piece it stands before (0.4, #help "Shrimp shadows?")
SELFTESTS += --selftest-roost-exit   # out of a shelter IN FRONT the crab takes the front lane: never the volcano over it in the arch (0.4, Strato on the square)
SELFTESTS += --selftest-crab-climb   # the crab climbing the volcano is in the volcano's stack: never over a piece ranked above it, from a foot clear of the pieces (0.4.2, Strato's pendant)
SELFTESTS += --selftest-crab-depth   # the crab climbing a volcano BEHIND is at the volcano's depth: under every frond before it (the sword plant, the seagrass) and every animal before it (0.4.2, Strato's square)
SELFTESTS += --selftest-plant-under  # the sword plant BEHIND / IN FRONT OF THE SEAGRASS: the stack, the loop patched from its page, the page, the save (0.4.1, Strato 11-05)
SELFTESTS += --selftest-plant-order  # the sword plant re-ranked on its page: the grass loop takes the new order at once (0.4, Strato on the square)
SELFTESTS += --selftest-pop-lanes    # an animal changes depth only where nothing shows the jump: the urchin on the crab, the crab in the grass, the walk home, the seahorse bed to bed (0.4, the layer hunt)
SELFTESTS += --selftest-clock-gate   # the boot's TIME CHECK: never more owed than 0.4.0, nothing owed where the network pays, cheaper (0.4.1)
SELFTESTS += --selftest-clock-mode12   # a 12-hour clock chip after an update's restart: no 8 or 12 hours lived that never happened (0.4.4 audit CK-1)
SELFTESTS += --selftest-rtc-judge    # one wrong read of the clock chip never sets the clock (0.4.3)
SELFTESTS += --selftest-rx8130 --selftest-gauge2s   # the Tab5's clock chip keeps time through a power cut; its battery's percent (0.4.4)
SELFTESTS += --selftest-night-cards   # OWED CARDS: a dark morning slept again, news earned in the dark - said once the light is on; cuts, a full queue, MY TANKS, an older save, a rollback, a reset (0.4.2, audit PW2-2 + PW2-3)
SELFTESTS += --selftest-night-badge   # FIRST FULL NIGHT'S SLEEP said once at the boot that ends the night; old badges, a stage in the night, an OTA, a SWAP IN, a restore: as before (0.4.2, audit PR-2)
SELFTESTS += --selftest-clock-rebase   # the first time sync's jump: a DORMANT shelved tank lives only its real time, a gift in flight keeps its day; ordinary spans, PAUSED, a night's gift: as before (0.4.2 audit r2, PW2-4 / PW2-5)
SELFTESTS += --selftest-updhint   # the update hint's DNS answer read strictly and its keeping: once a day, a decline kept, a forged hint undone (0.4.5)
SELFTESTS += --selftest-clock-check   # a chip back hours AHEAD or BEHIND with a network saved: the boot lives only real time, and cuts mid-correction live nothing extra (0.4.4, C1704)
SELFTESTS += --selftest-dark-notices  # light off: no card, no chime, no fry's welcome till the light is on (LOW BATTERY and three more apart); a fish home from a visit saved at once (0.4.2, Bananna's 5 am fry + audit T1-F1)
SELFTESTS += --selftest-boot-light   # a restored light is not a switch: no light cue at a boot or a wake, the keeper's still sound (0.4.3, C1704)
SELFTESTS += --selftest-light-tap    # AUTO's double-tap puts the light out, movement hushed 10 s after; MANUAL unchanged (0.4.4, lighttap-044)
SELFTESTS += --selftest-badge-depth   # a visitor's badge stands where the fish stands: before a piece IN FRONT it is before, behind what it is behind, no trail (0.4.3, abumaia's squares)
SELFTESTS += --selftest-touch-port   # the firmware's touch port: a firm press acts on every button, a slow CLOSE eats nothing, a page's double tap reaches nothing, MY TANKS over link mode keeps its holds (0.4.1)
SELFTESTS += --selftest-grassloop-through   # a fish THROUGH / BEHIND the grass, every moment of the loop as the boards draw it, the old way pixel for pixel (0.4.2, Strato on the square)
SELFTESTS += --selftest-grassloop-nomask    # a fish THROUGH the grass with no odd-frond masks (a plan held by PSRAM): loop and live frames alike (0.4.2, Strato on the square)
SELFTESTS += --selftest-grassloop-shrink    # the grass trimmed: the loop's band comes down and holds as many moments; grown back it grows; nibbles never replan it (0.4.2, Strato on the square)
SELFTESTS += --selftest-crit-names          # the critters' names: the card's NAME button on every board, the wheel, the save (0.4.2)
SELFTESTS += --selftest-icons              # the icons packed by palette: every pixel of every icon decodes exactly as its PNG (0.4.2, the app's room)
SELFTESTS += --selftest-vignette           # the vignette kept as one mirrored quarter: every pixel's alpha exact (0.4.2, the PSRAM census)
SELFTESTS += --selftest-settings-nav        # the settings foot + tiles hit where drawn on every board; GRAPHICS a door, its page (QUALITY, VIGNETTE, BACK, ONE MOMENT), device settings (0.4.2)
SELFTESTS += --selftest-vignette-off        # the VIGNETTE OFF and ON again: ON's frames exactly, OFF no darker, no stale loop, at LOW / MEDIUM / HIGH, bakes at frames' end and between (0.4.2)
SELFTESTS += --selftest-cuts                # THE RENDER CUTS move no pixel: 25,944 frames the old way and the new - three levels, day and night, the vignette, the volcano absent / BEHIND / IN FRONT, every depth, the seahorse in every pose and on the shelf (0.4.2; its control: make check-cuts-control)
SELFTESTS += --selftest-crit-cuts           # THE CRITTERS' CUTS move no pixel: 36,000 crab and urchin grids and 2,100 frames (the climb, the dark, a dig, a walk, a find, a scare, the cave under a fish; the volcano BEHIND / IN FRONT) the old way and the new (0.4.2; its control: make check-crit-cuts-control)
SELFTESTS += --selftest-gfx                 # GRAPHICS: LOW one still moment, MEDIUM half the moments by day and the night picture by night, the old way pixel for pixel, a plan only a crossing of MEDIUM, toggled the tank's state the same (0.4.2)
SELFTESTS += --selftest-gfx-high            # GRAPHICS HIGH and LOW: every scripted scenario's frames as 04a7a72's (the Mac's hashes; elsewhere said, not compared), and as HIGH's after a MEDIUM day and night (0.4.2 review)
SELFTESTS += --selftest-gfx-night           # GRAPHICS MEDIUM's night picture: the day's loop untouched all night, no bake at the light-on, core 1, mid-bake, refused, the pool, crossings (0.4.2)
SELFTESTS += --selftest-wifi3               # THREE SAVED NETWORKS: the list, the pick, the move from 0.4.1, the pages (0.4.2)
SELFTESTS += --selftest-updui               # THE UPDATES PAGE'S TWO FACES: UPDATES and WI-FI, one size of button, the door and BACK, doubles spent, ADD A NETWORK (0.4.2)
SELFTESTS += --selftest-back-overlap        # back from UPDATES a press where its BACK was (over LINK) is spent for 0.5 s, everything else at once; the GRAPHICS page as on main (0.4.2)
SELFTESTS += --selftest-nest                # SELECTIVE BREEDING: the unlock, pairs paid / refunded, the pair's fry, broken pairs, the save, the touch (0.4.2)
SELFTESTS += --selftest-breed-wait          # SELECTIVE BREEDING: a pair fish next door waits at a boot, a nap's wake, a forced birth (no refund, no stand-in); NEW FRY not staged while the pair cannot court (0.4.2 audit r2, SLP-1 / SPS-1)
SELFTESTS += --selftest-full-reset          # the reset prompt: RESET THIS TANK as it was, ERASE EVERYTHING only by its hold, the power cut at every write (0.4.2)
SELFTESTS += --selftest-move                # THE TRAVEL BOWL: a move there and back, the power cut and a refused write at every step, every refusal, the cards (0.4.2)
SELFTESTS += --selftest-upgrade-042         # THE 0.4.2 SAVE UPGRADE: four boards 0.4.2 wrote (testdata/upgrade-042) read as 0.4.2 read them, saves byte for byte (the rectangle), the 0.4.3 fields empty
SELFTESTS += --selftest-upgrade-044         # THE 0.4.4 SAVE UPGRADE: four boards 0.4.4 wrote (testdata/upgrade-044: the paragon, the lab, the octopus, the castle's stages, the tree) read as 0.4.4 read them, saves byte for byte (the rectangle); 0.4.5 adds no save field (its control: PT_UPG044_CONTROL=1 must FAIL)
SELFTESTS += --selftest-xtclock            # the experimental tanks' clocks at 1 h .. 60 days awake: even steps, a moving phase, a seamless lap (0.4.2 audit r2, FW2-1): red before
SELFTESTS += --selftest-libload            # THE LIBRARY opens at once: the page before any picture, the pictures 0.4.1's pixel for pixel, the bubbles, taps while loading, closed mid-load (0.4.2)
SELFTESTS += --selftest-xtnotice           # the experimental tank's thank-you: once per tank, never a fish tank, the touch rule, BOOT twice, the record, ERASE EVERYTHING (0.4.3)
SELFTESTS += --selftest-jelly3             # up to three jelly tanks: one a theme, REMOVE frees it, swaps, restarts, a full board, a 0.4.2 board, one thank-you (0.4.3)
SELFTESTS += --selftest-home               # A HARD BOOT LOADS THE MAIN TANK: the tank last on the glass, the swap whole, none left -> a new one, free (0.4.2)
SELFTESTS += --selftest-ten                 # TEN FISH on the big screens: fish past the head's six in the save's fish tail, an old home-tank save, a pocket tank's save (0.4.3)
SELFTESTS += --selftest-notice-flow       # 0.4.4 audit r1 (SPS): LIGHTS OUT once after AUTO, OLDER VERSION held in the dark, a STAGE card, READY then IS NOW A PARAGON, a queued READY dropped by NONE - through the real queue (sps_shots.inc)
SELFTESTS += --selftest-pe                # 0.4.4 audit r1 (PE): the tree bought and sold 20 times shelved and locked (no mint), a waiting fish's value, the tree's bits across a save; the decline wait across short sessions between boots (B: PE-2, fixed in RC9, asserted since r2); the re-offer measured (pe_test.inc)
SELFTESTS += --selftest-pe2               # 0.4.4 audit r2 (PE): E the decline wait's carry at its edges through a save (under a unit, a step, the 72 h top, the cap), an ended wait, 200 restarts; R every 15-bit word's three-code and back, the re-offer never draws a declined part (pe2_test.inc; F and M measure: PE2_MEASURE=1)
SELFTESTS += --selftest-svsweep           # 0.4.4 audit r1 (SV): every damaged value of the save's 2304..2319 and every paragon word - no crash, no sixth fish, the balance, a second load the same (selftest_svsweep.c; SV-2 and SV-4 asserted since r2 - SV-7; SV-6: AUDIT044_FINDINGS=1)
SELFTESTS += --selftest-back-press        # 0.4.5: BACK TO TANK on the update pages shows the press at once, every board (Help forum report)
ifdef P4      # the home tank's changed-tiles display path, against a full render (common/p4_tiles.c)
SELFTESTS += --selftest-tiles
SELFTESTS += --selftest-linkpage         # LINK's page and its cards as overlay tiles: the glass held against a whole render, and the cost a frame (0.4.3, 11-24)
SELFTESTS += --selftest-bigshop
SELFTESTS += --selftest-bigset
SELFTESTS += --selftest-bigshelf
SELFTESTS += --selftest-bigvis
SELFTESTS += --selftest-bigupd
SELFTESTS += --selftest-bigum
SELFTESTS += --selftest-home-wifi         # 0.4.4: THE BIG SCREENS' WI-FI - common/home_net.h's rules, and update mode's NOT YET (docs/home-wifi-0.4.4.md)
SELFTESTS += --selftest-wifi-update       # 0.4.5: THE BIG SCREENS' UPDATE OVER WI-FI - the C6's stage, a radio image only, every ending (docs/home-wifi-0.4.4.md 12)
SELFTESTS += --selftest-bigkb             # 0.4.5: THE BIG SCREENS' KEYBOARD (Strato 12-15) - 95 characters, CAPS, 63, slid off, gaps, quick taps
SELFTESTS += --selftest-um-wide           # 0.4.5: UPDATE MODE ACROSS THE GLASS (Strato 12-15) - no side menu, centered, taps where drawn
SELFTESTS += --selftest-pace
SELFTESTS += --selftest-card2x
SELFTESTS += --selftest-bigevo --selftest-bigreveal   # THE PARAGON on the big KEEPER page (its three states, EVOLVE's tap, a kept frame per change) and the 2x reveal's taps and HOLD (bigevo_test.inc)
SELFTESTS += --selftest-bigheld           # THE REVEAL KEPT AT 2X: the reveal's glass held against the whole 2x page every frame, a held frame's cost to a budget (bigheld_test.inc, 0.4.3 11-24)
SELFTESTS += --selftest-linknote          # 0.4.3: THE LINK DID NOT START, the big screens' note when the radio can't start (linknote_test.inc; its flag is parsed only under TANK_P4)
SELFTESTS += --selftest-smother-height    # 0.4.4: the grass smothers at the 1.8's height, not at half the glass (homefix_test.inc)
SELFTESTS += --selftest-calm-height       # 0.4.5: a Home Tank grown to its ceiling calms its fish as a pocket tank grown to its own (homefix_test.inc)
SELFTESTS += --selftest-left-edge         # 0.4.4: the bubble column reaches the left glass as near as the right; fish come to it (the real model; homefix_test.inc)
SELFTESTS += --selftest-dep-room
SELFTESTS += --selftest-keeper-panes      # THE WIDE PAGE KEPT on every pane of the keeper page (0.4.4)
SELFTESTS += --selftest-split             # THE GRASS ON TWO CORES: the back grass in two shares against one core, pixel for pixel (p4-perf 0.4.3)
SELFTESTS += --selftest-split-thread      # ... the second share on a real second thread
SELFTESTS += --selftest-look
SELFTESTS += --selftest-card-cover        # 0.4.4 audit r1 (TP): every drawn pixel of the bigger card's tools, NEXT and the card answers as itself (vicon_bench.c; TP-1's slop: AUDIT044_FINDINGS=1)
SELFTESTS += --selftest-side-keep         # 0.4.5: THE CARD'S NEIGHBOURS KEPT - the toolbox and NEXT kept against drawn whole, pixel for pixel, every look and every ground the shade meets (render.c)
SELFTESTS += --selftest-nightk            # 0.4.5: THE LIGHT OFF ON THE BIG SCREENS - the picture's share, its rounding (pages untouched), one bake a light-off, the slider's settle (selftest_nightk.c; the big screens only)
SELFTESTS := $(filter-out --selftest-evo-kept,$(SELFTESTS))   # (--selftest-evo-kept holds the pocket page at 1x: the big screens hold it at 2x - --selftest-bigheld; the HOLD: --evo-page-hold; its taps and HOLD at 2x: --selftest-bigreveal)
endif
ifdef TAB5
SELFTESTS += --selftest-tiles
SELFTESTS += --selftest-linkpage         # LINK's page and its cards as overlay tiles: the glass held against a whole render, and the cost a frame (0.4.3, 11-24)
SELFTESTS += --selftest-bigshop
SELFTESTS += --selftest-bigset
SELFTESTS += --selftest-tab5-save        # 0.4.5: the Tab5 on battery saves every 120 s - a power cut loses two minutes at most; 10 min everywhere else (selftest_tab5save.c)
SELFTESTS += --selftest-start-hold       # 0.4.5: the Tab5's way to START OVER - the SETTINGS title held 5 s opens the reset prompt; nothing sooner, no tap, no slide (the Tab5 only: PT_SWITCH_OFF)
SELFTESTS += --selftest-switch-off       # 0.4.4: the Tab5's SWITCH OFF - its row, the two pages (on battery / the cable in), the answers, the locked and padlock notes (tab5off-044; the Tab5 only: PT_SWITCH_OFF)
SELFTESTS += --selftest-bigshelf
SELFTESTS += --selftest-bigvis
SELFTESTS += --selftest-bigupd
SELFTESTS += --selftest-bigum
SELFTESTS += --selftest-home-wifi         # 0.4.4: THE BIG SCREENS' WI-FI - common/home_net.h's rules, and update mode's NOT YET (docs/home-wifi-0.4.4.md)
SELFTESTS += --selftest-wifi-update       # 0.4.5: THE BIG SCREENS' UPDATE OVER WI-FI - the C6's stage, a radio image only, every ending (docs/home-wifi-0.4.4.md 12)
SELFTESTS += --selftest-bigkb             # 0.4.5: THE BIG SCREENS' KEYBOARD (Strato 12-15) - 95 characters, CAPS, 63, slid off, gaps, quick taps
SELFTESTS += --selftest-um-wide           # 0.4.5: UPDATE MODE ACROSS THE GLASS (Strato 12-15) - no side menu, centered, taps where drawn
SELFTESTS += --selftest-pace
SELFTESTS += --selftest-card2x
SELFTESTS += --selftest-bigevo --selftest-bigreveal   # THE PARAGON on the big KEEPER page (its three states, EVOLVE's tap, a kept frame per change) and the 2x reveal's taps and HOLD (bigevo_test.inc)
SELFTESTS += --selftest-bigheld           # THE REVEAL KEPT AT 2X: the reveal's glass held against the whole 2x page every frame, a held frame's cost to a budget (bigheld_test.inc, 0.4.3 11-24)
SELFTESTS += --selftest-linknote          # 0.4.3: THE LINK DID NOT START, the big screens' note when the radio can't start (linknote_test.inc; its flag is parsed only under TANK_P4)
SELFTESTS += --selftest-smother-height    # 0.4.4: the grass smothers at the 1.8's height, not at half the glass (homefix_test.inc)
SELFTESTS += --selftest-calm-height       # 0.4.5: a Home Tank grown to its ceiling calms its fish as a pocket tank grown to its own (homefix_test.inc)
SELFTESTS += --selftest-left-edge         # 0.4.4: the bubble column reaches the left glass as near as the right; fish come to it (the real model; homefix_test.inc)
SELFTESTS += --selftest-dep-room
SELFTESTS += --selftest-keeper-panes      # THE WIDE PAGE KEPT on every pane of the keeper page (0.4.4)
SELFTESTS += --selftest-split             # THE GRASS ON TWO CORES: the back grass in two shares against one core, pixel for pixel (p4-perf 0.4.3)
SELFTESTS += --selftest-split-thread      # ... the second share on a real second thread
SELFTESTS += --selftest-look
SELFTESTS += --selftest-card-cover        # 0.4.4 audit r1 (TP): every drawn pixel of the bigger card's tools, NEXT and the card answers as itself (vicon_bench.c; TP-1's slop: AUDIT044_FINDINGS=1)
SELFTESTS += --selftest-side-keep         # 0.4.5: THE CARD'S NEIGHBOURS KEPT - the toolbox and NEXT kept against drawn whole, pixel for pixel, every look and every ground the shade meets (render.c)
SELFTESTS += --selftest-nightk            # 0.4.5: THE LIGHT OFF ON THE BIG SCREENS - the picture's share, its rounding (pages untouched), one bake a light-off, the slider's settle (selftest_nightk.c; the big screens only)
SELFTESTS := $(filter-out --selftest-evo-kept,$(SELFTESTS))   # (--selftest-evo-kept holds the pocket page at 1x: the big screens hold it at 2x - --selftest-bigheld; the HOLD: --evo-page-hold; its taps and HOLD at 2x: --selftest-bigreveal)
endif
# (never from the environment or the command line: a pocket tank's check must not lose tests)
override PT_BIG_WORLD := $(strip $(if $(P4)$(TAB5),1,))
# THE BIG SCREENS' LIST (0.4.3, docs/home-tank-0.4.3.md "The P4 world's tests"): 47 of the pocket tanks' tests are not
# run there until each is ported - they fail on what the test assumes, not on what the build does (each read 11-16):
#  - the grass loop, the grass cache, the restore mode and GRAPHICS' levels are not on these boards (the grass is drawn live)
BIG_NOT := --selftest-castle-keep --selftest-cuts --selftest-depth --selftest-fish-pair --selftest-gfx --selftest-gfx-high --selftest-gfx-night \
           --selftest-grasscache --selftest-grassloop --selftest-grassloop-through --selftest-grassloop-nomask --selftest-grassloop-shrink \
           --selftest-grasspatch --selftest-place --selftest-plant-order --selftest-plant-under --selftest-settings-nav --selftest-vignette-off --selftest-restore
#  - golden hashes of a pocket tank's frames
BIG_NOT += --selftest-bg-golden --selftest-libload
#  - "the save is 2200 B", or its fronds bit for bit (a big screen's save is 3272 B, its grass comes down to THE BIG SCREENS' CEILING at load)
#    (0.4.4 audit r1, SBG-9: crit-names, nest, sdgift, saves-audit, seam-saves and shelf-safe take the length from the build -
#    SIM_SAVE_BYTES - and run there now; night-cards' C6a reads the big save's p4_magic as a byte owed)
BIG_NOT += --selftest-fishmore --selftest-night-cards --selftest-breed-wait --selftest-saves
#  - staged for a 448 px tank, five fish, or grass that grows to 0.95 (the fronds are not where the test looks, the sixth row is not empty)
BIG_NOT += --selftest-cave --selftest-crab-climb --selftest-crab-depth --selftest-seahorse-stack --selftest-doors --selftest-visitors \
           --selftest-shop --selftest-pop --selftest-sleep --selftest-tend --selftest-backgrounds
#  - the keeper page there is the big screens' own (render_big.c): these know the small page's rows, card, foot and kept frames
BIG_NOT += --selftest-card --selftest-clock --selftest-under-card --selftest-keeper --selftest-touch-lock --selftest-move
#  - the 12-hour clock chip's fix (0.4.4 audit CK-1): the big screens' images keep the old path (rtc_port_pcf85063.c, TANK_P4) -
#    its test models the pocket boards' port, the round's included
BIG_NOT += --selftest-clock-mode12
#  - the sim's touch panel is a pocket tank's (--selftest-touch-port runs there since the 0.4.4 audit, TP-3: an identity panel, the groups
#    that know the pocket page's geometry skipped - selftest_touch.c TP_BIG_SKIP)
BIG_NOT += --selftest-advanced --selftest-back-overlap --selftest-full-reset
ifneq ($(PT_BIG_WORLD),)
SELFTESTS := $(filter-out $(BIG_NOT),$(SELFTESTS))
endif
# the dev repo does not track model/out (the public one does): NOMODEL=1 runs
SELFTESTS += --selftest-soc   # the octopus x the cap, the crab, its den changing under it, its front lane before pieces IN FRONT and their placement pages (0.4.3 audit SOC-1b, SOC-2, SOC-7)
SELFTESTS += --selftest-tree   # THE FESTIVE TREE: the shop, the shelf, the lock, the sale, the save and a rollback, the twinkle pinned, one night light (0.4.4)
SELFTESTS += --selftest-night-movers   # EVERY ANIMAL BY A NIGHT LIGHT TAKES IT: a fish, a shrimp, the crab on the sand and sheltered, the octopus in a den, the snail, the urchin, by the pumpkin and the tree (0.4.4, the review of tree-044)
SELFTESTS += --selftest-sh-trap      # THE SEAHORSE NEVER HANGS BETWEEN TWO PIECES: close pieces, its lane to change, it reaches a hold in 60 s with a few turns at most (0.4.4, #help 11-29)
SELFTESTS += --selftest-sh-pellet-turn   # a pellet each side out of reach: no turning back and forth; one in reach behind: one turn and the bite (0.4.4)
SELFTESTS += --selftest-sh-share   # THE SEAHORSE'S SHARE OF THE PIECES: grown grass and the castle, 15%+ of holds on it; five pieces, 4%+ each, the blades most; no piece, no draw; the castle alone in cut grass tower to tower as 0.4.4 (0.4.5, SPS-12)
# THE SEAHORSE IN SIGHT (0.4.5 release audit E): no post or sword leaf held under a piece, a piece put over its hold sends it off with no
# pop (counted frame by frame, 12 tanks), every post covered leaves it the grass, the outline table is the drawing. Every world (the
# pieces are the same size on all of them; the 0.4.5 gate: the square's C was never run); PT_SH_SEEN_OLD=1 is its control (every post
# offered, as 8e03d6fd had it): it must FAIL
SELFTESTS += --selftest-sh-seen
SH_SEEN_CONTROL = echo "RUN PT_SH_SEEN_OLD=1 $(OUT) --selftest-sh-seen (the control: every post offered - it must FAIL)"; if PT_SH_SEEN_OLD=1 ./$(OUT) --selftest-sh-seen > /dev/null; then echo "FAIL: sh-seen: the control passed - B, C and D prove nothing"; exit 1; else echo "sh-seen: the control fails (holds under a piece, a covered hold kept), as it must"; fi
SELFTESTS += --selftest-sh-trap-more   # the trap's other shapes: three in a row, the pumpkin and the tree, the stack alone, and the finger calls (the seahorse, and a fish by piece_exit) - none stuck, no pop (0.4.4, the read of efc1b813)
SELFTESTS += --selftest-octo-core1   # a portrait built while core 1 rasterizes keeps core 1's picture; no torn sack (0.4.3 audit FW-1)
SELFTESTS += --selftest-octo-find   # THE OCTOPUS'S NEXT FIND kept across a load; a damaged save's find ledgers clamped (0.4.3 audit PE-1, PE-5; V4's --v4-wait as F1)
SELFTESTS += --selftest-floor-octo   # A FLOOR CRITTER IN ITS FRONT LANE stands nearer than the octopus it is drawn over: no arm under its foot (Strato 11-23, the square); its tap, off the glass
SELFTESTS += --selftest-octo-den-move   # THE OCTOPUS's den moved, changed or shelved with it inside (0.4.3 audit SOC-2; the board's caches)
SELFTESTS += --selftest-octo-den --selftest-octo-keep   # THE OCTOPUS (a sim prototype): in its den and beside a piece IN FRONT, judged from frames (docs/render-stack.md)
SELFTESTS += --selftest-octo-clock    # THE OCTOPUS'S OWN CLOCK after 0 to 30 days: its picture with its body, a tap on it, its coin, the turn on core 1's path (0.4.5, #help 12-06; its control: PT_CLOCK_WRAP_OFF=1 must FAIL)
SELFTESTS += --selftest-shrimp-clock   # THE SHRIMP'S PHASE after 0 to 30 days awake: their legs neither race nor stop (0.4.5; its control: PT_CLOCK_WRAP_OFF=1 must FAIL)
# the same checks without the LLM selftest, for a checkout with no model
ifdef NOMODEL
SELFTESTS := $(filter-out --selftest-llm --selftest-model --selftest-look-once --selftest-nod --selftest-left-edge,$(SELFTESTS))
endif

# `make check` tests the rectangle; `make ROUND=1 check` / `make WATCH=1 check` /
# `make SQUARE=1 check` the same selftests in that board's world; `make check-all`
# all four - the gate for anything in common/ (docs/BOARDS.md)
# GRAPHICS (0.4.2): the grass loop's own tests again at LOW (one moment of HIGH's plan, still day and night) and MEDIUM (HIGH by day, a night loop by night)
SELFTESTS += --selftest-den-shade --selftest-crab-walkin   # THE DEN'S SHADE on what is inside only, none with its lamp on; the crab into its shelter whole, its feet on the line (Strato 11-22, 0.4.3)
SELFTESTS += --selftest-den                # THE CASTLE IN THREE STAGES, A SOLID BACK: no leaf over the crab in the den, the shape by the stage, the baked lights, the den's floor, the shop's upgrades, the save (0.4.3)
SELFTESTS_LOW := --selftest-grassloop --selftest-grassloop-through --selftest-grassloop-nomask --selftest-grassloop-shrink --selftest-grasspatch
ifneq ($(PT_BIG_WORLD),)
SELFTESTS += --selftest-bgt-pack   # (0.4.5) the packed background pictures unpacked whole, and a failed unpack drawing none
SELFTESTS += --selftest-icon-pack   # (0.4.5) the packed icons unpacked as icons.c's pixels, a failed unpack drawing none
endif
ifneq ($(PT_BIG_WORLD),)     # (the big screens: the list above alone - no loop for GRAPHICS' levels to act on, no crab-depth legs)
check: $(OUT)
	@set -e; for test in $(SELFTESTS); do echo "RUN $(OUT) $$test"; ./$(OUT) "$$test"; done
	@echo "RUN PT_AIRSTONE_OLD=1 $(OUT) --selftest-den (the control: it must FAIL)"; n=$$(PT_AIRSTONE_OLD=1 ./$(OUT) --selftest-den | grep -c -E "^FAIL: den: I: [(]c/d[)]"); if [ "$$n" != 26 ]; then echo "FAIL: den: the airstone control: $$n of the 26 cells where the stone meets a piece failed with the stone drawn whole - the test proves nothing"; exit 1; else echo "den: the airstone control fails all 26 cells where the stone meets a piece, as it must"; fi
	@echo "RUN PT_AIRSTONE_FRONT_ONLY=1 $(OUT) --selftest-den (the second control: it must FAIL)"; n=$$(PT_AIRSTONE_FRONT_ONLY=1 ./$(OUT) --selftest-den | grep -c -E "^FAIL: den: I: [(]c/d[)] .*(castle|coral) BEHIND"); if [ "$$n" != 15 ]; then echo "FAIL: den: the airstone control (IN FRONT only): $$n of the 15 cells with a piece BEHIND failed - the test proves nothing"; exit 1; else echo "den: the IN FRONT only control fails all 15 cells with a piece BEHIND, as it must"; fi
	@echo "RUN PT_AIRSTONE_MOUND_IN=1 $(OUT) --selftest-den (the mound control: it must FAIL)"; n=$$(PT_AIRSTONE_MOUND_IN=1 ./$(OUT) --selftest-den | grep -c -E "^FAIL: den: K: [(]m[)]"); if [ "$$n" != 5 ]; then echo "FAIL: den: the mound control: $$n of the 5 mound cells failed with the stone cut by the mound - the test proves nothing"; exit 1; else echo "den: the mound control fails all 5 mound cells, as it must"; fi
	@echo "RUN PT_AIRSTONE_FREEZE=1 $(OUT) --selftest-den (the stale-mask control: it must FAIL)"; n=$$(PT_AIRSTONE_FREEZE=1 ./$(OUT) --selftest-den | grep -c -E "^FAIL: den: I: [(]e[)] .*freshly baked"); if [ "$$n" != 4 ]; then echo "FAIL: den: the stale-mask control: $$n of the 4 change cells failed (e) with the cut frozen - the test proves nothing"; exit 1; else echo "den: the stale-mask control fails (e) in all 4 change cells, as it must"; fi
	@echo "RUN PT_BURST_OFF=1 PT_TOUCH_ONLY=notice_burst $(OUT) --selftest-touch-port (the control: it must FAIL A B1 C1 D E H I and only those)"; got=$$(PT_BURST_OFF=1 PT_TOUCH_ONLY=notice_burst ./$(OUT) --selftest-touch-port | grep -o -E "^FAIL: touch-port: feeding burst [A-Z][0-9]?" | sed "s/.*burst //" | sort -u | tr "\n" " "); if [ "$$got" != "A B1 C1 D E H I " ]; then echo "FAIL: touch-port: the feeding burst control failed [$$got], want [A B1 C1 D E H I ] - the test proves nothing, or a case the burst must not touch moved"; exit 1; else echo "touch-port: the feeding burst control fails A B1 C1 D E H I and passes B2 C2 E2 F G J, as it must"; fi
	@echo "RUN PT_ICONPACK_CONTROL=1 $(OUT) --selftest-icon-pack (the control: it must FAIL)"; if PT_ICONPACK_CONTROL=1 ./$(OUT) --selftest-icon-pack > /dev/null; then echo "FAIL: icon-pack: the control passed - the test proves nothing"; exit 1; else echo "icon-pack: the control fails, as it must"; fi
	@echo "RUN PW_ONLY=ABCDEFNTSWZRQ $(OUT) --selftest-pw (as the pocket tanks', W included - and the 0.4.4 audit's T and S: THE FESTIVE TREE cut at every write of its deeds and its save round trip; MY TANKS with the tree and a waiting fish, SWAP IN cut at every write; r2: Z the declined three and the wait follow their fish when the rows shift, R NONE cut at every write on the last slot (fish 10, the tail), Q ten waiting fish through the backup page's new-tank copy - node)"; PW_ONLY=ABCDEFNTSWZRQ SBG_SITE=$(abspath ../site/src/assets/tankbackup.js) ./$(OUT) --selftest-pw
	@echo "RUN PT_SPLIT_TREE=1 $(OUT) --selftest-split-thread (0.4.4 audit STR: the tree lit too - both night lights on two cores)"; PT_SPLIT_TREE=1 ./$(OUT) --selftest-split-thread
	@echo "RUN SEAM_DECLINE=1 SEAM_EVENTS=600 $(OUT) --selftest-seam (0.4.4 audit r2 SLP: the seam soak with declines - books4, the declined three every frame: an elder's only, never a visitor's or an arrival's, kept at NONE, a cut, a saved reboot; the re-offer leaves them out)"; SEAM_DECLINE=1 SEAM_EVENTS=600 ./$(OUT) --selftest-seam
	@echo "RUN PT_SH_SHARE_OLD=1 $(OUT) --selftest-sh-share (the control: 0.4.4's rule, the tree's draw alone - it must FAIL)"; if PT_SH_SHARE_OLD=1 ./$(OUT) --selftest-sh-share > /dev/null; then echo "FAIL: sh-share: the control passed - A and B prove nothing"; exit 1; else echo "sh-share: the control fails (no holds on the castle, coral, reef or volcano), as it must"; fi
	@$(SH_SEEN_CONTROL)
	@echo "RUN ODG_BREAK=1 $(OUT) --selftest-octo-den-move (a2's control: a buffer said to hold the scene with nothing put back - it must FAIL)"; if ODG_BREAK=1 ./$(OUT) --selftest-octo-den-move > /dev/null; then echo "FAIL: octo-den-move: a2's control passed - it sees no leftover"; exit 1; else echo "octo-den-move: a2's control fails, as it must"; fi
	@echo "RUN PT_OCTO_DENMOVE_OLD=1 $(OUT) --selftest-octo-den-move (the control: its picture left at the old door - it must FAIL)"; if PT_OCTO_DENMOVE_OLD=1 ./$(OUT) --selftest-octo-den-move > /dev/null; then echo "FAIL: octo-den-move: the control passed - a proves nothing"; exit 1; else echo "octo-den-move: the control fails, as it must"; fi
	@set -e; for test in --selftest-octo-clock --selftest-shrimp-clock; do echo "RUN PT_CLOCK_WRAP_OFF=1 $(OUT) $$test (the control: the clock never turned back, as 0.4.4 - it must FAIL)"; if PT_CLOCK_WRAP_OFF=1 ./$(OUT) "$$test" > /dev/null; then echo "FAIL: $$test: the control passed - the test proves nothing"; exit 1; else echo "$$test: the control fails, as it must"; fi; done
	@echo "RUN $(OUT) --selftest-sbg-stale (0.4.4 audit SBG: 2b, one FIRST HOLD-APPROACH card across a key tap 35 s after it - SBG-4, fixed in RC9; the rest measures)"; ./$(OUT) --selftest-sbg-stale
	@set -e; for m in 0 1; do echo "RUN SBG2_IDLE=2 $(OUT) --sbg2-show $$m (0.4.4 audit r2 SBG: the big screens' boot show x the night lights - 0: a day start, the light off after; 1: AUTO, the light off by itself during the show)"; SBG2_IDLE=2 ./$(OUT) --sbg2-show $$m; done
	@# (the audit r2's control `--sbg2-show 2` - a show begun at night, main.c's gate bypassed - is not wired: it failed on render.c's
	@#  old precondition, which RC10's glowfix-044 removed (the lights kept every frame), so it now passes and controls nothing; run by hand)
else
check: $(OUT)
	@set -e; for test in $(SELFTESTS); do echo "RUN $(OUT) $$test"; ./$(OUT) "$$test"; done
	@echo "RUN PT_UPG044_CONTROL=1 $(OUT) --selftest-upgrade-044 (the control: one byte of a 0.4.4 save flipped - it must FAIL)"; if PT_UPG044_CONTROL=1 ./$(OUT) --selftest-upgrade-044 > /dev/null; then echo "FAIL: upgrade-044: the control passed - the test proves nothing"; exit 1; else echo "upgrade-044: the control fails, as it must"; fi
	@set -e; for test in $(SELFTESTS_PAGED); do echo "RUN $(OUT) $$test (POCKET_ICONS_PAGED)"; ./$(OUT) "$$test"; done
	@if [ -n "$(SELFTESTS_PAGED)" ]; then echo "RUN PT_ICONPAGE_CONTROL=1 $(OUT) --selftest-icon-page (the control: it must FAIL)"; if PT_ICONPAGE_CONTROL=1 ./$(OUT) --selftest-icon-page > /dev/null; then echo "FAIL: icon-page: the control passed - the test proves nothing"; exit 1; else echo "icon-page: the control fails, as it must"; fi; fi
	@set -e; for test in $(SELFTESTS_LOW); do echo "RUN PT_GFX=low $(OUT) $$test"; PT_GFX=low ./$(OUT) "$$test"; done
	@set -e; for test in $(SELFTESTS_LOW); do echo "RUN PT_GFX=medium $(OUT) $$test"; PT_GFX=medium ./$(OUT) "$$test"; done
	@set -e; for g in low medium; do echo "RUN PT_GFX=$$g $(OUT) --selftest-crab-depth"; PT_CD_SHORT=1 PT_GFX=$$g ./$(OUT) --selftest-crab-depth; done
	@echo "RUN PW_ONLY=ABCDEFNTSWZRQ $(OUT) --selftest-pw (0.4.4 audit r2: Z the declined three and the wait follow their fish when the rows shift (a sale, a power-off), R NONE cut at every write on the last slot of a full tank, Q the waiting fish through the backup page's new-tank copy (node, site/src/assets/tankbackup.js); 0.4.4 audit r1 W: the decline wait across power-offs, the re-offer without the declined three, FIRST HOLD-APPROACH and FIRST MEAL saved; 0.4.4: NONE saved at once and its wait across restarts and sleep; 0.4.3 audit r1: the octopus's next find across boots and a coin held up at a deep sleep (PW-1, PW-2); KEEP saved at once (SV-3); a power cut at every write of the LAB unlock and pour, the octopus buy, the castle upgrade; the sparkle across a night; 0.4.4 audit r1 (SSV): T, THE FESTIVE TREE cut at every write of its deeds and its save round trip, S, MY TANKS with the tree and a waiting fish, SWAP IN cut at every write)"; PW_ONLY=ABCDEFNTSWZRQ SBG_SITE=$(abspath ../site/src/assets/tankbackup.js) ./$(OUT) --selftest-pw
	@echo "RUN $(OUT) --selftest-light-flip (0.4.4 audit STR C: the light flipped 43 times mid-bake at LOW and MEDIUM, the pumpkin and the tree lit - the settled frame the never-flipped one's)"; ./$(OUT) --selftest-light-flip
	@echo "RUN $(OUT) --selftest-boot-show-lights (0.4.4 audit STR-1, fixed in RC9: the boot show at night on MEDIUM keeps the pumpkin's and the tree's glow)"; ./$(OUT) --selftest-boot-show-lights
	@echo "RUN $(OUT) --selftest-str2-boot (0.4.4 audit r2 STR: the same in main.c's own loading order, LOW, MEDIUM and HIGH asserted - STR2-1 fixed in RC10)"; ./$(OUT) --selftest-str2-boot
	@echo "RUN SEAM_DECLINE=1 SEAM_EVENTS=600 $(OUT) --selftest-seam (0.4.4 audit r2 SLP: the seam soak with declines - books4, the declined three every frame: an elder's only, never a visitor's or an arrival's, kept at NONE, a cut, a saved reboot; the re-offer leaves them out)"; SEAM_DECLINE=1 SEAM_EVENTS=600 ./$(OUT) --selftest-seam
	@echo "RUN PT_SH_SHARE_OLD=1 $(OUT) --selftest-sh-share (the control: 0.4.4's rule, the tree's draw alone - it must FAIL)"; if PT_SH_SHARE_OLD=1 ./$(OUT) --selftest-sh-share > /dev/null; then echo "FAIL: sh-share: the control passed - A and B prove nothing"; exit 1; else echo "sh-share: the control fails (no holds on the castle, coral, reef or volcano), as it must"; fi
	@$(SH_SEEN_CONTROL)
	@echo "RUN ODG_BREAK=1 $(OUT) --selftest-octo-den-move (a2's control: a buffer said to hold the scene with nothing put back - it must FAIL)"; if ODG_BREAK=1 ./$(OUT) --selftest-octo-den-move > /dev/null; then echo "FAIL: octo-den-move: a2's control passed - it sees no leftover"; exit 1; else echo "octo-den-move: a2's control fails, as it must"; fi
	@echo "RUN PT_OCTO_DENMOVE_OLD=1 $(OUT) --selftest-octo-den-move (the control: its picture left at the old door - it must FAIL)"; if PT_OCTO_DENMOVE_OLD=1 ./$(OUT) --selftest-octo-den-move > /dev/null; then echo "FAIL: octo-den-move: the control passed - a proves nothing"; exit 1; else echo "octo-den-move: the control fails, as it must"; fi
	@set -e; for test in --selftest-octo-clock --selftest-shrimp-clock; do echo "RUN PT_CLOCK_WRAP_OFF=1 $(OUT) $$test (the control: the clock never turned back, as 0.4.4 - it must FAIL)"; if PT_CLOCK_WRAP_OFF=1 ./$(OUT) "$$test" > /dev/null; then echo "FAIL: $$test: the control passed - the test proves nothing"; exit 1; else echo "$$test: the control fails, as it must"; fi; done
	@$(MAKE) --no-print-directory check-mix-control
	@echo "RUN PT_VIG=off $(OUT) --selftest-crab-depth"; PT_CD_SHORT=1 PT_VIG=off ./$(OUT) --selftest-crab-depth
	@set -e; for test in --selftest-octo-den --selftest-octo-den-move --selftest-octo-keep; do echo "RUN PT_OCTO_ASYNC=1 $(OUT) $$test (the board's way: its picture rasterized on the second core, a frame behind)"; PT_OCTO_ASYNC=1 ./$(OUT) "$$test"; done
	@echo "RUN PT_CLIMB_GRASS_OLD=1 $(OUT) --selftest-crab-depth (the control: it must FAIL)"; if PT_CD_SHORT=1 PT_CLIMB_GRASS_OLD=1 ./$(OUT) --selftest-crab-depth > /dev/null; then echo "FAIL: crab-depth: the control passed - the test proves nothing"; exit 1; else echo "crab-depth: the control fails, as it must"; fi
	@echo "RUN PT_BOOT_LIGHT_OLD=1 $(OUT) --selftest-boot-light (the control: it must FAIL)"; if PT_BOOT_LIGHT_OLD=1 ./$(OUT) --selftest-boot-light > /dev/null; then echo "FAIL: boot-light: the control passed - the test proves nothing"; exit 1; else echo "boot-light: the control fails, as it must"; fi
	@echo "RUN PT_BADGE_OLD=1 $(OUT) --selftest-badge-depth (the control: it must FAIL)"; if PT_BADGE_OLD=1 ./$(OUT) --selftest-badge-depth > /dev/null; then echo "FAIL: badge-depth: the control passed - the test proves nothing"; exit 1; else echo "badge-depth: the control fails, as it must"; fi
	@echo "RUN PT_DEN_OPEN=1 $(OUT) --selftest-den (the control: it must FAIL)"; n=$$(PT_DEN_OPEN=1 ./$(OUT) --selftest-den | grep -c -E "^FAIL: den: (A: stage [123], the plant UNDER|B: a castle IN FRONT)"); if [ "$$n" != 4 ]; then echo "FAIL: den: the control: $$n of A's three and B's one failed with the den open - the test proves nothing"; exit 1; else echo "den: the control fails A (every stage) and B, as it must"; fi
	@echo "RUN PT_BURST_OFF=1 PT_TOUCH_ONLY=notice_burst $(OUT) --selftest-touch-port (the control: it must FAIL A B1 C1 D E H I and only those)"; got=$$(PT_BURST_OFF=1 PT_TOUCH_ONLY=notice_burst ./$(OUT) --selftest-touch-port | grep -o -E "^FAIL: touch-port: feeding burst [A-Z][0-9]?" | sed "s/.*burst //" | sort -u | tr "\n" " "); if [ "$$got" != "A B1 C1 D E H I " ]; then echo "FAIL: touch-port: the feeding burst control failed [$$got], want [A B1 C1 D E H I ] - the test proves nothing, or a case the burst must not touch moved"; exit 1; else echo "touch-port: the feeding burst control fails A B1 C1 D E H I and passes B2 C2 E2 F G J, as it must"; fi
	@echo "RUN PT_AIRSTONE_OLD=1 $(OUT) --selftest-den (the control: it must FAIL)"; n=$$(PT_AIRSTONE_OLD=1 ./$(OUT) --selftest-den | grep -c -E "^FAIL: den: I: [(]c/d[)]"); if [ "$$n" != 26 ]; then echo "FAIL: den: the airstone control: $$n of the 26 cells where the stone meets a piece failed with the stone drawn whole - the test proves nothing"; exit 1; else echo "den: the airstone control fails all 26 cells where the stone meets a piece, as it must"; fi
	@echo "RUN PT_AIRSTONE_FRONT_ONLY=1 $(OUT) --selftest-den (the second control: it must FAIL)"; n=$$(PT_AIRSTONE_FRONT_ONLY=1 ./$(OUT) --selftest-den | grep -c -E "^FAIL: den: I: [(]c/d[)] .*(castle|coral) BEHIND"); if [ "$$n" != 15 ]; then echo "FAIL: den: the airstone control (IN FRONT only): $$n of the 15 cells with a piece BEHIND failed - the test proves nothing"; exit 1; else echo "den: the IN FRONT only control fails all 15 cells with a piece BEHIND, as it must"; fi
	@echo "RUN PT_AIRSTONE_MOUND_IN=1 $(OUT) --selftest-den (the mound control: it must FAIL)"; n=$$(PT_AIRSTONE_MOUND_IN=1 ./$(OUT) --selftest-den | grep -c -E "^FAIL: den: K: [(]m[)]"); if [ "$$n" != 5 ]; then echo "FAIL: den: the mound control: $$n of the 5 mound cells failed with the stone cut by the mound - the test proves nothing"; exit 1; else echo "den: the mound control fails all 5 mound cells, as it must"; fi
	@echo "RUN PT_AIRSTONE_FREEZE=1 $(OUT) --selftest-den (the stale-mask control: it must FAIL)"; n=$$(PT_AIRSTONE_FREEZE=1 ./$(OUT) --selftest-den | grep -c -E "^FAIL: den: I: [(]e[)] .*freshly baked"); if [ "$$n" != 4 ]; then echo "FAIL: den: the stale-mask control: $$n of the 4 change cells failed (e) with the cut frozen - the test proves nothing"; exit 1; else echo "den: the stale-mask control fails (e) in all 4 change cells, as it must"; fi
	@echo "RUN PT_DEN_V=0 $(OUT) --selftest-den-shade (the control: it must FAIL)"; if PT_DEN_V=0 ./$(OUT) --selftest-den-shade > /dev/null; then echo "FAIL: den-shade: the control (the flat tint over the opening) passed - the test proves nothing"; exit 1; else echo "den-shade: the control fails (the flat tint over the opening)"; fi
	@echo "RUN PT_BB_NOCRC=1 $(OUT) --selftest-blackbox (the control: a ring that believes any header - it must FAIL)"; if PT_BB_NOCRC=1 ./$(OUT) --selftest-blackbox > /dev/null; then echo "FAIL: blackbox: the control passed - the test proves nothing"; exit 1; else echo "blackbox: the control fails, as it must"; fi
	@echo "RUN PT_LOOP_ONE_LIGHT=1 $(OUT) --selftest-tree (the control: the grass loop's bake with the first light only - it must FAIL)"; if PT_LOOP_ONE_LIGHT=1 ./$(OUT) --selftest-tree > /dev/null; then echo "FAIL: tree: the control passed - G proves nothing"; exit 1; else echo "tree: the control fails (G: the loop's fronds by the tree unlit), as it must"; fi
	@echo "RUN PT_STACK_SHADOW_OLD=1 $(OUT) --selftest-stack (the control: the tree's contact shadow counted as the tree - it must FAIL)"; if PT_STACK_SHADOW_OLD=1 ./$(OUT) --selftest-stack > /dev/null; then echo "FAIL: stack: the control passed - the tree's cells prove nothing"; exit 1; else echo "stack: the control fails (the tree's back-lane cells on its shadow), as it must"; fi
	@echo "RUN PT_I2C_OLDRULE=1 $(OUT) --selftest-i2cguard (the control: 0.4.3's rule - it must FAIL)"; if PT_I2C_OLDRULE=1 ./$(OUT) --selftest-i2cguard > /dev/null; then echo "FAIL: i2cguard: the control passed - the test proves nothing"; exit 1; else echo "i2cguard: the control fails, as it must"; fi
	@echo "RUN PT_I2C_NOHOLDER=1 $(OUT) --selftest-i2cguard (the control: the clears without the touch chip's reset, as 0.4.4 - it must FAIL 9b and 9e and only those)"; got=$$(PT_I2C_NOHOLDER=1 ./$(OUT) --selftest-i2cguard | grep -o -E "^FAIL: i2cguard: 9[a-z]" | sed "s/.*: //" | sort -u | tr "\n" " "); if [ "$$got" != "9b 9e " ]; then echo "FAIL: i2cguard: the no-touch-reset control failed [$$got], want [9b 9e ] - the test proves nothing"; exit 1; else echo "i2cguard: the no-touch-reset control fails 9b and 9e, as it must"; fi
	@echo "RUN PT_I2C_NOWAIT=1 $(OUT) --selftest-i2cguard (the control: the touch chip pulsed with no wait - it must FAIL 9f and 9i and only those)"; got=$$(PT_I2C_NOWAIT=1 ./$(OUT) --selftest-i2cguard | grep -o -E "^FAIL: i2cguard: 9[a-z]" | sed "s/.*: //" | sort -u | tr "\n" " "); if [ "$$got" != "9f 9i " ]; then echo "FAIL: i2cguard: the no-wait control failed [$$got], want [9f 9i ] - the test proves nothing"; exit 1; else echo "i2cguard: the no-wait control fails 9f and 9i, as it must"; fi
	@echo "RUN PT_I2C_BOOTSTUCK_ALL=1 $(OUT) --selftest-i2cguard (the control: a held boot refused on every board, as 65b9d9e9 - it must FAIL 9j and only 9j)"; got=$$(PT_I2C_BOOTSTUCK_ALL=1 ./$(OUT) --selftest-i2cguard | grep -o -E "^FAIL: i2cguard: 9[a-z]" | sed "s/.*: //" | sort -u | tr "\n" " "); if [ "$$got" != "9j " ]; then echo "FAIL: i2cguard: the boot-everywhere control failed [$$got], want [9j ] - the test proves nothing"; exit 1; else echo "i2cguard: the boot-everywhere control fails 9j, as it must"; fi
	@echo "RUN PT_CRAB_ARCH_OLD=1 $(OUT) --selftest-crab-walkin (the control: it must FAIL)"; if PT_CRAB_ARCH_OLD=1 ./$(OUT) --selftest-crab-walkin > /dev/null; then echo "FAIL: crab-walkin: the control (in with its middle at the arch's edge) passed - the test proves nothing"; exit 1; else echo "crab-walkin: the control fails (in with its middle at the arch's edge)"; fi
endif

# --selftest-cuts' control: THE RENDER CUTS broken on purpose in render.c alone (PT_CUT_BREAK 1: the lay's mask not begun from its
# band's; 2: the seahorse's spiral kept whatever its sweep; 3: the moment's mask held from one frame to the next; 4: the tail stamp's
# early-out a tenth too eager) - each build must FAIL
# (it leaves $(OUT)-cutbreak and its logs in $(BUILD))
check-cuts-control: $(OUT)
	@set -e; for b in 1 2 3 4; do \
	  $(CC) $(CFLAGS) -DPT_CUT_BREAK=$$b -c ../common/render.c -o $(BUILD)/render-cutbreak.o; \
	  $(CC) -o $(OUT)-cutbreak $(filter-out $(BUILD)/common/render.o,$(OBJS)) $(BUILD)/render-cutbreak.o $(LDFLAGS); \
	  echo "RUN $(OUT)-cutbreak --selftest-cuts (PT_CUT_BREAK=$$b, the control: it must FAIL)"; \
	  if ./$(OUT)-cutbreak --selftest-cuts > $(BUILD)/cutbreak-$$b.log; then echo "FAIL: cuts: control $$b passed - the test proves nothing"; exit 1; \
	  else echo "cuts: control $$b fails, as it must ($$(grep -c '^FAIL' $(BUILD)/cutbreak-$$b.log) FAIL lines)"; fi; done

# --selftest-crit-cuts' control: THE CRITTERS' CUTS broken on purpose in render.c alone (PT_CUT_BREAK 5: the urchin's spines' boxes too
# small, 6: the crab's tilted sampler's, 7: its claws' and eyes', 8: the front slot's hold a word short) - each build must FAIL
check-crit-cuts-control: $(OUT)
	@set -e; for b in 5 6 7 8; do \
	  $(CC) $(CFLAGS) -DPT_CUT_BREAK=$$b -c ../common/render.c -o $(BUILD)/render-cutbreak.o; \
	  $(CC) -o $(OUT)-cutbreak $(filter-out $(BUILD)/common/render.o,$(OBJS)) $(BUILD)/render-cutbreak.o $(LDFLAGS); \
	  echo "RUN $(OUT)-cutbreak --selftest-crit-cuts (PT_CUT_BREAK=$$b, the control: it must FAIL)"; \
	  if ./$(OUT)-cutbreak --selftest-crit-cuts > $(BUILD)/critbreak-$$b.log; then echo "FAIL: crit-cuts: control $$b passed - the test proves nothing"; exit 1; \
	  else echo "crit-cuts: control $$b fails, as it must ($$(grep -c '^FAIL' $(BUILD)/critbreak-$$b.log) FAIL lines)"; fi; done

# --selftest-tree's control for the tree lights' glow (0.4.4 audit r1, STR; the release doc's "Tree lights test" known item): render.c
# built with 0.4.4 RC6's UNSIGNED px565_mix (a channel darker than the light's wraps to ~4e9) - --selftest-tree I must FAIL (LAGOON,
# REEF WALLS, MANGROVES step 24). The old mix is made by sed from ../common/render.c into $(BUILD) (common/ stays the build's own); if
# the line it rewrites moves, the control says so and stops. (The old code's float-to-int of ~4e9 is undefined in C: on arm64 it
# saturates and I sees it; another compiler could hide it.) Run from the pocket tanks' make check
check-mix-control: $(OUT)
	@sed -e 's/((int)((rgb >> 16) \& 255) - r)/(((rgb >> 16) \& 255) - r)/' -e 's/((int)((rgb >> 8) \& 255) - g)/(((rgb >> 8) \& 255) - g)/' \
	     -e 's/((int)(rgb \& 255) - b)/((rgb \& 255) - b)/' ../common/render.c > $(BUILD)/render-mixold.c
	@if [ "$$(diff ../common/render.c $(BUILD)/render-mixold.c | grep -c '^>')" != 1 ]; then echo "FAIL: mix control: px565_mix's signed line not found in render.c - update check-mix-control's sed"; exit 1; fi
	@$(CC) $(CFLAGS) -Wno-sign-compare -c $(BUILD)/render-mixold.c -o $(BUILD)/render-mixold.o
	@$(CC) -o $(OUT)-mixold $(filter-out $(BUILD)/common/render.o,$(OBJS)) $(BUILD)/render-mixold.o $(LDFLAGS)
	@echo "RUN $(OUT)-mixold --selftest-tree (the control: RC6's unsigned mix - it must FAIL)"; if ./$(OUT)-mixold --selftest-tree > $(BUILD)/mixold.log; then echo "FAIL: tree: the control (the unsigned mix) passed - I proves nothing"; exit 1; else echo "tree: the control fails ($$(grep -c '^FAIL' $(BUILD)/mixold.log | tr -d ' ') FAIL lines: the glow ring's wrap), as it must"; fi

# THE 0.4.4 AUDIT'S FINDINGS (rounds 1 and 2): each a test that FAILS until its finding is fixed - in no `make check`. Each runs with
# AUDIT044_FINDINGS=1 and the line says whether its finding still stands; a case that passes is fixed: move it into make check.
# (round 2 moved LK-1, PE-2, STR-1, SBG-4, SV-2 and SV-4 (false on its old premise: SV-7) into make check. An entry is ID:test, or ID:VAR=value@test)
# (the backup page's cases - SV-1 / SSV-1, SSV-2, SV-5 - are node: AUDIT044_FINDINGS=1 node tools/test_audit044_backup.js)
A44_ALL   := SV-6:--selftest-svsweep PW-2+PW-3:--selftest-a44-clock LK-2:--selftest-a44-linknote TP-5:--selftest-a44-oldcard SLP-R2-1:PW_ONLY=W@--selftest-pw
A44_SMALL :=                    # (STR2-1 fixed in RC10: --selftest-str2-boot judges HIGH always, in make check)
A44_BIG   := TP-1:--selftest-card-cover SBG-2:--selftest-big-rows
audit044-findings: $(OUT)
	@for c in $(A44_ALL) $(if $(PT_BIG_WORLD),$(A44_BIG),$(A44_SMALL)); do id=$${c%%:*}; t=$${c#*:}; e=$${t%@*}; t=$${t##*@}; [ "$$e" = "$$t" ] && e=; \
	  if env $$e AUDIT044_FINDINGS=1 ./$(OUT) $$t > $(BUILD)/a44-$$id.log 2>&1; then echo "A44 $$id ($$t): PASSES - fixed? move it into make check"; \
	  else echo "A44 $$id ($$t): FAILS - the finding stands ($$(grep -c FINDING $(BUILD)/a44-$$id.log | tr -d ' ') FINDING lines: $(BUILD)/a44-$$id.log)"; fi; done

check-all:
	$(MAKE) check
	$(MAKE) ROUND=1 check
	$(MAKE) WATCH=1 check
	$(MAKE) SQUARE=1 check
	$(MAKE) P4=1 check
	$(MAKE) TAB5=1 check

check-nomodel:
	$(MAKE) NOMODEL=1 check

SEAM_SWAP := -include seam_sect.h -DPT_SEAM
$(BUILD)/common/progression.o $(BUILD)/common/notice.o $(BUILD)/common/setup.o $(BUILD)/common/collection.o $(BUILD)/common/shelf.o: CFLAGS += $(SEAM_SWAP)
$(BUILD)/common/vicons.o: CFLAGS += -ffp-contract=off   # (the code-drawn icons: the same pixels on every compiler, --selftest-vicons pins them)
$(BUILD)/selftest_audit044.o: CFLAGS += -I../firmware/main   # (link_note.h, the firmware's LINK card rules)
$(BUILD)/selftest_rtc_judge.o: CFLAGS += -DPT_BUILD_UNIX=$(shell date -u +%s)   # (0.4.5) the build time as the firmware's configure takes it, UTC (--selftest-rtc-judge G)
$(BUILD)/selftest_touch.o: CFLAGS += -Itouchhost -I../firmware/main   # (after the sim's own: only the touch port's headers come from there)

$(BUILD)/common/llm/%.o: ../common/llm/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -O3 -c $< -o $@

$(BUILD)/common/%.o: ../common/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf build build-round build-watch build-square build-p4 build-tab5 fishsim fishsim-round fishsim-watch fishsim-square fishsim-p4 fishsim-tab5 fishsim*-mixold

-include $(OBJS:.o=.d)

.PHONY: check check-all check-nomodel check-cuts-control check-crit-cuts-control check-mix-control audit044-findings clean
