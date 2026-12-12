#include "model/Find.h"

namespace Find {

QList<Range> matches(const QString &text, const QString &target, bool ignoreCase)
{
    QList<Range> found;
    if (target.isEmpty())
        return found;
    const Qt::CaseSensitivity cs = ignoreCase ? Qt::CaseInsensitive : Qt::CaseSensitive;
    qsizetype i = text.indexOf(target, 0, cs);
    while (i >= 0) {
        found.append({int(i), int(i + target.size())});
        i = text.indexOf(target, i + target.size(), cs);
    }
    return found;
}

bool Match::comesBefore(const Match &other) const
{
    if (range.from != other.range.from)
        return range.from < other.range.from;
    return (inNote ? inNote->from : -1) < (other.inNote ? other.inNote->from : -1);
}

std::shared_ptr<const Footnote> noteAt(const TXFile &file, int c)
{
    if (c < 0 || c >= file.styles.size() || !file.styles[c])
        return nullptr;
    return file.styles[c]->footnote ? file.styles[c]->footnote : file.styles[c]->marginNote;
}

QList<Match> allMatches(const TXFile &file, const QString &target, bool ignoreCase)
{
    // A book's chapters are blanked out first.
    QString text = file.text;
    bool book = false;
    for (const ParagraphStyle &o : file.paragraphs)
        book = book || (o && o->included);
    auto included = [&](int p) { return p < file.paragraphs.size() && file.paragraphs[p] && file.paragraphs[p]->included; };
    if (book) {
        int p = 0;
        for (int i = 0; i < text.size(); ++i) {
            if (text[i] == '\n')
                ++p;
            else if (included(p))
                text[i] = QChar(0);
        }
    }
    QList<Match> result;
    for (const Range &r : matches(text, target, ignoreCase))
        result.append({r, std::nullopt});
    for (int c = 0; c < text.size() && c < file.styles.size(); ++c) {
        const std::shared_ptr<const Footnote> note = noteAt(file, c);
        if (!note || text[c] == QChar(0))
            continue;
        for (const Range &r : matches(note->text, target, ignoreCase))
            result.append({{c, c + 1}, r});
    }
    // C++ idiom: std::sort with a lambda that says which of two comes first.
    std::sort(result.begin(), result.end(), [](const Match &a, const Match &b) { return a.comesBefore(b); });
    return result;
}

Footnote replacing(const Footnote &note, Range range, const QString &replacement)
{
    Footnote result;
    result.text = note.text;
    result.text.replace(range.from, range.to - range.from, replacement);
    if (!note.styles.isEmpty()) {
        CharStyles styles = note.styles;
        styles.resize(note.text.size());
        const CharStyle style = styles.value(range.from);
        styles.remove(range.from, range.to - range.from);
        for (int k = 0; k < replacement.size(); ++k)
            styles.insert(range.from + k, style);
        bool any = false;
        for (const CharStyle &s : std::as_const(styles))
            any = any || s.has_value();
        if (any)
            result.styles = styles;
    }
    return result;
}

void setNote(TXFile &file, int c, const Footnote &note)
{
    if (c < 0 || c >= file.styles.size() || !file.styles[c])
        return;
    CharacterOverrides &style = *file.styles[c];
    if (style.footnote)
        style.footnote = std::make_shared<const Footnote>(note);
    else
        style.marginNote = std::make_shared<const Footnote>(note);
}

}  // namespace Find
