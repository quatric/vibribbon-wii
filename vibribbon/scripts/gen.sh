#!/usr/bin/env bash
# Generate the recompiled C for the Wii build from your own Vib-Ribbon disc.
#
#   scripts/gen.sh "/path/to/Vib-Ribbon (Europe) (En,Fr,De,Es,It) (Track 1).bin"
#   scripts/gen.sh --no-game     # stubs instead of the game, to build without a disc (CI)
#
# Everything lands in build/ (git-ignored). Nothing from the disc is stored in
# this repository.
set -euo pipefail

BIN="${1:?usage: gen.sh <Track 1.bin> | --no-game}"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
B="$HERE/build"
FW="$B/psxrecomp"
GAME="$B/game-recomp"
EXTRACT="$B/disc"
GEN="$B/gen"

FW_REPO="https://github.com/Alexbeav/psxrecomp.git"
FW_COMMIT="799e74c6ad347d1b292166de7e0fecc8fa6e17be"
GAME_REPO="https://github.com/alexbeavs-ps1-ports/vib-ribbon-recomp.git"

mkdir -p "$B" "$EXTRACT" "$GEN/boot" "$GEN/main"

if [ ! -d "$FW/.git" ]; then
    git clone -q "$FW_REPO" "$FW"
fi
git -C "$FW" fetch -q origin "$FW_COMMIT" 2>/dev/null || true
git -C "$FW" checkout -q "$FW_COMMIT"
# Console changes: small debug buffers and little-endian guest memory access.
git -C "$FW" checkout -q -- runtime
rm -f "$FW/runtime/include/psx_le.h"
git -C "$FW" apply "$HERE/patches/psxrecomp-console.patch"

# Pinned: the runtime checks the image against the hash in bios/OpenBIOS.toml.
BIOS_SHA=fabe498fbf224e4721f12f31b6f5fe0659205e341dc4e5c5f91b9bd1a1011c57
BIOS_REF=3da61df35584fdead94c2bf27db8e35e2fd5ae78
if ! echo "$BIOS_SHA  $FW/bios/openbios.bin" | shasum -a 256 -c - >/dev/null 2>&1; then
    curl -fsSL -o "$FW/bios/openbios.bin" \
        "https://raw.githubusercontent.com/mstan/psxrecomp/$BIOS_REF/bios/openbios.bin"
    echo "$BIOS_SHA  $FW/bios/openbios.bin" | shasum -a 256 -c - >/dev/null
fi

R="$FW/recompiler/build/psxrecomp-game"
if [ ! -x "$FW/recompiler/build/psxrecomp-game" ]; then
    cmake -S "$FW/recompiler" -B "$FW/recompiler/build" -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
    cmake --build "$FW/recompiler/build"
fi

rm -f "$GEN"/boot/* "$GEN"/main/*
if [ "$BIN" = "--no-game" ]; then
    for part in boot main; do
        cat > "$GEN/$part/stub.c" <<'STUB'
/* Built without a disc: no recompiled game code. */
#include <stdint.h>
struct CPUState;
int psx_dispatch_game_compiled(struct CPUState *cpu, uint32_t addr) { (void)cpu; (void)addr; return 0; }
int psx_game_address_in_text(uint32_t addr) { (void)addr; return 0; }
int psx_game_is_function_entry(uint32_t addr) { (void)addr; return 0; }
int psx_game_text_native_ok(uint32_t addr) { (void)addr; return 0; }
int psx_game_text_native_ok_full(uint32_t addr) { (void)addr; return 0; }
STUB
    done
    cat >> "$GEN/main/stub.c" <<'STUB'
int vib_built_without_game(void) { return 1; }
const uint32_t vib_text_address = 0, vib_text_length = 0;
const uint8_t vib_text_image[1] = { 0 };
STUB
else
    if [ ! -d "$GAME/.git" ]; then
        git clone -q --depth 1 "$GAME_REPO" "$GAME"
    fi
    python3 -I "$ROOT/tools/vibpak.py" "$BIN" extract "$EXTRACT" >/dev/null
    "$R" "$EXTRACT/SCES_028.73" --project-root "$FW" --seeds "$GAME/seeds/ghidra_funcs.txt" --out-dir "$GEN/boot" --strict >/dev/null
    "$R" "$EXTRACT/MAIN_G.EXE" --project-root "$FW" --out-dir "$GEN/main" --strict >/dev/null
    python3 -I "$HERE/scripts/textimage.py" "$EXTRACT/MAIN_G.EXE" "$GEN/main/text_image.c"
fi

(cd "$FW" && bash tools/regen_bios.sh --config bios/OpenBIOS.toml >/dev/null)
mkdir -p "$GEN/bios"
cp "$FW"/generated/OpenBIOS_*.c "$GEN/bios/"

echo "generated:$(ls "$GEN"/boot/*.c "$GEN"/main/*.c "$GEN"/bios/*.c | wc -l) C files in $GEN"
