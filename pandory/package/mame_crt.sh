#!/bin/sh
# MAME 0.139 (2010), CRT build, launcher for the Pandory DX: on a 15 kHz TV every game gets its own resolution.
# Lives in <card>/roms_pandory/scripts/ ; the emulator is in <card>/pandory/mame_crt/ ; ROMs go in <card>/roms/mame2010/ .
# With no game name MAME shows its own game list menu.
BIN_NAME="mame"
GAME_DIR=""
for DIR in "/media/usb0/pandory/mame_crt" "/media/sdcard/pandory/mame_crt" "/mnt/sdcard/pandory/mame_crt" "/media/mmcblk1p1/pandory/mame_crt"
do
    if [ -x "${DIR}/${BIN_NAME}" ]; then GAME_DIR="$DIR"; break; fi
done
if [ -z "$GAME_DIR" ]; then
    echo "ERROR: Could not find ${BIN_NAME} in /pandory/mame_crt on the usb, sd card or internal card" >&2
    exit 1
fi
cd "$GAME_DIR" || exit 1

CARD="${GAME_DIR%/pandory/mame_crt}"
ROMS="${CARD}/roms/mame2010"
mkdir -p "$ROMS" 2>/dev/null

for GOV in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    [ -w "$GOV" ] && echo performance > "$GOV" 2>/dev/null
done

LOG="${GAME_DIR}/mame_crt.log"
[ -f "$LOG" ] && [ "$(wc -c < "$LOG")" -gt 1048576 ] && : > "$LOG"
export LD_LIBRARY_PATH="${GAME_DIR}/libs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export SDL_VIDEODRIVER=kmsdrm
# export SDL12COMPAT_DEBUG_LOGGING=1    # sdl12-compat log lines in mame_crt.log (leave commented in releases)
export HOME="$GAME_DIR"
# Picture settings for CRT TVs. Remove the # to use one. Every game's mode is logged in mame_crt.log ("crt: ...").
# export MAME_CRT=0            # 0: off, MAME's normal scaled picture
# export MAME_CRT_WIDTH=94     # picture width in percent (88 to 108): smaller when the TV hides the left and right edges
# export MAME_CRT_X=0          # move the picture right (minus: left), in pixels
# export MAME_CRT_Y=0          # move the picture down (minus: up), in lines
# export MAME_CRT_MINHZ=57     # for TVs that cannot show 50 Hz: games with more than about 256 lines are then shrunk
echo "=== $(date) mame_crt $* (roms: $ROMS) ===" >> "$LOG"
# Sound (playbook 8.1): the stock sound setup first. SDL's "default" can be busy on the cabinet ("Device or resource busy").
[ -x /usr/bin/av_config_hp.sh ] && /usr/bin/av_config_hp.sh --set-playback internal >/dev/null 2>&1
amixer cset name='Playback Path' 'HP' >/dev/null 2>&1
AUDIODEV=internal; export AUDIODEV
HOLD=""; for P in $(fuser /dev/snd/pcmC*p 2>/dev/null); do case "$P" in *[!0-9]*) continue;; esac; HOLD="$HOLD $P($(cat /proc/$P/comm 2>/dev/null))"; done   # BusyBox fuser: no -v
echo "audio: /tmp/alsa_device.cfg = $(cat /tmp/alsa_device.cfg 2>/dev/null), AUDIODEV=$AUDIODEV, card held by:${HOLD:- nobody}" >> "$LOG"
echo "volume: mixer at $(amixer cget name='Master Playback Volume' 2>/dev/null | sed -n 's/.*: values=//p')" >> "$LOG"
./"${BIN_NAME}" -inipath "$GAME_DIR" -rompath "$ROMS" "$@" >> "$LOG" 2>&1
EXIT_CODE=$?
echo "${BIN_NAME} exit code: $EXIT_CODE (128 + n: killed by signal n)" >> "$LOG"
exit "$EXIT_CODE"
