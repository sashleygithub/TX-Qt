// Sets a document's text in lines: each paragraph broken as TeX would, in its own
// font, size, spacing, indents and alignment, with each character's own font where it
// has one. (The part of PageCanvasView.layOutLines in the Swift TX that doesn't
// depend on the screen.)
//
// For now the lines go one under the other from the top of the first page's text
// area; pages, columns, headings, footnotes and the rest come in Phase 5.

#pragma once

#include "layout/LineBuilder.h"
#include "model/TXFile.h"

#include <QHash>

class Typesetter
{
public:
    // A line as it sits on the page.
    struct PlacedLine {
        BuiltLine line;
        Scaled baseline = 0;            // below the top of the text area
        int paragraph = 0;              // which paragraph it belongs to
        LineBuilderPtr builder;         // its paragraph's font (a word in another font carries its own)
    };

    // Sets the document's text in lines `settings.pageWidth` less the margins wide.
    void setFile(const TXFile &file);

    const QList<PlacedLine> &lines() const { return m_lines; }

    // The fonts the document names that this computer doesn't have, and the built-in
    // look-alikes standing in for them ("Palatino-Roman" → "TeX Gyre Pagella").
    const QStringList &substitutions() const { return m_substitutions; }

    // The paragraphs' builders, by settings. Every paragraph with the same font,
    // size and look shares one, as does every character.
    LineBuilderPtr builder(const QString &fontName, Scaled size, bool frenchSpacing,
                           bool hangingPunctuation, const CharacterOverrides *style = nullptr);

private:
    QList<LineBuilderPtr> fonts(const DocumentSettings &paragraph, const CharStyles &styles, qsizetype start,
                                qsizetype length);

    QList<PlacedLine> m_lines;
    QStringList m_substitutions;
    QHash<QString, LineBuilderPtr> m_builders;     // as an NSDictionary of builders by a key string
};
