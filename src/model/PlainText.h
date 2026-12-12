// File > Export as Text and Import Text: a document's text as a plain text file, and
// a plain text file as a document. (TXDocument.plainText and AppDelegate.importText in
// the Swift TX.)

#pragma once

#include "model/TXFile.h"

namespace PlainText {

// The document's characters as plain text: one line per paragraph, each ending with
// a line feed. Fonts, sizes, settings and page breaks are left out. A fill (TeX's
// \hfill) becomes a tab, the nearest thing a text file has; a forced line break
// becomes Unicode's line separator, which editors show as a new line in the paragraph.
QString fromText(const QString &text);

// A text file's bytes as TX's text: UTF-8 (or UTF-16 with a byte-order mark), else
// Latin-1, which accepts any bytes; every kind of line ending (\r\n, \r, U+2028,
// U+2029) made a paragraph break, and one at the very end dropped (Export as Text
// adds it).
QString read(const QByteArray &bytes);

// A new document holding `text`, set as a text file is shown: Courier 12pt, ragged
// right, one space the width of one character, no extra space after sentences or
// between paragraphs. `settings` are those a new document gets.
TXFile document(const QString &text, DocumentSettings settings);

}  // namespace PlainText
