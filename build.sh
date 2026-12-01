#!/usr/bin/env bash
# Builds Sega Bass Fishing for this machine from the player's own ROM zip.
#   ./build.sh [path/to/getbassur.zip]     (default: the first zip in roms/)
# Unpacks the ROMs into data/ (tools/romtool.py), builds with CMake into
# build/ (or $BASS_BUILD_DIR) and copies the game to ./SegaBass.
# $BASS_CMAKE_ARGS goes to CMake (e.g. -DBASS_FETCH_SDL=ON); BASS_INSTALL=0
# leaves the program in the build folder.
set -euo pipefail
cd "$(dirname "$0")"

ZIP="${1:-}"
if [ -z "$ZIP" ]; then
    for z in roms/*.zip; do [ -f "$z" ] && ZIP="$z" && break; done
fi
if [ ! -f data/crom.bin ] || { [ -n "$ZIP" ] && [ "$ZIP" -nt data/crom.bin ]; }; then
    [ -n "$ZIP" ] || { echo "Put your getbassur zip in roms/ (or give its path)."; exit 1; }
    echo "[roms] $ZIP"
    python3 tools/romtool.py "$ZIP" data
fi

BUILD="${BASS_BUILD_DIR:-build}"
GEN=()
if [ ! -f "$BUILD/CMakeCache.txt" ] && command -v ninja >/dev/null; then GEN=(-G Ninja); fi
echo "[cmake] $BUILD"
# shellcheck disable=SC2086
cmake -S . -B "$BUILD" "${GEN[@]}" -DCMAKE_BUILD_TYPE=Release ${BASS_CMAKE_ARGS:-}
cmake --build "$BUILD" --parallel
# the menu's logo, cut from the attract mode's title screen (about a minute, once)
if [ ! -f data/logo.png ]; then
    echo "[logo] running the attract mode to its title screen"
    "$BUILD/bass_headless" --data data --out "$BUILD/logo" --extract-logo data/logo.png >/dev/null
fi
if [ "${BASS_INSTALL:-1}" = 1 ]; then
    cp "$BUILD/SegaBass" ./SegaBass
    echo "Done: ./SegaBass (data/ beside it; settings and saves in save/)."
fi
