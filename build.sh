#!/usr/bin/env bash
# Build, test against local Dolphin and prepare a per-user installation kit.
set -euo pipefail
cd "$(dirname "$0")"
if [[ -n "${DOLPHIN_SDK_ROOT:-}" ]]; then
    set -- "-DDOLPHIN_SDK_ROOT=$DOLPHIN_SDK_ROOT" "$@"
fi
if [[ -z "${CMAKE_GENERATOR:-}" ]] && ! command -v make >/dev/null && command -v ninja >/dev/null; then
    export CMAKE_GENERATOR=Ninja
fi
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON "$@"
cmake --build build --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-2}"
ctest --test-dir build --output-on-failure --no-tests=error
cmake --install build --prefix "$PWD/resources" --strip
python3 -B resources/module/runtime.py --manifest resources
