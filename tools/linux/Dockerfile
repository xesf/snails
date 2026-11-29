# Linux build and test environment for the port: compilers and CMake to build, plus the runtime
# libraries the game loads with dlopen (X11, Mesa GL, ALSA) and Xvfb to run it without a display.
#   docker build -t snails-linux tools/linux
#   docker run --rm -v "$PWD":/src -w /src snails-linux tools/linux/build.sh
FROM ubuntu:24.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      cmake ninja-build g++ clang make \
      libx11-6 libgl1 libglx-mesa0 libgl1-mesa-dri libasound2t64 xvfb xauth \
    && rm -rf /var/lib/apt/lists/*
