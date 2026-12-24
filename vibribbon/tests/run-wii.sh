#!/usr/bin/env bash
# Boot the Wii build in a headless dolphin-felk and check that it keeps up with
# the PS1's 50 frames a second. Build first with: make FAST=1 EXIT_SECONDS=150
# after VIB_BLOCK_CYCLES=1 scripts/gen.sh <Track 1.bin> <SCPH5552.BIN>.
#   DOLPHIN_NOGUI=<dolphin-emu-nogui> SDIMG=<sdimg.py> tests/run-wii.sh <disc dir>
# <disc dir> holds the .cue and .bin files. Output lands in build/test-wii.
# The log is read straight from the card image (SDIMG), so it survives however
# Dolphin is stopped.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
NOGUI="${DOLPHIN_NOGUI:?set DOLPHIN_NOGUI to a dolphin-felk dolphin-emu-nogui}"
SDIMG="${SDIMG:?set SDIMG to a FAT32 image reader (sdimg.py <image> get <path> <out>)}"
DISC="${1:?usage: run-wii.sh <disc dir>}"
OUT="${VIB_OUT:-$HERE/build/test-wii}/$(date +%H%M%S)"
APP="$OUT/sd/apps/vibribbon"

mkdir -p "$OUT/user/Config" "$APP/disc"
cp "$HERE/vibribbon.dol" "$APP/boot.dol"
cp "$HERE"/build/{bios,text,text_t,text_k}.bin "$APP/"
cp "$DISC"/*.cue "$DISC"/*.bin "$APP/disc/"
cat > "$OUT/user/Config/Dolphin.ini" <<EOF
[General]
WiiSDCardPath = $OUT/sd.raw
WiiSDCardSyncFolder = $OUT/sd
[Core]
WiiSDCard = True
WiiSDCardAllowWrites = True
WiiSDCardEnableFolderSync = True
SIDevice0 = 6
[DSP]
Backend = No Audio Output
[Interface]
ConfirmStop = False
UsePanicHandlers = False
[Analytics]
Enabled = False
PermissionAsked = True
EOF

SHOT_OUT="$OUT/tv" "$NOGUI" -u "$OUT/user" -p headless -v Vulkan \
    --script "$HERE/tests/shot.py" -e "$APP/boot.dol" > "$OUT/dolphin.log" 2>&1 &
PID=$!
trap 'kill -9 $PID 2>/dev/null || true' EXIT
for _ in $(seq "${VIB_TIMEOUT:-420}"); do
    sleep 1
    kill -0 $PID 2>/dev/null || break
done
kill $PID 2>/dev/null || true
wait $PID 2>/dev/null || true
trap - EXIT

python3 -I "$SDIMG" "$OUT/sd.raw" get apps/vibribbon/log.txt "$OUT/log.txt" > /dev/null
grep -q '^FATAL' "$OUT/log.txt" && { grep '^FATAL' "$OUT/log.txt"; echo "FAIL: fatal error"; exit 1; }
# Last progress line: "t=150s frames=7514 ..."
read -r SECONDS_RUN FRAMES < <(sed -n 's/^t=\([0-9]*\)s frames=\([0-9]*\).*/\1 \2/p' "$OUT/log.txt" | tail -1)
[ -n "${FRAMES:-}" ] || { echo "FAIL: the game never reported progress"; exit 1; }
FPS=$((FRAMES / SECONDS_RUN))
[ "$FPS" -ge 45 ] || { echo "FAIL: $FRAMES frames in ${SECONDS_RUN}s ($FPS fps)"; exit 1; }
echo "PASS: $FRAMES frames in ${SECONDS_RUN}s ($FPS fps); log in $OUT/log.txt"
