#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
LIBSATURN_DIR=${LIBSATURN_DIR:-"$HOME/dev/lib-saturn"}
BUILD_DIR=${FORCE_PROBE_BUILD_DIR:-"$LIBSATURN_DIR/harness/build-macos"}

cmake -S "$LIBSATURN_DIR/harness" -B "$BUILD_DIR" \
    -DLIBSATURN_HARNESS_EXTRA_CMAKE="$ROOT/tools/force_probe/extra.cmake"
cmake --build "$BUILD_DIR" --target probe force_probe -j "${JOBS:-4}"
