# The system the Linux AppImage is built on (see tools/package-linux.sh): Ubuntu 22.04,
# so the AppImage runs on Linux with glibc 2.35 or later. It has the compiler and the
# libraries Qt's X11, Wayland, printing and TLS plug-ins need; Qt, CMake and Ninja
# come from ~/Qt, which package-linux.sh lends the container.
FROM docker.io/library/ubuntu:22.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        g++-12 make file curl ca-certificates \
        libgl-dev libegl-dev libopengl-dev libvulkan-dev libfontconfig1-dev libfreetype-dev \
        libxkbcommon-dev libxkbcommon-x11-0 libglib2.0-0 libdbus-1-3 libcups2 libssl3 \
        libxcb-cursor0 libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-randr0 \
        libxcb-render-util0 libxcb-shape0 libxcb-xinerama0 libxcb-xkb1 libxcb-xinput0 \
        libwayland-client0 libwayland-cursor0 libwayland-egl1 \
    && rm -rf /var/lib/apt/lists/*
ENV CC=gcc-12 CXX=g++-12
