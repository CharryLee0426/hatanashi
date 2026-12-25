#!/bin/sh
# Builds and runs the engine-independent tests in parallel. Pass --sanitize for the ASan/UBSan build.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
dir="$root/out/tests"; flag=OFF
[ "${1:-}" = "--sanitize" ] && { dir="$root/out/tests-sanitize"; flag=ON; }
cmake -S "$root/Tests/Core" -B "$dir" -G Ninja -DHATA_SANITIZE=$flag >/dev/null
cmake --build "$dir" -j 4
ctest --test-dir "$dir" -j 4 --output-on-failure
