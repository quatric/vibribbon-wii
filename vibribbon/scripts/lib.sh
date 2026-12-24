#!/usr/bin/env bash
# Fetch one of the controller libraries at its pinned commit into build/libs.
#   scripts/lib.sh libwiiinput|libwiiuinput|libswitchinput
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
case "$1" in
    libwiiinput)    REF=bfd17023675db0e133d4be42567cb2d9e51ac735 ;;
    libwiiuinput)   REF=2c43832485137f5195706df0dc84ec320cca984b ;;
    libswitchinput) REF=d5dbf0b937d534f540aee1e954cfe05fc3d4588a ;;
    *) echo "unknown library: $1" >&2; exit 1 ;;
esac
DIR="$HERE/build/libs/$1"
[ -d "$DIR/.git" ] || git clone -q "https://github.com/quatric/$1.git" "$DIR"
git -C "$DIR" checkout -q "$REF"
