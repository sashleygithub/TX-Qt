#!/usr/bin/env python3
"""Make TX's copies of Qt's license texts, from a Qt installation.

    python3 tools/make-qt-notices.py ~/Qt

writes
    resources/licenses/LGPL-3.0.txt          the GNU LGPL v3, under which TX uses Qt
    resources/licenses/Qt-third-party.txt    the notices of the libraries inside Qt's
                                             Core, Gui and Network modules (HarfBuzz,
                                             FreeType, libpng, PCRE2, zlib...), each with
                                             its license text

TX builds both into the program and shows them in Help > About TX > Licenses. Run the
script again after moving to a new version of Qt.

Where they come from: the LGPL is in <Qt>/Licenses/LICENSE (after the GPL, which comes
first); the notices are the attribution pages in Qt's documentation,
<Qt>/Docs/Qt-<version>/qt{core,gui,network}/*-attribution-*.html.
"""

import glob
import html
import os
import re
import sys

# Pages for parts of Qt that TX's programs don't contain: Android and the build tools.
SKIP = ("android", "extra-cmake-modules", "kwin")


def lgpl(qt):
    text = open(os.path.join(qt, "Licenses", "LICENSE"), encoding="utf-8").read()
    marker = "GNU LESSER GENERAL PUBLIC LICENSE\n                Version 3"
    start = text.index(marker)
    start = text.rindex("\n", 0, start) + 1       # from the start of that line
    return text[start:].rstrip() + "\n"


def page_text(path):
    page = open(path, encoding="utf-8").read()
    body = page[page.find("<h1"):]
    end = body.find('<div class="footer"')
    if end >= 0:
        body = body[:end]
    body = re.sub(r"<br ?/?>", "\n", body)
    body = re.sub(r"</(p|pre|h1|h2|h3|li)>", "\n\n", body)
    body = html.unescape(re.sub(r"<[^>]+>", "", body))
    # The pages end with Qt's own documentation notice; that isn't part of the license.
    cut = body.find("© 20")
    if cut >= 0 and "Qt Company" in body[cut:cut + 200]:
        body = body[:cut]
    body = re.sub(r"[ \t]+\n", "\n", body)
    body = re.sub(r"\n{3,}", "\n\n", body)
    return body.strip()


def notices(qt):
    docs = sorted(glob.glob(os.path.join(qt, "Docs", "Qt-*")))
    if not docs:
        sys.exit("No Qt documentation in " + os.path.join(qt, "Docs"))
    pages = []
    for module in ("qtcore", "qtgui", "qtnetwork"):
        for path in sorted(glob.glob(os.path.join(docs[-1], module, module + "-attribution-*.html"))):
            if not any(word in os.path.basename(path) for word in SKIP):
                pages.append(page_text(path))
    rule = "\n\n" + "=" * 72 + "\n\n"
    head = ("Third-party software in Qt\n\n"
            "TX uses Qt (" + os.path.basename(docs[-1]) + "), which contains the following "
            "software by others, each under its own license.")
    return head + rule + rule.join(pages) + "\n"


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    qt = os.path.expanduser(sys.argv[1])
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "resources", "licenses")
    os.makedirs(out, exist_ok=True)
    for name, text in (("LGPL-3.0.txt", lgpl(qt)), ("Qt-third-party.txt", notices(qt))):
        with open(os.path.join(out, name), "w", encoding="utf-8") as f:
            f.write(text)
        print("wrote", os.path.normpath(os.path.join(out, name)), len(text.splitlines()), "lines")


if __name__ == "__main__":
    main()
