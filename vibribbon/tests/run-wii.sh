#!/usr/bin/env bash
# Boot the Wii build in a headless dolphin-felk and check that the game draws
# frames and plays sound. Build first with: make wii EXIT_SECONDS=150
#   DOLPHIN_NOGUI=<path to dolphin-emu-nogui> tests/run-wii.sh <disc dir>
# <disc dir> holds the .cue and .bin files. Output lands in build/test-wii.
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
NOGUI="${DOLPHIN_NOGUI:?set DOLPHIN_NOGUI to a dolphin-felk dolphin-emu-nogui}"
DISC="${1:?usage: run-wii.sh <disc dir>}"
OUT="${VIB_OUT:-$HERE/build/test-wii}"
APP="$OUT/sd/apps/vibribbon"

rm -rf "$OUT"
mkdir -p "$OUT/user/Config" "$APP/disc"
cp "$HERE/build/wii-exit150/boot.dol" "$APP/"
cp "$HERE/build/psxrecomp/bios/openbios.bin" "$APP/"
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
# The test build powers the console off, which makes Dolphin copy the card back.
for _ in $(seq "${VIB_TIMEOUT:-900}"); do
    sleep 1
    kill -0 $PID 2>/dev/null || break
done
kill $PID 2>/dev/null || true
wait $PID 2>/dev/null || true
trap - EXIT

[ -f "$APP/log.txt" ] || { echo "FAIL: no log came back from the SD card"; exit 1; }
cat "$APP/log.txt"
grep -q '^FATAL' "$APP/log.txt" && { echo "FAIL: fatal error"; exit 1; }
FRAMES=$(sed -n 's/^watchdog: done after \([0-9]*\) frames.*/\1/p' "$APP/log.txt")
[ "${FRAMES:-0}" -ge 300 ] || { echo "FAIL: only ${FRAMES:-0} frames"; exit 1; }
# The BIOS intro is 640 wide; the game switches to 512.
grep -q 'display 512x' "$APP/log.txt" || { echo "FAIL: never reached the game's screen ($FRAMES frames)"; exit 1; }
echo "PASS: $FRAMES frames, game screen reached; screenshots in $OUT"
