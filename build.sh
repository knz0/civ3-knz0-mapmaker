#!/bin/sh
# Build civ3-map-maker.exe with MinGW-w64, and with "test" also the check that maps come out as they should, which runs
# on this computer. Needs no game files. Only what has changed is compiled again.
set -e
cd "$(dirname "$0")"; mkdir -p out
exec make -s -j"$(nproc)" "$@"
