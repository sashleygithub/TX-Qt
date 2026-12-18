#!/bin/bash
# Makes dist/TX-<version>-linux-x86_64.AppImage: TX with Qt inside it, in one file that
# runs on most Linux distributions without installing anything.
#
#     tools/package-linux.sh [path to Qt, default ~/Qt/6.12.1/gcc_64]
#
# An AppImage carries the libraries TX needs from the system it was built on, and they
# need that system's glibc or later. So TX is built in a Podman container running
# Ubuntu 22.04 (tools/linux-build.Containerfile), and the AppImage runs on Linux with
# glibc 2.35 or later: Ubuntu 22.04, Debian 12, Fedora 36 and their successors. Needs
# podman (sudo apt install podman).
#
# It uses linuxdeploy and its Qt plug-in, which it downloads to ~/.cache/linuxdeploy the
# first time. Hunspell is not inside: TX loads the system's libhunspell and dictionary
# as it runs (see src/platform/Platform_generic.cpp), and checks no spelling without them.
set -e
cd "$(dirname "$0")/.."

QT=${1:-$HOME/Qt/6.12.1/gcc_64}
TOOLS=$(dirname "$(dirname "$QT")")/Tools      # ~/Qt/Tools: CMake and Ninja

# On this computer: run this script again in the container, with the repository, Qt
# and linuxdeploy lent to it at the same paths.
if [ -z "$TX_IN_CONTAINER" ]; then
    podman image exists tx-linux-build ||
        podman build -t tx-linux-build -f tools/linux-build.Containerfile tools
    mkdir -p "$HOME/.cache/linuxdeploy"
    exec podman run --rm -e TX_IN_CONTAINER=1 \
        -v "$PWD:$PWD" -w "$PWD" \
        -v "$(dirname "$(dirname "$QT")"):$(dirname "$(dirname "$QT")"):ro" \
        -v "$HOME/.cache/linuxdeploy:/linuxdeploy" \
        tx-linux-build tools/package-linux.sh "$QT"
fi

# In the container, from here on.
export PATH=$QT/bin:$TOOLS/CMake/bin:$TOOLS/Ninja:$PATH
BUILD=build-appimage            # not build-release, which belongs to this computer's compiler

cmake -S . -B $BUILD -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT"
cmake --build $BUILD
QT_QPA_PLATFORM=offscreen ctest --test-dir $BUILD --output-on-failure

# linuxdeploy and its Qt plug-in, themselves AppImages.
LD=/linuxdeploy
for tool in linuxdeploy linuxdeploy-plugin-qt; do
    if [ ! -x $LD/$tool-x86_64.AppImage ]; then
        curl -fsSL -o $LD/$tool-x86_64.AppImage \
            https://github.com/linuxdeploy/$tool/releases/download/continuous/$tool-x86_64.AppImage
        chmod +x $LD/$tool-x86_64.AppImage
    fi
done

VERSION=$(grep -m1 'project(TX VERSION' CMakeLists.txt | sed -E 's/.*VERSION ([0-9.]+).*/\1/')
APPDIR=dist/AppDir
APPIMAGE=dist/TX-$VERSION-linux-x86_64.AppImage
rm -rf $APPDIR $APPIMAGE && mkdir -p dist

# Copies TX, Qt's libraries and plug-ins (X11 and Wayland both) and the libraries they
# need into the AppDir, with TX's icon and .desktop file, and packs it as one file.
export QMAKE=$QT/bin/qmake
export EXTRA_PLATFORM_PLUGINS="libqwayland.so"
export LDAI_OUTPUT=$APPIMAGE
export APPIMAGE_EXTRACT_AND_RUN=1      # the container has no FUSE
$LD/linuxdeploy-x86_64.AppImage --appdir $APPDIR \
    --executable $BUILD/src/TX \
    --desktop-file resources/platform/TX.desktop \
    --icon-file resources/icons/TX.png \
    --plugin qt --output appimage

rm -rf $APPDIR
echo "Made $APPIMAGE"
