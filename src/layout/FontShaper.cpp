#include "layout/FontShaper.h"

#include <QFontInfo>
#include <QGlyphRun>
#include <QTextLayout>

#include <algorithm>
#include <cmath>

namespace {

// Lays out one word on one line, with no wrapping. QTextLayout is Qt's shaper: it
// runs HarfBuzz and gives the glyphs and their positions.
// C++ idiom: QTextLayout can't be copied, so the caller makes it and we fill it in
// through a reference.
void layOut(QTextLayout &layout)
{
    QTextOption option;
    option.setWrapMode(QTextOption::NoWrap);
    layout.setTextOption(option);
    layout.setCacheEnabled(true);
    layout.beginLayout();
    layout.createLine();
    layout.endLayout();
}

}  // namespace

FontShaper::FontShaper(const QString &family, Scaled size, bool bold, bool italic)
    : m_size(size)
{
    m_font = QFont(family);
    m_font.setBold(bold);
    m_font.setItalic(italic);
    m_font.setHintingPreference(QFont::PreferNoHinting);
    m_font.setKerning(true);
    m_exact = QFontInfo(m_font).family().compare(family, Qt::CaseInsensitive) == 0;

    // Find the font's units per em, then ask for it at that many pixels.
    m_unitsPerEm = std::max(16, int(std::lround(QRawFont::fromFont(m_font).unitsPerEm())));
    m_font.setPixelSize(m_unitsPerEm);
    m_raw = QRawFont::fromFont(m_font);
    // Monospaced (Courier, Menlo): told by the widths themselves, since what systems
    // report about a font's pitch differs.
    const Scaled i = width("i");
    m_monospaced = i > 0 && width("m") == i && width("W") == i && width(".") == i;
}

Scaled FontShaper::toSp(double designUnits) const
{
    return Scaled(std::llround(designUnits * double(m_size) / m_unitsPerEm));
}

Scaled FontShaper::width(const QString &word) const
{
    if (word.isEmpty())
        return 0;
    if (auto it = m_widths.constFind(word); it != m_widths.constEnd())
        return it.value();
    QTextLayout layout(word, m_font);
    layOut(layout);
    const Scaled w = toSp(layout.lineAt(0).naturalTextWidth());
    m_widths.insert(word, w);
    return w;
}

FontShaper::HeightDepth FontShaper::heightDepth(const QString &word) const
{
    if (auto it = m_heightDepths.constFind(word); it != m_heightDepths.constEnd())
        return it.value();
    QTextLayout layout(word, m_font);
    layOut(layout);
    double top = 0, bottom = 0;
    // Each run of glyphs in one font (a fallback font may set a letter this font lacks).
    for (const QGlyphRun &run : layout.glyphRuns()) {
        const QRawFont font = run.rawFont();
        for (quint32 glyph : run.glyphIndexes()) {
            const QRectF r = font.boundingRect(glyph);   // y grows downward, as on screen
            if (r.isEmpty())
                continue;
            top = std::max(top, -r.top());
            bottom = std::max(bottom, r.bottom());
        }
    }
    const HeightDepth result{toSp(top), toSp(bottom)};
    m_heightDepths.insert(word, result);
    return result;
}

Scaled FontShaper::offset(const QString &word, int count) const
{
    if (count <= 0)
        return 0;
    if (count >= word.size())
        return width(word);
    QTextLayout layout(word, m_font);
    layOut(layout);
    return toSp(layout.lineAt(0).cursorToX(count));
}

Scaled FontShaper::inkWidth(const QString &text) const
{
    return toSp(inkRect(text).width());
}

Scaled FontShaper::inkLeft(const QString &text) const
{
    return toSp(inkRect(text).left());
}

QRectF FontShaper::inkRect(const QString &text) const
{
    QTextLayout layout(text, m_font);
    layOut(layout);
    QRectF ink;
    for (const QGlyphRun &run : layout.glyphRuns()) {
        const QRawFont font = run.rawFont();
        const QList<quint32> glyphs = run.glyphIndexes();
        const QList<QPointF> positions = run.positions();
        for (qsizetype k = 0; k < glyphs.size(); ++k)
            ink = ink.united(font.boundingRect(glyphs[k]).translated(positions[k]));
    }
    return ink;
}
