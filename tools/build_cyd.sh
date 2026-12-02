#!/bin/bash
# SPDX-License-Identifier: MIT
# SPDX-FileCopyrightText: 2026 Leonid Moiseichuk
# build_cyd.sh - build, and optionally flash, the 2.8" ESP32-S3 CYD (ES3C28P).
#
#   tools/build_cyd.sh                      # build only
#   tools/build_cyd.sh <port>               # build and flash the app (+ bootloader, partition table)
#   tools/build_cyd.sh <port> --model       # ... and model/out/model_q4.bin at 0x290000 (once per board)
#
# <port> is the board's stable path, /dev/serial/by-id/usb-Espressif_USB_JTAG_serial_debug_unit_<MAC>-if00,
# never a /dev/ttyACM<n>: those numbers shuffle between plug-ins.
#
# Its own build directory and sdkconfig, so the AMOLED build (tools/flash.sh)
# is untouched: sdkconfig.defaults, then sdkconfig.defaults.cyd on top.
#
# ESP-IDF 5.4.1 since upstream's 0.4.4 (2026-12-01; IDF_PATH picks another),
# as upstream builds its ESP32-S3 boards: since 0.4.4 an S3 build takes
# upstream's copy of 5.4.1's I2C driver with its fixes (firmware/i2c-s3, the
# patches marked POCKET TANK in i2c_master.c), and firmware/CMakeLists.txt
# stops it on any other IDF. Until then the fork built every board with 5.5.
# PT_I2C_STOCK=1 builds with the IDF's own driver instead (upstream's bench
# control, never an image to keep) and PT_I2C_FAULT=1 adds the director's
# i2cfault (a bench build).
set -u
cd "$(dirname "$0")/../firmware"
BUILD=build_cyd
PORT="${1:-}"
IDF=${IDF_PATH:-$HOME/.espressif/esp-idf/v5.4.1}
. "$IDF/export.sh" > /dev/null 2>&1 || { echo "build_cyd: ESP-IDF export failed ($IDF)"; exit 1; }
# The two bench switches on every idf.py line, 0 unless set, as upstream's
# tools/flash*.sh pass them: they are CMake cache entries, so a build directory
# once configured as a control would stay one (0.4.4's merge built a CYD on
# 5.5 with PT_I2C_STOCK=1).
I2C=(-D "PT_I2C_STOCK=${PT_I2C_STOCK:-0}" -D "PT_I2C_FAULT=${PT_I2C_FAULT:-0}")
# A build directory stays the ESP-IDF's that made it: reconfigured by another
# IDF, its cache keeps the first one's toolchain file, and its sdkconfig that
# IDF's value of every option both know (a 5.5 build_cyd reconfigured by 5.4.1
# kept 5.5's PM_SLP_IRAM_OPT=y, where a fresh one has 5.4.1's n). One made by
# another IDF - every build_cyd before 0.4.4's sync, made by 5.5 - is started
# afresh. Which IDF made it is read from what a reconfigure keeps: the cache's
# CMAKE_TOOLCHAIN_FILE, and the sdkconfig's CONFIG_IDF_INIT_VERSION, which
# ESP-IDF carries over from the sdkconfig's first generation. Not from the
# cache's esp-idf_SOURCE_DIR: project() rewrites it at every configure, so
# after one reconfigure it names the IDF that ran last. The sdkconfig is read
# with no cache beside it too: when CMake fails - an IDF the build refuses -
# idf.py deletes CMakeCache.txt and leaves the sdkconfig as it was.
IDF_HERE=$(cd "$IDF_PATH" && pwd -P)
IDF_VER=$(sed -n 's/^set(IDF_VERSION_\(MAJOR\|MINOR\|PATCH\) \([0-9]*\))$/\2/p' "$IDF_PATH/tools/cmake/version.cmake" | paste -sd. -)
MADE=
TOOLCHAIN=$(sed -n 's/^CMAKE_TOOLCHAIN_FILE:[A-Z]*=//p' "$BUILD/CMakeCache.txt" 2>/dev/null)
if [ -n "$TOOLCHAIN" ] && [ "$(cd "${TOOLCHAIN%/tools/cmake/*}" 2>/dev/null && pwd -P)" != "$IDF_HERE" ]; then
  MADE="its toolchain file is from ${TOOLCHAIN%/tools/cmake/*}"
fi
if [ -f "$BUILD/sdkconfig" ] && [ -n "$IDF_VER" ]; then
  INIT=$(sed -n 's/^CONFIG_IDF_INIT_VERSION="\(.*\)"$/\1/p' "$BUILD/sdkconfig")
  [ "$INIT" = "$IDF_VER" ] || MADE="its sdkconfig was made by ESP-IDF ${INIT:-of no stated version}"
fi
if [ -n "$MADE" ]; then
  echo "build_cyd: $BUILD was made with another ESP-IDF ($MADE; this is $IDF_VER) - starting it afresh"
  rm -rf "$BUILD"
fi
# The defaults only fill in what an sdkconfig lacks, so a changed default never
# reaches one that already exists (audio stayed off after its default went on):
# start the sdkconfig afresh whenever a defaults file is newer than it.
if [ -f "$BUILD/sdkconfig" ] && { [ sdkconfig.defaults -nt "$BUILD/sdkconfig" ] || [ sdkconfig.defaults.cyd -nt "$BUILD/sdkconfig" ]; }; then
  echo "build_cyd: a defaults file changed - regenerating $BUILD/sdkconfig"
  rm -f "$BUILD/sdkconfig"
fi
# Real errors only (2026-10-08): a bare "error" matched mbedTLS's error.c in
# every ninja progress line. " error: " is the compiler's and the linker's,
# and "error: " at the start of a line a tool's own; the other three are
# ninja's and CMake's. The display port's own warnings are shown too: the
# compiler writes the file first, "display_port_spi.c:98:5: warning: ...",
# so the pattern names the file before the word (the earlier
# "warning: .*display_port_..." never matched a compiler warning).
# "pocket-tank: " is the first line of firmware/CMakeLists.txt's own messages:
# the IDF refused (0.4.4), a control build's warning.
# reconfigure first, every time (2026-10-08): the image's build id is the
# commit's (firmware/CMakeLists.txt reads `git describe` while CMake
# configures), and CMake reconfigures by itself only when ../.git/HEAD or
# ../.git/index changes. In a git worktree .git is a file pointing elsewhere,
# so neither path exists and the id stayed the previous build's: the CYD
# reported 7aeb5aa while running 866b736. A reconfigure costs seconds.
idf.py -B "$BUILD" -D SDKCONFIG="$BUILD/sdkconfig" -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.cyd" "${I2C[@]}" reconfigure build \
  2>&1 | grep -E "(^| )error: |^FAILED|ninja: build stopped|CMake Error|pocket-tank: |display_port_spi[.]c:[0-9]+:[0-9]+: warning: |binary size|build complete|Project build complete"
[ "${PIPESTATUS[0]}" -eq 0 ] || { echo "build_cyd: BUILD FAILED (ESP-IDF in $IDF_PATH) - nothing flashed"; exit 1; }
[ -n "$PORT" ] || exit 0
case "$PORT" in /dev/serial/by-id/*) ;; *) echo "build_cyd: give the by-id path, not $PORT"; exit 1;; esac
if [[ " $* " == *" --model "* ]]; then
  python -m esptool --chip esp32s3 -p "$PORT" -b 921600 write_flash 0x290000 ../model/out/model_q4.bin 2>&1 | grep -E "Wrote|verified|rror"
fi
idf.py -B "$BUILD" -D SDKCONFIG="$BUILD/sdkconfig" "${I2C[@]}" -p "$PORT" -b 921600 flash 2>&1 | grep -E "verified|Hard resetting|rror" | tail -3
