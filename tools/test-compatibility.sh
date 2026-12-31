#!/usr/bin/env bash
# Run in a disposable non-root KDE 6 build environment with Dolphin installed.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ $(id -u) == 0 ]]; then
    echo "Use an unprivileged user to exercise the profile tests." >&2
    exit 1
fi
export QT_QPA_PLATFORM=offscreen
build_dir=${1:-build}
cmake -S . -B "$build_dir" -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build "$build_dir" --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-2}"
ctest --test-dir "$build_dir" -R '^(dolphin-.*|compatibility(-union)?|manager-editor|regression|profile)$' \
    --output-on-failure --no-tests=error
