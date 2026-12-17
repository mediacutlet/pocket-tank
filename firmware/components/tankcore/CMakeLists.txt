# Platform-agnostic reflex layer + renderer + progression, shared verbatim with
# sim/ via ../../../common, plus this platform's implementation of the
# progression ports (NVS + wall clock). The ports live here, not in main, so
# the static-archive link order resolves (tankcore -> nvs_flash).
set(COMMON ${CMAKE_CURRENT_LIST_DIR}/../../../common)
idf_component_register(
    SRCS "${COMMON}/tank.c" "${COMMON}/advisor.c" "${COMMON}/render.c" "${COMMON}/backgrounds.c" "${COMMON}/icons.c" "${COMMON}/vicons.c" "${COMMON}/icons4.c" "${COMMON}/progression.c" "${COMMON}/setup.c"
         "${COMMON}/audio.c" "${COMMON}/notice.c" "${COMMON}/sounds.c" "${COMMON}/battery.c" "${COMMON}/update.c" "${COMMON}/wifi_nets.c" "${COMMON}/advanced.c" "${COMMON}/shelf.c" "${COMMON}/boot_show.c" "${COMMON}/passport.c" "${COMMON}/link.c" "${COMMON}/tank_link.c" "${COMMON}/collection.c" "${COMMON}/gift.c" "${COMMON}/sdgift.c" "${COMMON}/swap.c" "${COMMON}/jelly.c" "${COMMON}/octo.c" "${COMMON}/octopus.c" "${COMMON}/school.c" "${COMMON}/piranha_spike.c" "${COMMON}/lib_thumbs.c" "${COMMON}/lib_pics.c" "${COMMON}/xt_notice.c"
         "persist_port_esp.c" "rtc_port_pcf85063.c"
    INCLUDE_DIRS "${COMMON}" "."
    PRIV_REQUIRES nvs_flash esp_driver_i2c esp_partition
)
# POP_CAP (the keeper's 5-fish cap) is common/tank.h's, the same for the sim and every board: never defined here
# (tank.h stops a build that does). N_FISH_MAX stays 6, the array bound.
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -ffast-math)
# the frame's fine split on the glass (measurement builds only: `PT_PERF=1 idf.py ...`; never a release build)
if(DEFINED ENV{PT_PERF})
    target_compile_definitions(${COMPONENT_LIB} PUBLIC PT_PERF)
endif()
# THE APP'S ROOM (0.4.2): the code that never draws a pixel or runs the model - the save, the shelf's books, the tank
# link and its gifts, the passport's data, ADVANCED - is compiled for size (~25 KB of the app slot); the renderer, the
# reflexes and the setup page keep -O2 (a frame never waits on these). Source options come after the target's -O2.
set_source_files_properties("${COMMON}/progression.c" "${COMMON}/advanced.c" "${COMMON}/shelf.c" "${COMMON}/passport.c"
    "${COMMON}/link.c" "${COMMON}/tank_link.c" "${COMMON}/collection.c" "${COMMON}/gift.c" "${COMMON}/sdgift.c" "${COMMON}/swap.c"
    PROPERTIES COMPILE_OPTIONS "-Os")
# (0.4.4, the big screens' Wi-Fi: lwIP joins the radio image) the saved networks, the save's flash port and the clock
# chip's are cold too (the 0.4.3 size report's cut 6), and the battery's sums, the notices' (a few lines a frame at most)
# and the shelf notice's (Strato 11-27, "size cuts, checked for frame rate"): for size in the radio image only
if(CONFIG_POCKET_TANK_RADIO_HOSTED)
    set_source_files_properties("${COMMON}/wifi_nets.c" "persist_port_esp.c" "rtc_port_pcf85063.c" "${COMMON}/battery.c" "${COMMON}/notice.c"
                                "${COMMON}/xt_notice.c" PROPERTIES COMPILE_OPTIONS "-Os")
endif()
# (0.4.4, Strato 11-27: "size cuts, checked for frame rate") the setup pages' code (the welcome, the name wheel, the
# placement page, the lab, the reveal) for size on the 10.1's radio image only (the Tab5 has the room; ~13.8 KB): these
# pages are drawn over the live tank every frame, so this goes in ONLY if the bench's step 10 shows no drop
# (docs/home-wifi-bench-0.4.4.md). A commit of its own, to drop if it does.
if(CONFIG_POCKET_TANK_RADIO_HOSTED AND NOT CONFIG_POCKET_TANK_TAB5)
    set_source_files_properties("${COMMON}/setup.c" PROPERTIES COMPILE_OPTIONS "-Os")
endif()
# (0.4.5) THE BUILD TIME, UTC (common/rtc_judge.h rtcj_build_unix): the clock's seed on a board with no clock chip and no
# network. Taken at configure, on the clock chip's port alone (a new value rebuilds that one file, not the component);
# a configure older than the build only makes the seed earlier, which is safe. (CMake honors SOURCE_DATE_EPOCH here.)
string(TIMESTAMP PT_BUILD_UNIX "%s" UTC)
set_source_files_properties("rtc_port_pcf85063.c" PROPERTIES COMPILE_DEFINITIONS "PT_BUILD_UNIX=${PT_BUILD_UNIX}")
# the world's shape is compiled in (common/tank.h): the bowl for the round board.
# PUBLIC: every component that sees tank.h must see the same world.
if(CONFIG_POCKET_TANK_ROUND)
    target_compile_definitions(${COMPONENT_LIB} PUBLIC TANK_ROUND)
endif()
# the frame in the panel's byte order on every board (2026-10-23, render.h PT_FB_SWAP): the SPI DMA
# sends it straight from PSRAM on the flush task; the sim builds without it (its pixel tests)
if(NOT CONFIG_POCKET_TANK_P4)   # (the big screens: the PPA turns a frame in the chip's own byte order)
    target_compile_definitions(${COMPONENT_LIB} PUBLIC PT_FB_SWAP=1)
endif()
if(CONFIG_POCKET_TANK_WATCH)   # the watch's 410 x 502 portrait tank
    target_compile_definitions(${COMPONENT_LIB} PUBLIC TANK_WATCH)
endif()
if(CONFIG_POCKET_TANK_SQUARE)  # the square's 480 x 480 tank
    target_compile_definitions(${COMPONENT_LIB} PUBLIC TANK_SQUARE)
endif()
if(CONFIG_POCKET_TANK_P4)      # the P4 home tank's 640 x 400 world
    target_compile_definitions(${COMPONENT_LIB} PUBLIC TANK_P4)
endif()
if(CONFIG_POCKET_TANK_TAB5)    # the small home tank (M5Stack Tab5): the same world, 720 tall - and its own hardware (TANK_TAB5_HW: the
    target_compile_definitions(${COMPONENT_LIB} PUBLIC TANK_TAB5 TANK_TAB5_HW)   # firmware's ports; TANK_TAB5 alone is the 720-tall world)
endif()
if(CONFIG_POCKET_TANK_P4_LCD7) # BETA (2026-11-22): the Waveshare 7 inch - the Tab5's 720-tall world on Waveshare's board (docs/board-p4-7-8-beta.md)
    target_compile_definitions(${COMPONENT_LIB} PUBLIC TANK_TAB5 TANK_P4_LCD7 TANK_P4_BETA)
endif()
if(CONFIG_POCKET_TANK_P4_LCD8) # BETA (2026-11-22): the Waveshare 8 inch - the 10.1's world and board, its own panel table
    target_compile_definitions(${COMPONENT_LIB} PUBLIC TANK_P4_LCD8 TANK_P4_BETA)
endif()

# the code-drawn icons (0.4.4): plain IEEE floats - not the component's -ffast-math, no fused multiply-adds - so a board
# draws the pixels the sim pins (--selftest-vicons; the boot log's "card icons: ... as the sim pins them" checks it once)
set_source_files_properties("${COMMON}/vicons.c" PROPERTIES COMPILE_OPTIONS "-fno-fast-math;-ffp-contract=off")
# THE POCKET PAGES ON A BIG SCREEN (0.4.5, app room D1, render.h): left out of a board image unless asked for again here
# (only the sim's suites ever show them on a big screen)
option(PT_BOARD_POCKET_PAGES "the pocket pages' run-time switch on a big-screen board (0.4.4's way)" OFF)
if(PT_BOARD_POCKET_PAGES)
    target_compile_definitions(${COMPONENT_LIB} PUBLIC PT_BOARD_POCKET_PAGES=1)
endif()
# THE BIG SCREENS' ICONS PACKED (0.4.5, app room move 8, tools/icons_z.py): the big screens build common/icons_z.c - the same
# icons, their pixel tables one deflate stream unpacked at boot into PSRAM (main.c) - in place of icons.c. The pocket boards
# keep icons.c exactly as it is. Way back: -DPT_ICONS_PACKED=OFF
option(PT_ICONS_PACKED "the big screens' icons packed and unpacked at boot (0.4.5)" ON)
if(CONFIG_POCKET_TANK_P4 AND PT_ICONS_PACKED)
    set_source_files_properties("${COMMON}/icons.c" PROPERTIES HEADER_FILE_ONLY TRUE)
    target_sources(${COMPONENT_LIB} PRIVATE "${COMMON}/icons_z.c")
    target_compile_definitions(${COMPONENT_LIB} PUBLIC PT_ICONS_PACKED=1)
endif()
# THE POCKET BOARDS' PAGE ICONS (0.4.5, Strato 12-02; OFF until read on the glass, tools/icons_z.py, common/icons_pz.c): the
# icons drawn over the live tank stay plain; the page icons are one deflate stream unpacked at a page's first frame into a
# PSRAM buffer, given back ~10 s after the last one is drawn. -DPT_POCKET_ICONS_PAGED=ON to build it (pocket boards only)
option(PT_POCKET_ICONS_PAGED "the pocket boards' page icons unpacked at page time (0.4.5, needs the glass first)" OFF)
if(PT_POCKET_ICONS_PAGED AND NOT CONFIG_POCKET_TANK_P4)
    set_source_files_properties("${COMMON}/icons.c" PROPERTIES HEADER_FILE_ONLY TRUE)
    target_sources(${COMPONENT_LIB} PRIVATE "${COMMON}/icons_pz.c")
    target_compile_definitions(${COMPONENT_LIB} PUBLIC PT_POCKET_ICONS_PAGED=1 "ICON_PAGED_Q=")
    message(WARNING "pocket-tank: PT_POCKET_ICONS_PAGED - the page icons unpacked at page time (not read on the glass yet)")
endif()
