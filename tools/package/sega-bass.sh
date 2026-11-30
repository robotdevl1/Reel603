#!/bin/sh
# Starts Sega Bass Fishing from this folder (saves go to save/ here).
# Steam: Add a Non-Steam Game > Browse > this file.
cd "$(dirname "$0")" && exec ./SegaBass "$@"
