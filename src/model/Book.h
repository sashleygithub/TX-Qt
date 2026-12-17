// Books made of chapter files, as LaTeX makes them with \include. (Book.swift.)
//
// A book's folder holds a TX document named "book" (book.tx). Its lines name the
// book's files in order, one per line, with \tableofcontents and \printindex where
// the contents and the index go. Its settings are the whole book's: paper, margins,
// fonts, headers and footers, heading styles, right-hand openings. File > Export Book
// as PDF sets the whole book as one text; a chapter file's own settings are ignored,
// as LaTeX ignores everything but the main file's preamble.
//
// (The Swift TX also has an older kind of book, with markers that show the chapters
// inside the book's window. TX keeps those markers in the file but doesn't show them.)

#pragma once

#include "model/TXFile.h"

#include <functional>
#include <optional>

namespace Book {

inline const QString contentsLine = QStringLiteral("\\tableofcontents");
inline const QString indexLine = QStringLiteral("\\printindex");

// What a book needs from a chapter file.
struct Chapter {
    QString text;
    QList<ParagraphStyle> paragraphs;
    CharStyles styles;
};

// Whether the file is a book's file: named "book" (book.tx), in any case.
bool isBookFile(const QString &path);

// A line of the list as the name of a file in `folder`: as written, or with ".tx"
// added; nothing if neither is there.
std::optional<QString> fileName(const QString &line, const QString &folder);

// How the book names a file: relative to the book's folder when the file is in it
// (or below it), else its full path.
QString pathFor(const QString &file, const QString &bookFile);

// Read a chapter file (a .tx document), with TeX's quotes made curly as when it is
// opened; nothing if it can't be read.
std::optional<Chapter> load(const QString &path);

// The whole book as one text (its settings are the book file's): each file's
// paragraphs in turn, each file starting a new page, the contents and the index where
// their lines are. The main matter (arabic page numbers from 1) starts with the first
// file that has a numbered chapter (an unnumbered one, such as a preface, is front
// matter), unless a file starts it itself. `missing` lists the lines
// that name no file. `load` reads the file a line names (nothing: it isn't there).
struct Assembled {
    TXFile file;
    QStringList missing;
};
Assembled assemble(const QString &list, const DocumentSettings &settings,
                   const std::function<std::optional<Chapter>(const QString &line)> &load);

// The settings a book is set with, as the Chicago Manual of Style lays a book out:
// left and right pages with mirrored margins and mirrored headers and footers, and
// roman page numbers for the front matter when the book has a main matter.
DocumentSettings bookSettings(DocumentSettings settings, bool hasMainMatter);

// A chapter file opened on its own: how many chapters come before it in its book
// (the book file in its folder, which lists it), so that its chapters are numbered
// as in the book, as LaTeX's \include numbers them from the .aux files of the chapters
// before. Nothing if no book in its folder lists it.
std::optional<int> chaptersBefore(const QString &file);

}  // namespace Book
