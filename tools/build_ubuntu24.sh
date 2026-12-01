#!/usr/bin/env bash
# A portable Linux build: built inside an Ubuntu 24.04 container and packaged
# to copy to any Linux with glibc 2.39 or newer (Bazzite, SteamOS, Fedora,
# Ubuntu 24.04...). ./build.sh builds for this machine only (Arch's glibc is
# newer than most). SDL3 and the C++ runtime go inside the program; the
# window, sound, gamepads and the Vulkan driver are found at run time.
#
#   dist/SegaBass/          the folder to copy (SegaBass, data/, sega-bass.sh, PLAY.txt)
#   dist/SegaBass.tar.gz    the same in one file
#
# Usage: tools/build_ubuntu24.sh [path/to/getbassur.zip]   (as ./build.sh)
# CONTAINER_ENGINE=docker or podman to pick one.
#
# The package holds data made from the player's ROMs: for the player's own
# machines, never for sharing (the project itself holds none of it).
set -euo pipefail
cd "$(dirname "$0")/.."

ENGINE="${CONTAINER_ENGINE:-}"
if [ -z "$ENGINE" ]; then
    for e in docker podman; do
        if command -v "$e" >/dev/null; then ENGINE="$e"; break; fi
    done
fi
[ -n "$ENGINE" ] || { echo "Docker or Podman is needed (or run ./build.sh for this machine only)."; exit 1; }

# the ROMs are unpacked on this side (python3 is here for certain)
if [ ! -f data/crom.bin ]; then
    ZIP="${1:-}"
    [ -z "$ZIP" ] && for z in roms/*.zip; do [ -f "$z" ] && ZIP="$z" && break; done
    [ -n "$ZIP" ] || { echo "Give the path to your getbassur zip."; exit 1; }
    python3 tools/romtool.py "$ZIP" data
fi

IMAGE=segabass-build:ubuntu24.04
echo "[container] preparing the build image ($ENGINE, $IMAGE)"
"$ENGINE" build -t "$IMAGE" - <<'IMG'
FROM ubuntu:24.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    g++ cmake ninja-build python3 ca-certificates git pkg-config \
    libvulkan-dev glslc \
    libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxtst-dev \
    libwayland-dev wayland-protocols libxkbcommon-dev libdecor-0-dev libegl-dev \
    libpipewire-0.3-dev libpulse-dev libasound2-dev libudev-dev libdbus-1-dev libusb-1.0-0-dev \
    && rm -rf /var/lib/apt/lists/*
IMG

BUILD=build/ubuntu24
echo "[container] building"
"$ENGINE" run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -e BASS_BUILD_DIR=$BUILD -e BASS_INSTALL=0 \
    -e BASS_CMAKE_ARGS="-DBASS_FETCH_SDL=ON" \
    -v "$PWD:/src:z" -w /src "$IMAGE" ./build.sh

[ -f "$BUILD/SegaBass" ] || { echo "Nothing was built."; exit 1; }
OUT=dist/SegaBass
echo "[package] $OUT"
rm -rf "$OUT"
mkdir -p "$OUT/data"
cp "$BUILD/SegaBass" "$OUT/"
strip "$OUT/SegaBass" 2>/dev/null || true
cp data/crom.bin data/crom_bank.bin data/vrom.bin data/snd_prog.bin data/snd_samples.bin "$OUT/data/"
[ -f data/logo.png ] && cp data/logo.png "$OUT/data/"
cp assets/fonts/OFL-Outfit.txt "$OUT/"
cp tools/package/PLAY.txt tools/package/sega-bass.sh "$OUT/"
chmod +x "$OUT/sega-bass.sh" "$OUT/SegaBass"
tar -C dist -czf dist/SegaBass.tar.gz SegaBass
echo
echo "Done: $OUT and dist/SegaBass.tar.gz."
echo "On the other machine: unpack it anywhere and run ./sega-bass.sh (or add it to Steam)."
if command -v objdump >/dev/null; then
    echo "SegaBass needs glibc $(objdump -T "$OUT/SegaBass" | grep -oE 'GLIBC_[0-9.]+' | sort -t. -k2,2n -k3,3n -u | tail -1 | cut -d_ -f2) or newer."
fi
