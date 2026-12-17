// The words a spell checker looks at (Edit > Check Spelling While Typing): runs of
// letters, with an apostrophe inside a word ("don't") kept as part of it. A run with
// a digit in it ("B52", "2nd") is no word to check, nor are one-letter words, nor the
// letters of a logo (TeX's raised and kerned letters). The checking itself is the
// system's (Platform.h).

#pragma once

#include "model/Styles.h"

#include <QList>
#include <QString>

namespace Spelling {

struct Word {
    int from = 0, to = 0;            // characters [from, to) of the text
    bool operator==(const Word &) const = default;
};

// The words that touch characters [from, to) of `text`, each whole (so a word that
// starts before `from` is found from its start).
QList<Word> words(const QString &text, const CharStyles &styles, int from, int to);

// The word as the checker gets it: the typographer's apostrophe (’) as the plain one.
QString checkable(const QString &word);

}  // namespace Spelling
