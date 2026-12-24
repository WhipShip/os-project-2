#!/usr/bin/env bash
# Build and run Member 1's laptop tests and simulation. No board, no CAN bus.
# Usage: bash stage-2/firmware/checks/run.sh [output folder]
# Set CXX to choose the compiler and CXXFLAGS to add options.
set -euo pipefail

if [ $# -gt 0 ]; then
    mkdir -p "$1"
    out=$(cd "$1" && pwd)
else
    out=$(mktemp -d)
fi
cd "$(dirname "$0")/../../.."

if [ -z "${CXX:-}" ]; then
    CXX=$(command -v c++ || command -v g++ || command -v clang++) || {
        echo "No C++ compiler found. Set CXX." >&2
        exit 1
    }
fi
firmware=stage-2/firmware
practice=("$firmware/practice.bin" stage-2/shared/practice.txt)

build() {       # name, then sources
    local name=$1
    shift
    # shellcheck disable=SC2086
    "$CXX" -std=c++17 -Wall -Wextra -Werror ${CXXFLAGS:-} \
        -I"$firmware/checks/fake" -I"$firmware/include" -Ilib/replay/src \
        "$@" -o "$out/$name"
}

quiet() {       # name, then arguments: show the details only on failure
    local name=$1
    shift
    "$out/$name" "$@" > "$out/$name.log" 2>&1 || {
        cat "$out/$name.log"
        echo "FAILED: $name"
        exit 1
    }
    echo "$name tests: $(grep -c '^PASS' "$out/$name.log") passed"
}

build pack "$firmware/checks/pack.cpp" lib/replay/src/replay.cpp
build collect "$firmware/checks/collect.cpp"
build simulate "$firmware/checks/simulate.cpp" lib/replay/src/replay.cpp

quiet pack "${practice[@]}"
quiet collect
echo
"$out/simulate" "${practice[@]}" "$out"
echo
echo "Output: $out"
