#!/usr/bin/env bash
# Builds Reel603 for this machine from the player's own ROM zip.
#   ./build.sh [path/to/getbassur.zip ...]     (default: every zip in roms/)
# Unpacks the ROMs into data/getbassur/ (core/tools/romtool.py) when they are
# missing or a zip is newer, then builds with CMake into build/ (or
# $REEL603_BUILD_DIR): build/reel603. Without a zip the program is built all
# the same: it reads the zip itself (its ROMs screen).
# $REEL603_CMAKE_ARGS goes to CMake (e.g. -DD2_FETCH_SDL=ON).
set -euo pipefail
cd "$(dirname "$0")"
# the core (core603) is a git submodule at core/
[ -f core/CMakeLists.txt ] || git submodule update --init core

ZIPS=("$@")
if [ ${#ZIPS[@]} -eq 0 ]; then
    for z in roms/*.zip; do [ -f "$z" ] && ZIPS+=("$z"); done
fi
MADE=data/getbassur/romset.json
need=0
for z in "${ZIPS[@]}"; do
    if [ ! -f "$MADE" ] || [ "$z" -nt "$MADE" ]; then need=1; fi
done
if [ $need = 1 ]; then
    echo "[roms] ${ZIPS[*]}"
    python3 core/tools/romtool.py --table tools/romsets.json "${ZIPS[@]}" -o data
fi

BUILD="${REEL603_BUILD_DIR:-build}"
GEN=()
if [ ! -f "$BUILD/CMakeCache.txt" ] && command -v ninja >/dev/null; then GEN=(-G Ninja); fi
echo "[cmake] $BUILD"
# shellcheck disable=SC2086
cmake -S . -B "$BUILD" "${GEN[@]}" -DCMAKE_BUILD_TYPE=Release ${REEL603_CMAKE_ARGS:-}
cmake --build "$BUILD" --parallel
echo "Done: $BUILD/reel603"
[ -f "$MADE" ] || echo "No game yet: put your getbassur zip in roms/, or give it on the program's ROMs screen."
