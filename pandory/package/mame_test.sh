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
# Sound (playbook 8.1): the stock sound setup first. SDL's "default" can be busy on the cabinet ("Device or resource busy").
[ -x /usr/bin/av_config_hp.sh ] && /usr/bin/av_config_hp.sh --set-playback internal >/dev/null 2>&1
amixer cset name='Playback Path' 'HP' >/dev/null 2>&1
AUDIODEV=internal; export AUDIODEV
HOLD=""; for P in $(fuser /dev/snd/pcmC*p 2>/dev/null); do case "$P" in *[!0-9]*) continue;; esac; HOLD="$HOLD $P($(cat /proc/$P/comm 2>/dev/null))"; done   # BusyBox fuser: no -v
echo "audio: /tmp/alsa_device.cfg = $(cat /tmp/alsa_device.cfg 2>/dev/null), AUDIODEV=$AUDIODEV, card held by:${HOLD:- nobody}" >> "$LOG"
echo "volume: mixer at $(amixer cget name='Master Playback Volume' 2>/dev/null | sed -n 's/.*: values=//p')" >> "$LOG"
./"${BIN_NAME}" -inipath "$GAME_DIR" -rompath "$ROMS" pdxtest "$@" >> "$LOG" 2>&1
EXIT_CODE=$?
echo "${BIN_NAME} exit code: $EXIT_CODE (128 + n: killed by signal n)" >> "$LOG"
exit "$EXIT_CODE"
