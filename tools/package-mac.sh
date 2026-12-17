#!/bin/zsh
# Makes dist/TX-<version>-mac.dmg: TX.app for Apple silicon and Intel Macs, with Qt
# inside it, on a disk image with a link to Applications to drag it onto.
#
#     tools/package-mac.sh [path to Qt, default ~/Qt/6.12.1/macos]
#
# TX is signed ad hoc, not with a Developer ID, so it is not notarized: the first time,
# a Mac asks the user to allow it in System Settings > Privacy & Security.
set -e
cd "$(dirname "$0")/.."

QT=${1:-$HOME/Qt/6.12.1/macos}
TOOLS=$HOME/Qt/Tools
export PATH=$QT/bin:$TOOLS/CMake/CMake.app/Contents/bin:$TOOLS/Ninja:$PATH

cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH="$QT" -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build-release
ctest --test-dir build-release --output-on-failure

VERSION=$(grep -m1 'project(TX VERSION' CMakeLists.txt | sed -E 's/.*VERSION ([0-9.]+).*/\1/')
STAGE=dist/stage
rm -rf $STAGE && mkdir -p $STAGE
cp -R build-release/src/TX.app $STAGE/

# Copies Qt's frameworks and plug-ins into TX.app and points TX at them.
macdeployqt $STAGE/TX.app -always-overwrite
# macdeployqt's changes break the build's signature; Apple silicon runs nothing unsigned.
codesign --force --deep --sign - $STAGE/TX.app
codesign --verify --deep --strict $STAGE/TX.app

ln -s /Applications $STAGE/Applications
DMG=dist/TX-$VERSION-mac.dmg
rm -f $DMG
hdiutil create -volname "TX $VERSION" -srcfolder $STAGE -format UDZO -fs HFS+ $DMG
rm -rf $STAGE
echo "Made $DMG"
