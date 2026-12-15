#!/bin/sh
# MAME 0.139 (2010) launcher for the Pandory DX.
# Lives in <card>/roms_pandory/scripts/ ; the emulator is in <card>/pandory/mame/ ; ROMs go in <card>/roms/mame2010/ .
# With no game name MAME shows its own game list menu.  This one starts the built-in self test (no ROM needed).
BIN_NAME="mame"
GAME_DIR=""
for DIR in "/media/usb0/pandory/mame" "/media/sdcard/pandory/mame" "/mnt/sdcard/pandory/mame" "/media/mmcblk1p1/pandory/mame"
do
    if [ -x "${DIR}/${BIN_NAME}" ]; then GAME_DIR="$DIR"; break; fi
done
if [ -z "$GAME_DIR" ]; then
    echo "ERROR: Could not find ${BIN_NAME} in /pandory/mame on the usb, sd card or internal card" >&2
    exit 1
fi
cd "$GAME_DIR" || exit 1

CARD="${GAME_DIR%/pandory/mame}"
ROMS="${CARD}/roms/mame2010"
mkdir -p "$ROMS" 2>/dev/null

for GOV in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    [ -w "$GOV" ] && echo performance > "$GOV" 2>/dev/null
done

LOG="${GAME_DIR}/mame.log"
[ -f "$LOG" ] && [ "$(wc -c < "$LOG")" -gt 1048576 ] && : > "$LOG"
export LD_LIBRARY_PATH="${GAME_DIR}/libs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export SDL_VIDEODRIVER=kmsdrm
# export SDL12COMPAT_DEBUG_LOGGING=1    # sdl12-compat log lines in mame.log (leave commented in releases)
export HOME="$GAME_DIR"
echo "=== $(date) mame $* (roms: $ROMS) ===" >> "$LOG"
./"${BIN_NAME}" -inipath "$GAME_DIR" -rompath "$ROMS" pdxtest "$@" >> "$LOG" 2>&1
