#include "model/Spelling.h"

#include <algorithm>

namespace Spelling {

namespace {

bool isApostrophe(QChar c)
{
    return c == '\'' || c == QChar(0x2019);
}

}  // namespace

QList<Word> words(const QString &text, const CharStyles &styles, int from, int to)
{
    const int size = int(text.size());
    auto partOfWord = [&](int i) { return i >= 0 && i < size && text[i].isLetterOrNumber(); };
    // An apostrophe between two letters belongs to the word.
    auto inWord = [&](int i) {
        return partOfWord(i) || (i > 0 && i < size && isApostrophe(text[i]) && partOfWord(i - 1) && partOfWord(i + 1));
    };
    from = std::clamp(from, 0, size);
    to = std::clamp(to, from, size);
    while (from > 0 && inWord(from - 1))
        --from;
    QList<Word> found;
    int i = from;
    while (i < size && (i < to || inWord(i))) {
        if (!inWord(i)) {
            ++i;
            continue;
        }
        const int start = i;
        bool check = true;
        while (i < size && inWord(i)) {
            if (text[i].isNumber())
                check = false;
            // A logo's letters are raised, lowered or kerned (Edit > Insert Logo).
            const CharStyle &style = i < styles.size() ? styles[i] : CharStyle();
            if (style && (style->raise.value_or(0) != 0 || style->kern.value_or(0) != 0))
                check = false;
            ++i;
        }
        if (check && i - start > 1)
            found.append({start, i});
    }
    return found;
}

QString checkable(const QString &word)
{
    QString s = word;
    s.replace(QChar(0x2019), '\'');
    return s;
}

}  // namespace Spelling
