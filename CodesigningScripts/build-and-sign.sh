#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
build_dir=${BUILD_DIR:-build-release}
cmake -S . -B "$build_dir" -DCMAKE_BUILD_TYPE=Release -DPUKE_PITCH_TESTS=ON \
    '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build "$build_dir" --config Release --parallel 4
ctest --test-dir "$build_dir" -C Release --output-on-failure
exec CodesigningScripts/package-mac.sh "$build_dir"
