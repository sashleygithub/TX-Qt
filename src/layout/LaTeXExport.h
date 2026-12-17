// File > Export as LaTeX: a document (or a whole book) as a LaTeX file that LuaLaTeX
// or XeLaTeX typesets, on the user's own computer or at overleaf.com. For the writer
// who needs what TX can't do: export, then go on in LaTeX itself.
//
// TX's settings become LaTeX's nearest equivalents: the paper and margins (geometry),
// the fonts (fontspec, with a TeX Live font standing in for one LaTeX may not find),
// formulas (already kept as LaTeX), headings (\chapter, \section...), footnotes,
// marginal notes, the index (imakeidx), headers and footers (fancyhdr). The pages
// won't break exactly where TX breaks them: LaTeX makes its own choices.
//
// It lives in the layout layer because it asks FontCatalog for fonts' family names.

#pragma once

#include "model/TXFile.h"

#include <QString>

namespace LaTeXExport {

struct Options
{
    bool book = false;           // a whole book (LaTeX's book class), from Book::assemble
    QString title;               // the document's name, for the comment at the top
};

// The whole .tex file.
QString write(const TXFile &file, const Options &options = {});

// Text with LaTeX's special characters made safe: # $ % & _ { } ~ ^ \ .
QString escaped(const QString &text);

// A length in TeX's points, as LaTeX writes it: 72.27pt, 12pt.
QString points(Scaled sp);

}  // namespace LaTeXExport
