# Windows cross-build environment: mingw-w64 (posix threads), CMake and Ninja on Ubuntu.
#   docker build -t snails-windows tools/windows
#   docker run --rm -v "$PWD":/src -w /src snails-windows tools/windows/build.sh
FROM ubuntu:24.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      cmake ninja-build make g++-mingw-w64-x86-64-posix gcc-mingw-w64-x86-64-posix \
    && rm -rf /var/lib/apt/lists/*
