# TX in C++ and Qt

TX is a WYSIWYG typesetting program built on the TeX algorithms in `tex.web`. This is
the cross-platform version (Mac, Linux, Windows), a port of the Swift TX for the Mac
(`sashleygithub/TX`).

## Building

You need Qt 6 (6.12.1 is used for development), CMake 3.21 or later, Ninja and a C++20
compiler. In VS Code, open this folder; CMake Tools configures and builds it (set
`cmake.configureSettings` → `CMAKE_PREFIX_PATH` to your Qt in your *User* settings).
From a terminal:

    cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=$HOME/Qt/6.12.1/macos   # or gcc_64 on Linux
    cmake --build build
    open build/src/TX.app          # Mac
    ./build/src/TX                 # Linux

## Layout

    src/engine/    TeX's algorithms in C and C++ (QtCore only, for strings)
    src/model/     the document: settings, paragraphs, styles, .tx files
    src/layout/    fonts, lines, pages, footnotes, contents, index
    src/ui/        windows, menus, the page canvas, dialogs (Qt Widgets)
    src/platform/  the only code that differs by system
    resources/     hyphen.tex and fonts
    tests/         Qt Test unit tests (ctest)
    notes/         study notes on tex.web

Each layer uses only the layers above it in this list.
