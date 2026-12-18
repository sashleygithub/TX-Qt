# TX

TX is a word processor that sets type the way TeX does. You type and format on the
page, as in any word processor, and TX breaks paragraphs into lines with Knuth's
TeX line-breaking algorithm, hyphenates with TeX's patterns, and sets mathematics
with TeX's rules. What you see on the screen is what prints, and the same document
breaks into the same lines on the Mac, Linux and Windows.

You get TeX's typesetting without learning TeX or LaTeX: every command is in a menu,
a dialog or a key. If you know the commands, you can type them too.

**[Download TX 1.0 for the Mac and Linux](https://github.com/sashleygithub/TX-Qt/releases/latest)**
· [The TX Manual (PDF)](https://github.com/sashleygithub/TX-Qt/releases/latest)

This is the cross-platform TX, in C++20 and Qt 6. It began as a port of the first TX,
written in Swift for the Mac ([sashleygithub/TX](https://github.com/sashleygithub/TX)).

![A TX window: a collection of formulas, with its table of contents](docs/screenshots/window.png)

![Formulas set by TX, close up](docs/screenshots/formulas-closeup.png)

## Features

- **TeX-quality paragraphs.** TeX's line breaking, which looks at a whole paragraph
  at once, with TeX's hyphenation. You can set the tolerance, penalties and hfuzz for
  the document or for one paragraph. Overfull lines are marked in red.
- **Mathematics.** Press `$` to type a formula in TeX notation, either in the line or
  displayed. Formulas are set from the OpenType MATH tables of Latin Modern, TeX Gyre
  Termes and TeX Gyre Pagella. A palette offers the symbols.
- **Pages.** Page sizes and margins (drag the margin guides), columns, headers and
  footers with running heads and page numbers, roman numbers for front matter, and
  page breaks.
- **Structure.** Book, Chapter, Section, Subsection and Subsubsection headings,
  numbered automatically. Tables of contents, an index, footnotes and marginal notes,
  and drop caps.
- **Books.** A book file lists chapter files and exports them as one PDF.
- **Fonts.** TeX Gyre and Latin Modern are built in, so documents look the same on
  every system. Fonts installed on your computer work too.
- **Printing and PDF.** Print, or export a document or a whole book as PDF. With F1
  off, the screen shows the page exactly as it will print.
- **TeX commands, if you want them.** Type `\section`, `\bfseries`, `\large`,
  `\newpage` and dozens more in the text, and TX does what each one asks.
- **Export as LaTeX.** Export a document or a whole book as a `.tex` file for
  LuaLaTeX, to finish in TeX or send to a journal or Overleaf.
- **Spelling.** Misspelled words are underlined as you type.
- **Keyboard first.** Every command has a key, and the Shortcuts panel (F5) lists
  and searches them all.

## Essential shortcuts

On the Mac, ⌘ is Command and ⌥ is Option. On Linux and Windows, use Ctrl for ⌘ and
Alt for ⌥.

| Keys | Command |
| --- | --- |
| ⌘N, ⌘O, ⌘S, ⌘P | New, Open, Save, Print |
| ⌘Z, ⇧⌘Z | Undo, Redo |
| ⌘X, ⌘C, ⌘V | Cut, Copy, Paste |
| ⌘F, ⌘G | Find, Find Next |
| ⌘B, ⌘I | Bold, Italic |
| ⌥⌘0 | Body Text |
| ⌥⌘B | Book |
| ⌥⌘1 to ⌥⌘4 | Chapter, Section, Subsection, Subsubsection |
| F7 | Insert Footnote |
| ⌘Return | Insert Page Break |
| $ | Type a formula |
| ⌘4 | Type a dollar sign |
| ⌥⌘P, ⌘T, ⌘, | Paragraph, Character and Document Settings |
| F1 | Show or hide invisibles, guides and buttons |
| F3 | Switch between Fit Page and Fit Width |
| F5 | Show TX Shortcuts |

![The Shortcuts panel](docs/screenshots/shortcuts.png)

## Download and install

### Mac

TX 1.0 runs on macOS 14.4 (Sonoma) and later, on Apple silicon and Intel Macs.

1. Download `TX-1.0.0-mac.dmg` from the
   [latest release](https://github.com/sashleygithub/TX-Qt/releases/latest).
2. Open it and drag TX onto Applications.
3. Open TX. Apple hasn't notarized TX, so the first time macOS says it can't check TX
   for malware. Click **Done**. Then open **System Settings > Privacy & Security**,
   scroll down to the note that TX was blocked, click **Open Anyway** and confirm.
   From then on TX opens like any other app.

If you use the Terminal, this command does the same as step 3:

    xattr -dr com.apple.quarantine /Applications/TX.app

### Linux

TX 1.0 runs on 64-bit Intel and AMD PCs with Ubuntu 22.04, Debian 12, Fedora 36 or
later, or another Linux as new, as an AppImage: one file that needs no installing.

1. Download `TX-1.0.0-linux-x86_64.AppImage` from the
   [latest release](https://github.com/sashleygithub/TX-Qt/releases/latest).
2. Make it executable, and run it:

       chmod +x TX-1.0.0-linux-x86_64.AppImage
       ./TX-1.0.0-linux-x86_64.AppImage

   Or, in your file manager, open the file's Properties, allow it to run as a
   program, and double-click it.

TX checks spelling with Hunspell, which most Linux systems already have. If misspelled
words aren't underlined, install Hunspell and a dictionary for your language, for
example `sudo apt install libhunspell-1.7-0 hunspell-en-us` on Ubuntu and Debian.

### Windows

A ready-to-run version is on the way. Until then, build TX from source as below.

### The manual

*The TX Manual* (PDF) is on the release page. It covers every command, and its
source in [docs/manual](docs/manual) is a book written in TX.

## Building

You need Qt 6.4 or later (development uses 6.12.1), CMake 3.21 or later, Ninja and a
C++20 compiler (Clang, GCC or MSVC). Qt's online installer puts Qt in `~/Qt`.

    cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=$HOME/Qt/6.12.1/macos   # gcc_64 on Linux, msvc2022_64 on Windows
    cmake --build build
    ctest --test-dir build         # the unit tests

Then run TX:

    open build/src/TX.app          # Mac
    ./build/src/TX                 # Linux
    build\src\TX.exe               # Windows

In VS Code, open the folder and CMake Tools configures and builds it. Set
`cmake.configureSettings` → `CMAKE_PREFIX_PATH` to your Qt in your *User* settings,
not in the repository.

### Layout

    src/engine/    TeX's algorithms (QtCore only, for strings)
    src/model/     the document: settings, paragraphs, styles, .tx files
    src/layout/    fonts, lines, pages, mathematics, footnotes, contents, index
    src/ui/        windows, menus, the page canvas, dialogs (Qt Widgets)
    src/platform/  the only code that differs by system
    resources/     hyphenation patterns, fonts, icons
    tests/         Qt Test unit tests (ctest)
    notes/         study notes on tex.web

Each layer uses only the layers above it in this list.

## License

Copyright © 2026 Stephen S. Ashley.

TX is free software: you can redistribute it and/or modify it under the terms of the
GNU General Public License as published by the Free Software Foundation, either
version 3 of the License, or (at your option) any later version. TX is distributed in
the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied
warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See [LICENSE](LICENSE)
for the full text.

TX includes work by others under their own licenses:

- **Fonts.** TeX Gyre and Latin Modern, by the GUST e-foundry, under the GUST Font
  License ([resources/fonts/GUST-FONT-LICENSE.txt](resources/fonts/GUST-FONT-LICENSE.txt)),
  which is the LaTeX Project Public License 1.3c
  ([resources/fonts/LPPL-1.3c.txt](resources/fonts/LPPL-1.3c.txt)). The font files are
  unchanged. See [resources/fonts/README.md](resources/fonts/README.md).
- **Hyphenation.** `resources/hyphen.tex`, Knuth's hyphenation patterns for plain
  TeX, which may be copied freely as long as the file is not changed.
- **TeX's algorithms.** TX's line breaking, hyphenation and math layout follow the
  algorithms in Donald Knuth's `tex.web`. TeX is a trademark of the American
  Mathematical Society; TX is not TeX.
- **Qt** is used under the GNU LGPL version 3
  ([resources/licenses/LGPL-3.0.txt](resources/licenses/LGPL-3.0.txt)). The notices
  of the software by others inside Qt are in
  [resources/licenses/Qt-third-party.txt](resources/licenses/Qt-third-party.txt),
  made from Qt's documentation by `tools/make-qt-notices.py`.

TX shows all of these in Help > About TX > Licenses.
