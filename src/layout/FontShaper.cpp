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

FontShaper::FontShaper(const QString &family, Scaled size, bool bold, bool italic, int kerning)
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
    m_profiles = GlyphProfiles(m_raw);
    // Monospaced (Courier, Menlo): told by the widths themselves, since what systems
    // report about a font's pitch differs.
    const Scaled i = width("i");
    m_monospaced = i > 0 && width("m") == i && width("W") == i && width(".") == i;
    // The guard keeps letters apart, but not in a monospaced font's columns. Words
    // measured so far were measured without it.
    m_guard = !m_monospaced;
    m_kerning = m_monospaced ? -1 : std::clamp(kerning, -1, 100);
    m_shaped.clear();
}

// Whether the guard may space a word's letters apart: not in scripts whose letters
// join or stack (Arabic, Syriac, Mongolian, the Indic scripts, Thai, Tibetan,
// Myanmar), where touching is the point. Hebrew is left alone too.
bool FontShaper::lettersStandApart(const QString &word)
{
    for (QChar c : word) {
        const char16_t u = c.unicode();
        if ((u >= 0x0590 && u <= 0x0FFF) || (u >= 0x1000 && u <= 0x109F) || (u >= 0x1800 && u <= 0x18AF)
            || (u >= 0xA840 && u <= 0xA8FF) || (u >= 0xFB1D && u <= 0xFDFF) || (u >= 0xFE70 && u <= 0xFEFF))
            return false;
    }
    return true;
}

Scaled FontShaper::toSp(double designUnits) const
{
    return Scaled(std::llround(designUnits * double(m_size) / m_unitsPerEm));
}

double FontShaper::desiredGap(double ink, double minimum, double most, int kerning)
{
    if (ink < minimum)
        return minimum;                    // the guard: open it up
    if (kerning < 0)
        return ink;                        // no kerning of TX's: as it is
    return ink - kerning / 100.0 * std::min(ink - minimum, most);
}

Scaled FontShaper::width(const QString &word) const
{
    if (word.isEmpty())
        return 0;
    return toSp(shape(word).width);
}

const QList<QGlyphRun> &FontShaper::glyphRuns(const QString &word) const
{
    return shape(word).runs;
}

quint32 FontShaper::firstGlyph(const QString &word) const
{
    return word.isEmpty() ? 0 : shape(word).first;
}

quint32 FontShaper::lastGlyph(const QString &word, double *x) const
{
    if (word.isEmpty())
        return 0;
    const Shaped &shaped = shape(word);
    if (x)
        *x = shaped.lastX;
    return shaped.last;
}

const FontShaper::Shaped &FontShaper::shape(const QString &word) const
{
    if (auto it = m_shaped.constFind(word); it != m_shaped.constEnd())
        return it.value();

    QTextLayout layout(word, m_font);
    layOut(layout);
    const QTextLine line = layout.lineAt(0);
    Shaped shaped;
    shaped.runs = layout.glyphRuns();

    // Every glyph of the word, left to right: which run, which glyph in it, where it
    // is, how far it advances, and whether it is in this font (a fallback font's
    // glyphs have no profiles here, so the guard leaves them alone).
    struct Placed {
        int run, index;
        quint32 glyph;
        double x, advance;
        bool ours;
    };
    QList<Placed> glyphs;
    for (int r = 0; r < shaped.runs.size(); ++r) {
        const QGlyphRun &run = shaped.runs[r];
        const QList<quint32> indexes = run.glyphIndexes();
        const QList<QPointF> positions = run.positions();
        const QList<QPointF> advances = run.rawFont().advancesForGlyphIndexes(indexes);
        const bool ours = run.rawFont() == m_raw;
        for (int k = 0; k < indexes.size(); ++k)
            glyphs.append({r, k, indexes[k], positions[k].x(), advances.value(k).x(), ours});
    }
    // C++ idiom: a lambda, [](...) { ... }, is an unnamed function written where it is
    // needed, like an Objective-C block; this one tells std::sort the order.
    std::stable_sort(glyphs.begin(), glyphs.end(), [](const Placed &a, const Placed &b) { return a.x < b.x; });

    // The guard, and TX's kerning: wherever two neighbors should be closer or farther
    // apart (desiredGap), the rest of the word moves by the difference. A glyph with no
    // advance (an accent placed over the letter before it) moves with that letter and
    // is skipped.
    const bool guard = m_guard && lettersStandApart(word);
    double shift = 0;
    const Placed *previous = nullptr;
    QList<double> newX(glyphs.size());
    for (int g = 0; g < glyphs.size(); ++g) {
        const Placed &glyph = glyphs[g];
        if (glyph.advance > 0) {
            if (guard && previous && previous->ours && glyph.ours) {
                if (const std::optional<double> ink = m_profiles.glyphGap(previous->glyph, glyph.glyph)) {
                    // The profiles' gap is for the glyphs a full advance apart; the font
                    // may have kerned them closer.
                    const double gap = *ink + (glyph.x - previous->x - previous->advance);
                    // With TX's kerning, the font's kern is replaced: the pair is set
                    // from its unkerned gap. Without it, only the guard acts.
                    const double desired = m_kerning >= 0 ? desiredGap(*ink, minimumGap(), mostTightening(), m_kerning)
                                                          : desiredGap(gap, minimumGap(), mostTightening(), -1);
                    if (std::abs(desired - gap) > 1e-6) {
                        shaped.extras.append(QPointF(glyph.x, desired - gap));
                        shift += desired - gap;
                    }
                }
            }
            previous = &glyph;
        }
        newX[g] = glyph.x + shift;
    }
    // The runs again, at the new places, with the baseline at y = 0 (QTextLayout
    // puts the top of the line there).
    QList<QList<QPointF>> positions;
    for (const QGlyphRun &run : shaped.runs)
        positions.append(run.positions());
    for (int g = 0; g < glyphs.size(); ++g)
        positions[glyphs[g].run][glyphs[g].index] = QPointF(newX[g], positions[glyphs[g].run][glyphs[g].index].y() - line.ascent());
    for (int r = 0; r < shaped.runs.size(); ++r)
        shaped.runs[r].setPositions(positions[r]);
    shaped.width = line.naturalTextWidth() + shift;

    // The word's edges, for a font change next to it.
    bool seenFirst = false;
    for (int g = 0; g < glyphs.size(); ++g) {
        if (glyphs[g].advance <= 0)
            continue;
        if (!seenFirst)
            shaped.first = glyphs[g].ours ? glyphs[g].glyph : 0;
        seenFirst = true;
        shaped.last = glyphs[g].ours ? glyphs[g].glyph : 0;
        shaped.lastX = newX[g];
    }
    return m_shaped.insert(word, shaped).value();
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
    const double x = layout.lineAt(0).cursorToX(count);
    // Plus the space the guard added at or before that place.
    double extra = 0;
    for (const QPointF &added : shape(word).extras) {
        if (added.x() <= x + 0.01)
            extra += added.y();
    }
    return toSp(x + extra);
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
