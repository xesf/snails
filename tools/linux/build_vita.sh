#!/bin/sh
# Builds eboot.bin and snails.vpk for the PS Vita. Run inside vitasdk/vitasdk (Alpine):
#   docker run --rm -v "$PWD":/src -w /src vitasdk/vitasdk tools/linux/build_vita.sh
# The .vpk takes the content packs and the LiveArea art and manual from content/ (committed).
set -e
command -v cmake >/dev/null || apk add --no-cache cmake ninja >/dev/null
cmake -S . -B build-vita -G Ninja -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" \
      -DCMAKE_BUILD_TYPE=Release -DSNAILS_BUILD_TOOLS=OFF -DSNAILS_BUILD_TESTS=OFF >/dev/null
ninja -C build-vita
