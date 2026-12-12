// File > Import Text: a plain text file as a document. (AppDelegate.importText in the
// Swift TX.)

#pragma once

#include "model/TXFile.h"

namespace PlainText {

// A text file's bytes as TX's text: UTF-8 (or UTF-16 with a byte-order mark), else
// Latin-1, which accepts any bytes; every kind of line ending (\r\n, \r, U+2028,
// U+2029) made a paragraph break, and one at the very end dropped (the Swift TX's
// Export as Text adds it).
QString read(const QByteArray &bytes);

// A new document holding `text`, set as a text file is shown: Courier 12pt, ragged
// right, one space the width of one character, no extra space after sentences or
// between paragraphs. `settings` are those a new document gets.
TXFile document(const QString &text, DocumentSettings settings);

}  // namespace PlainText
