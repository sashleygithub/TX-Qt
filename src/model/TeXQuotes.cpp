#include "model/TeXQuotes.h"

#include "model/TXFile.h"

void TeXQuotes::convert(QString &text, CharStyles &styles)
{
    // Quick way out: nothing to do in most text.
    if (!text.contains('`') && !text.contains('\''))
        return;
    QString newText;
    CharStyles newStyles;
    newText.reserve(text.size());     // room for all of it at once, like a malloc of the full size
    qsizetype i = 0;
    while (i < text.size()) {
        const QChar c = text[i];
        if (i < styles.size())
            newStyles.append(styles[i]);
        const bool quote = c == '`' || c == '\'';
        if (quote && i + 1 < text.size() && text[i + 1] == c) {
            newText += c == '`' ? QChar(0x201C) : QChar(0x201D);
            i += 2;
        } else {
            if (c == '`')
                newText += QChar(0x2018);
            else if (c == '\'')
                newText += QChar(0x2019);
            else
                newText += c;
            i += 1;
        }
    }
    text = newText;
    styles = newStyles;
}

namespace {

// The same note with its quotes made curly; nullptr stays nullptr.
std::shared_ptr<const Footnote> curled(const std::shared_ptr<const Footnote> &note)
{
    if (!note)
        return note;
    Footnote copy = *note;
    TeXQuotes::convert(copy.text, copy.styles);
    return std::make_shared<const Footnote>(copy);
}

}  // namespace

void TeXQuotes::convert(TXFile &file)
{
    convert(file.text, file.styles);
    for (CharStyle &style : file.styles) {
        if (style && (style->footnote || style->marginNote)) {
            style->footnote = curled(style->footnote);
            style->marginNote = curled(style->marginNote);
        }
    }
}
