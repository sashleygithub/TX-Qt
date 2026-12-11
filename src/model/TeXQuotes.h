// TeX's quotation marks in text already written (an older document): `` and '' become
// “ and ”, and ` and ' become ‘ and ’, as they would if typed on the page today.
// (TeXQuotes in Footnotes.swift.)

#pragma once

#include "model/Styles.h"

struct TXFile;

namespace TeXQuotes {

// The text with its marks made curly. `styles` (one per character, or empty) is kept
// in step: a pair of marks becomes one, with the first mark's settings.
void convert(QString &text, CharStyles &styles);

// A document's text, and the text of its footnotes and marginal notes.
void convert(TXFile &file);

}  // namespace TeXQuotes
