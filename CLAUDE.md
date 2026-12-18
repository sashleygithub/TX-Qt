# TX in C++ and Qt

The cross-platform port of TX (Swift/AppKit, repo `sashleygithub/TX`, the reference
for every behavior) to C++20 and Qt 6 Widgets. Goal: release-quality TX on the Mac,
Linux and Windows. The plan: https://claude.ai/artifact/BDWEwat44ejfWfbsf4tGfd

## Rules

- Develop on the Mac, rebuild on Linux and Windows: no Mac-only constructs outside
  `src/platform/` (`Platform.h`, `Platform_mac.mm`, `Platform_generic.cpp`).
- Layers: `engine` (QtCore only, for strings and files) ← `model` (QtCore) ← `layout` (QtGui) ← `ui` (Widgets).
  A layer never includes from a layer to its right.
- Lengths are TeX scaled points (sp, int32, 65536 sp = 1pt), as in the Swift TX.
  Fonts are measured in design units, never screen pixels, so line breaks are the
  same on every system.
- The Swift TX is frozen: `.tx` files need not stay compatible with it, and the
  format may gain new attributes freely. It remains a reference for how features behave.
- Uses nothing newer than Qt 6.4 (CI builds with 6.10; development uses 6.12.1).
- Machine-specific paths never go in the repo's `.vscode`; they live in VS Code User settings.
- Keyboard shortcuts: Ctrl in Qt code means Command on the Mac. Command-Control combos
  come from `Platform::commandControl()`.
- Dialogs: a choice between two things uses radio buttons (`DialogParts::RadioChoice`),
  not a pop-up menu, wherever there is room for them.
- Releases: a published release is never changed. Fixes go out as a new version
  (1.0.1, 1.0.2, ...): bump `project(TX VERSION ...)` in CMakeLists.txt and the three version
  numbers in resources/platform/TX.rc (FILEVERSION, PRODUCTVERSION, "ProductVersion"), tag it, and
  make a new release with every platform's download. Never replace a release's files
  or move its tag.

## Working with the user

- The user knows classic C and Objective-C well and is relearning C++. Keep the C++
  plain (no template tricks); when a C++ or Qt idiom first appears, explain it briefly
  in a comment, by comparison with C or Objective-C.
- Port features from the Swift TX in the order of the plan's phases; the user may
  reorder or add features.

## Building

    cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=<Qt>/6.12.1/<macos|gcc_64>
    cmake --build build && ctest --test-dir build
