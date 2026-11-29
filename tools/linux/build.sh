#!/bin/sh
# Builds the Linux binaries and runs the tests. Run inside the snails-linux image (see Dockerfile).
set -e
BUILD=${BUILD:-build-linux}
cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER="${CXX:-clang++}" \
      -DCMAKE_C_COMPILER="${CC:-clang}" >/dev/null
ninja -C "$BUILD"
"$BUILD"/tests/snails_tests
