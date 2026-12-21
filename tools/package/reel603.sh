#!/bin/sh
# Starts Reel603 (Get Bass: Sega Bass Fishing) from this folder: the data
# made from your ROMs in data/, saves and settings in save/, the
# recompiler's cache in cache/. Steam: Add a Non-Steam Game > Browse > this
# file. Options go to reel603 (./reel603 --help), e.g. ./reel603.sh --size 1280x720
cd "$(dirname "$0")" || exit 1
mkdir -p save roms
exec ./reel603 "$@"
