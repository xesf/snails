#!/bin/sh
# Cross-builds snails.exe for 64-bit Windows with mingw-w64 (run inside the snails-windows image):
#   docker run --rm -v "$PWD":/src -w /src snails-windows tools/windows/build.sh
# BUILD=build-windows by default; GUI=ON gives a program without a console window (the release build).
set -e
BUILD=${BUILD:-build-windows}
cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc-posix \
      -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++-posix -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres \
      -DSNAILS_BUILD_TOOLS=${TOOLS:-OFF} -DSNAILS_BUILD_TESTS=OFF -DSNAILS_WINDOWS_GUI=${GUI:-OFF} >/dev/null
ninja -C "$BUILD"
