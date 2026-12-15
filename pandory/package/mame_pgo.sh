#!/bin/sh
# MAME profile training run for the Pandory DX (unattended).
# Runs every ROM zip in the folder for 30 seconds of game time with random button presses, coins and starts, and collects the profile data.
#   mame_pgo.sh pack                only packs the profile data collected so far into pgo-data.tar.gz (after you stopped the run)
#   To stop a run: close the app (or switch the cabinet off between two games). Every finished game is already saved; the game
#   that was running is lost and starts again, and the games before it are skipped, the next time you run mame_pgo.sh.
#   mame_pgo.sh trial               first check: runs only 4 games, then tells you whether profile data was written
#   mame_pgo.sh                     uses <card>/roms/mame2010 (put about 100 ROMs you play in there, or in another folder)
#   mame_pgo.sh /path/to/romfolder  uses that folder instead
#   SECONDS_PER_GAME=30 (default)   change the game time per game (it is emulated time; slow games take longer on the wall clock)
# With a games.txt (one MAME short name per line, # for comments) in the emulator folder it runs only those games, and it first
# downloads any that are missing from the ROM folder:  <url>/<name>.zip  (the url is in a file rom_url.txt in the emulator
# folder, or ROM_URL=... on the command line).  Use a url you are allowed to download from; a game that fails to download is skipped.
# Safe to stop and start again: games already done are listed in pgo_done.txt and are skipped.
# When it finishes it writes pgo-data.tar.gz in the emulator folder: send that back.
BIN_NAME="mame"
GAME_DIR=""
TRIAL=0; PACK=0
if [ "$1" = "trial" ]; then TRIAL=1; shift; fi
if [ "$1" = "pack" ]; then PACK=1; shift; fi
for DIR in "/media/usb0/pandory/mame_pgo" "/media/sdcard/pandory/mame_pgo" "/mnt/sdcard/pandory/mame_pgo" "/media/mmcblk1p1/pandory/mame_pgo"
do
    if [ -x "${DIR}/${BIN_NAME}" ]; then GAME_DIR="$DIR"; break; fi
done
[ -n "$GAME_DIR" ] || { echo "ERROR: ${BIN_NAME} not found in /pandory/mame_pgo" >&2; exit 1; }
cd "$GAME_DIR" || exit 1
CARD="${GAME_DIR%/pandory/mame_pgo}"
ROMS="${1:-${CARD}/roms/mame2010}"
SECS="${SECONDS_PER_GAME:-30}"
MAXN=100000; [ "$TRIAL" = 1 ] && MAXN=4
for GOV in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    [ -w "$GOV" ] && echo performance > "$GOV" 2>/dev/null
done
export LD_LIBRARY_PATH="${GAME_DIR}/libs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export SDL_VIDEODRIVER=kmsdrm
export HOME="$GAME_DIR"
# where the profile counters are written (the build path has 5 folders, they are cut off)
export GCOV_PREFIX="${GAME_DIR}/pgo-data"
export GCOV_PREFIX_STRIP=5
mkdir -p "$GCOV_PREFIX"
if [ "$PACK" = 1 ]; then
    NF=$(find pgo-data -name '*.gcda' 2>/dev/null | wc -l)
    [ "$NF" -gt 0 ] || { echo "no profile data found in pgo-data"; exit 1; }
    tar cf - pgo-data | gzip > pgo-data.tar.gz && echo "done: ${GAME_DIR}/pgo-data.tar.gz ($NF profile files; send this file back, and mame_pgo.log)"
    exit 0
fi
LOG="${GAME_DIR}/mame_pgo.log"; DONE="${GAME_DIR}/pgo_done.txt"; touch "$DONE"
CAP=$((SECS * 6 + 60))   # real-time limit per game in seconds: a game that has not finished by then (black screen, hang) is stopped and skipped
LIST="${GAME_DIR}/games.txt"
URL="${ROM_URL:-$(cat "${GAME_DIR}/rom_url.txt" 2>/dev/null)}"
URL="${URL%/}"
mkdir -p "$ROMS"
if [ -f "$LIST" ]; then
    NAMES=$(sed 's/#.*//' "$LIST" | tr -d '\r' | awk 'NF{print $1}')
    [ "$TRIAL" = 1 ] && NAMES=$(echo "$NAMES" | head -12)   # trial: only the first few are downloaded
    if [ -n "$URL" ]; then
        for G in $NAMES; do
            [ -f "$ROMS/$G.zip" ] && continue
            echo "[$G] downloading $URL/$G.zip" | tee -a "$LOG"
            if command -v curl >/dev/null 2>&1; then curl -fsSL -o "$ROMS/$G.zip.part" "$URL/$G.zip" >> "$LOG" 2>&1
            else wget -q -O "$ROMS/$G.zip.part" "$URL/$G.zip" >> "$LOG" 2>&1; fi
            if [ -s "$ROMS/$G.zip.part" ]; then mv "$ROMS/$G.zip.part" "$ROMS/$G.zip"
            else rm -f "$ROMS/$G.zip.part"; echo "[$G] download failed, skipped" | tee -a "$LOG"; fi
        done
    fi
else
    NAMES=$(for Z in "$ROMS"/*.zip; do [ -f "$Z" ] && basename "$Z" .zip; done)
fi
N=0; BAD=0
for G in $NAMES; do
    Z="$ROMS/$G.zip"
    [ -f "$Z" ] || continue
    case "$G" in dbz|dbz2|neogeo|pgm|skns|decocass|playch10|stvbios|cpzn1|cpzn2|konamigx|nss|megaplay|megatech|isgsm|ngp|hng64|aleck64) continue;; esac   # BIOS-only sets and games that do not run (black screen)
    grep -qx "$G" "$DONE" && continue
    [ "$N" -ge "$MAXN" ] && break
    echo "[$G] $SECS s ..." | tee -a "$LOG"
    ./"${BIN_NAME}" -inipath "$GAME_DIR" -rompath "$ROMS" -volume -32 -nothrottle -noautoframeskip -frameskip 0 -str "$SECS" "$G" >> "$LOG" 2>&1 &
    PID=$!; W=0; TIMEDOUT=0
    while kill -0 "$PID" 2>/dev/null; do
        sleep 2; W=$((W + 2))
        if [ "$W" -ge "$CAP" ]; then
            echo "[$G] no result after $CAP s: stopping it and moving on" | tee -a "$LOG"
            TIMEDOUT=1; kill -TERM "$PID" 2>/dev/null
            K=0; while kill -0 "$PID" 2>/dev/null && [ "$K" -lt 30 ]; do sleep 2; K=$((K + 2)); done
            kill -KILL "$PID" 2>/dev/null; break
        fi
    done
    wait "$PID"; RC=$?
    [ "$TIMEDOUT" = 1 ] && RC=124
    echo "$G" >> "$DONE"
    N=$((N + 1))
    if [ "$RC" -ne 0 ]; then BAD=$((BAD + 1)); echo "$G (exit $RC)" >> "${GAME_DIR}/pgo_failed.txt"; fi
    echo "[$G] finished (exit $RC), profile files so far: $(find pgo-data -name '*.gcda' 2>/dev/null | wc -l), $(du -sk pgo-data 2>/dev/null | cut -f1) KB" | tee -a "$LOG"
done
NF=$(find pgo-data -name '*.gcda' 2>/dev/null | wc -l)
echo "$N games run, $BAD of them ended with an error (listed in pgo_failed.txt), $NF profile files." | tee -a "$LOG"
[ "$BAD" -gt 0 ] && [ "$TRIAL" = 1 ] && echo "Some trial games ended with an error: send mame_pgo.log and pgo_failed.txt back before the full run." | tee -a "$LOG"
[ "$NF" -gt 0 ] || { echo "NO PROFILE DATA WAS WRITTEN: this is not the training build, or the games did not end normally. Send mame_pgo.log back." | tee -a "$LOG"; exit 1; }
[ "$TRIAL" = 1 ] && [ "$BAD" -eq 0 ] && echo "Trial OK: profile data is being written. Now run mame_pgo.sh (without trial) for the full list." | tee -a "$LOG"
tar cf - pgo-data | gzip > pgo-data.tar.gz && echo "done: ${GAME_DIR}/pgo-data.tar.gz (send this file back; mame_pgo.log too)"
