# TX: a typesetting program built on the TeX algorithms, in C++ and Qt.
#
# Build from VS Code (CMake Tools), or by hand:
#     cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=<your Qt>/6.12.1/<macos|gcc_64>
#     cmake --build build
# The path to Qt is a property of the machine, not of TX, so it lives in VS Code's
# User settings (cmake.configureSettings), never in this repository.

cmake_minimum_required(VERSION 3.21)

# The oldest macOS that TX runs on: the oldest that Qt 6.12's own frameworks load on
# (see "minos" in otool -l QtCore). Without this, the compiler marks TX as needing the
# macOS it was built on. It must be set before project(); other systems ignore it.
set(CMAKE_OSX_DEPLOYMENT_TARGET "14.4" CACHE STRING "Oldest macOS that TX runs on")

project(TX VERSION 1.0.0 LANGUAGES C CXX)

# C++20 for the C++ files and C11 for the C engine, on every compiler.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# compile_commands.json, which clangd reads for code completion in VS Code.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# TX is written for Qt 6.12 (on the Mac and Linux machines) but uses nothing newer
# than Qt 6.4, so older Linux distributions can build it too.
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets PrintSupport Network Test)
qt_standard_project_setup()   # turns on moc (see "Q_OBJECT" in the headers) and sets sensible defaults

add_subdirectory(src)

enable_testing()
add_subdirectory(tests)
