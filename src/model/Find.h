// Find and Replace in a document: where a string occurs in the text and in the
// footnotes and marginal notes, and replacing it. (The Find panel's work in
// PageCanvasView.swift, without the panel.)

#pragma once

#include "model/TXFile.h"

#include <optional>

namespace Find {

// A stretch of characters: [from, to).
struct Range {
    int from = 0;
    int to = 0;
    bool operator==(const Range &) const = default;
};

// Where `target` is in `text`, one match after another (not overlapping). With
// `ignoreCase`, "Apple" matches "apple".
QList<Range> matches(const QString &text, const QString &target, bool ignoreCase);

// A match: characters of the text; or, in a note, the note's mark (`range`) and the
// characters of the note's text (`inNote`).
struct Match {
    Range range;
    std::optional<Range> inNote;
    bool operator==(const Match &) const = default;
    // The order Find goes in: a note's matches come just after its mark, as they would
    // in LaTeX's source.
    bool comesBefore(const Match &other) const;
};

// Every match in the document's text (a book's chapters left out: they are changed
// in their own files) and its notes, in order.
QList<Match> allMatches(const TXFile &file, const QString &target, bool ignoreCase);

// The note whose mark is character c (a footnote or a marginal note), or null.
std::shared_ptr<const Footnote> noteAt(const TXFile &file, int c);
// The note's text with `range` replaced: the new characters take the settings of the
// first one replaced.
Footnote replacing(const Footnote &note, Range range, const QString &replacement);
// Put a changed note in place of the one whose mark is character c.
void setNote(TXFile &file, int c, const Footnote &note);

}  // namespace Find
