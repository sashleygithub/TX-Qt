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

#include <QFont>
#include <QHash>
#include <QRawFont>

class FontShaper
{
public:
    // `family`: as Qt names it ("TeX Gyre Termes", "Times"). `size`: in sp, in TeX
    // points (10pt = 655360 sp), which is also the width of one em.
    FontShaper(const QString &family, Scaled size, bool bold = false, bool italic = false);

    // False if the family isn't installed (Qt then substitutes another font).
    bool isExactMatch() const { return m_exact; }
    QString family() const { return m_font.family(); }
    Scaled size() const { return m_size; }
    bool isMonospaced() const { return m_monospaced; }

    // The width of a word as the font sets it, kerning and ligatures included.
    // Remembered: measuring is the slow part of setting a paragraph.
    Scaled width(const QString &word) const;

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
    QFont m_font;
    QRawFont m_raw;
    int m_unitsPerEm = 1000;
    Scaled m_size;
    bool m_exact = false;
    bool m_monospaced = false;

    // C++ idiom: `mutable` lets a const method (one that promises not to change the
    // object) still fill in a cache, which changes nothing anyone can see.
    mutable QHash<QString, Scaled> m_widths;
    mutable QHash<QString, HeightDepth> m_heightDepths;
};
