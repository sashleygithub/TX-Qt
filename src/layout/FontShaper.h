// One font at one size, measuring words the way the Swift TX's LineBuilder measured
// them with Core Text: each word shaped as a whole (kerning, ligatures such as fi and
// fl), and its width in TeX's scaled points.
//
// The key to identical line breaks on every system: Qt is asked for the font at a
// pixel size equal to the font's units per em, with hinting off. Then every length Qt
// reports is in the font's own design units, which are the same on the Mac, Linux and
// Windows, and Qt shapes with the same HarfBuzz everywhere. Design units are turned
// into sp by the font's size: a font of size 10pt has an em of 655360 sp.

#pragma once

#include "engine/Units.h"
#include "layout/GlyphProfiles.h"

#include <QFont>
#include <QGlyphRun>
#include <QHash>
#include <QRawFont>

class FontShaper
{
public:
    // `family`: as Qt names it ("TeX Gyre Termes", "Times"). `size`: in sp, in TeX
    // points (10pt = 655360 sp), which is also the width of one em.
    // `kerning`: TX's kerning, 0 to 100 (see below), or -1 for the font's own.
    FontShaper(const QString &family, Scaled size, bool bold = false, bool italic = false, int kerning = -1);

    // False if the family isn't installed (Qt then substitutes another font).
    bool isExactMatch() const { return m_exact; }
    QString family() const { return m_font.family(); }
    Scaled size() const { return m_size; }
    bool isMonospaced() const { return m_monospaced; }

    // The width of a word as the font sets it, kerning and ligatures included, and
    // the collision guard's extra space (see collisionGuard below).
    // Remembered: measuring is the slow part of setting a paragraph.
    Scaled width(const QString &word) const;

    // The word's glyphs where they are drawn, in design units, with the baseline at
    // y = 0 and the word starting at x = 0: what the width above measured.
    const QList<QGlyphRun> &glyphRuns(const QString &word) const;

    // The collision guard: no two neighboring glyphs of a word come closer than a
    // fiftieth of an em (20 units in a font of 1000), even where the font's own
    // spacing or kerning would make them touch (Termes's f? and f'). Off in monospaced
    // fonts, whose letters must stay in columns, and in scripts whose letters join.
    static constexpr int kMinimumGapPerEm = 100;     // the gap is 1/100 em
    double minimumGap() const { return double(m_unitsPerEm) / kMinimumGapPerEm; }
    bool guardsCollisions() const { return m_guard; }

    // TX's kerning (the Kerning character setting). For each pair of letters whose
    // ink can be measured, the gap at normal spacing (without the font's kern) is
    // closed by this percentage of the way to the minimum gap: 0 is the font's
    // spacing without its kerning, 100 brings every such pair to the minimum, so
    // letters never touch. A pair closes by at most `mostTightening`, so an o doesn't
    // slide under a T's bar. Pairs whose ink shares no height (a period before a
    // closing quote) keep the font's own kern.
    static constexpr double kMostTighteningPerEm = 0.15;
    int kerning() const { return m_kerning; }
    double mostTightening() const { return m_unitsPerEm * kMostTighteningPerEm; }

    // The gap a pair should have, from its gap at normal spacing (`ink`, without the
    // font's kern), the minimum, the most it may close, and the kerning (-1: none, so
    // only the guard). In any one unit: design units or sp.
    static double desiredGap(double ink, double minimum, double most, int kerning);
    const GlyphProfiles &profiles() const { return m_profiles; }
    // False for words in scripts whose letters join or stack, which the guard leaves alone.
    static bool lettersStandApart(const QString &word);

    // The first and last glyph of a word that the guard can measure (0 if the word
    // ends in a fallback font's glyph), and where the last one starts, in design units:
    // for guarding where the font changes in the middle of a word (LineBuilder).
    quint32 firstGlyph(const QString &word) const;
    quint32 lastGlyph(const QString &word, double *x = nullptr) const;

    // How far the word's letters reach above and below the baseline (from the glyphs'
    // outlines, as XeTeX measures a word in an OpenType font).
    struct HeightDepth {
        Scaled height = 0;
        Scaled depth = 0;
    };
    HeightDepth heightDepth(const QString &word) const;

    // The font's capital and x-heights, and how wide a piece of text's ink is (its
    // glyphs' outlines, not their advance widths), for drop caps.
    Scaled capHeight() const { return toSp(m_raw.capHeight()); }
    Scaled xHeight() const { return toSp(m_raw.xHeight()); }
    Scaled inkWidth(const QString &text) const;
    Scaled inkLeft(const QString &text) const;     // where the ink starts, right of the origin

    // Where the insertion point goes after the first `count` UTF-16 units of a word,
    // from the start of the word (inside a ligature such as fi too).
    Scaled offset(const QString &word, int count) const;

    // The font at the size Qt measures it in (units per em), for drawing.
    const QFont &designFont() const { return m_font; }
    const QRawFont &rawFont() const { return m_raw; }   // the same, for glyph outlines
    int unitsPerEm() const { return m_unitsPerEm; }

    // Design units to sp, rounded to the nearest sp.
    Scaled toSp(double designUnits) const;

private:
    QRectF inkRect(const QString &text) const;   // in design units

    // A word shaped and guarded: its glyphs where they go, its width, and where the
    // guard added space (at which x, before the guard, and how much), all in design units.
    struct Shaped {
        QList<QGlyphRun> runs;
        double width = 0;
        QList<QPointF> extras;     // x: where, y: how much
        quint32 first = 0, last = 0;
        double lastX = 0;
    };
    const Shaped &shape(const QString &word) const;

    GlyphProfiles m_profiles;
    bool m_guard = false;
    int m_kerning = -1;
    QFont m_font;
    QRawFont m_raw;
    int m_unitsPerEm = 1000;
    Scaled m_size;
    bool m_exact = false;
    bool m_monospaced = false;

    // C++ idiom: `mutable` lets a const method (one that promises not to change the
    // object) still fill in a cache, which changes nothing anyone can see.
    mutable QHash<QString, Shaped> m_shaped;
    mutable QHash<QString, HeightDepth> m_heightDepths;
};
