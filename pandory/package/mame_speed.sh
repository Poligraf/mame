#!/bin/sh
# MAME speed test for the Pandory DX.  Runs each game for 60 seconds with no speed limit and writes the result to speed.txt
# (in the emulator folder).  A result of 100% = full speed; the bigger, the more headroom.
#   mame_speed.sh                     tests every game below that has a zip in roms/mame2010
#   mame_speed.sh ssf2 mslug          tests the games you name
BIN_NAME="${BIN:-mame}"
GAME_DIR=""
for DIR in "/media/usb0/pandory/mame" "/media/sdcard/pandory/mame" "/mnt/sdcard/pandory/mame" "/media/mmcblk1p1/pandory/mame"
do
    if [ -x "${DIR}/${BIN_NAME}" ]; then GAME_DIR="$DIR"; break; fi
done
[ -n "$GAME_DIR" ] || { echo "ERROR: ${BIN_NAME} not found in /pandory/mame" >&2; exit 1; }
cd "$GAME_DIR" || exit 1
CARD="${GAME_DIR%/pandory/mame}"; ROMS="${CARD}/roms/mame2010"
for GOV in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    [ -w "$GOV" ] && echo performance > "$GOV" 2>/dev/null
done
export LD_LIBRARY_PATH="${GAME_DIR}/libs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export SDL_VIDEODRIVER=kmsdrm
export HOME="$GAME_DIR"
GAMES="$*"
[ -n "$GAMES" ] || GAMES="ssf2 sfa3 mshvsf sf2 ffight mslug kof98 samsho galaga 1942 bublbobl dkong pacman"
OUT="${GAME_DIR}/speed.txt"
echo "=== $(date)  binary: ${BIN_NAME} ===" >> "$OUT"
for G in $GAMES; do
    [ -f "$ROMS/$G.zip" ] || [ -d "$ROMS/$G" ] || continue
    R=$(./"${BIN_NAME}" -inipath "$GAME_DIR" -rompath "$ROMS" -nothrottle -nosound -str 60 "$G" 2>&1 | grep "Average speed")
    echo "$G: ${R:-no result (see mame.log)}" | tee -a "$OUT"
done
echo "done, results are in $OUT"
