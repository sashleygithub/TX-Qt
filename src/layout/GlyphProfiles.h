// How close two glyphs can come before their ink touches: the measure behind TX's
// collision guard and its kerning percentage.
//
// Each glyph gets a profile: its outline is cut into thin horizontal bands, and for
// each band we note the leftmost and rightmost ink. Put glyph A at the origin and
// glyph B after A's advance (no kerning); in each band where both have ink, the gap is
//     (A's advance + B's leftmost ink) − A's rightmost ink
// and the pair's gap is the smallest of these. Slide B left by that much and the two
// just touch. A negative gap means the glyphs already overlap at normal spacing.
//
// Everything is in the font's design units (the font is asked for at a pixel size of
// its units per em, as in FontShaper), so a gap is measured once per font face and
// scaled to any point size: point size never changes the shapes, only their scale.

#pragma once

#include <QHash>
#include <QRawFont>
#include <QVector>

#include <optional>

class GlyphProfiles
{
public:
    // `font`: a QRawFont at a pixel size equal to its units per em, such as
    // FontShaper::rawFont().
    explicit GlyphProfiles(const QRawFont &font);
    GlyphProfiles() = default;     // none yet: assigned a real one later

    // The band height, in design units: a 250th of an em (4 units in a font of 1000).
    double bandHeight() const { return m_band; }

    // The gap between two glyphs set side by side at normal spacing, in design units.
    // C++ idiom: std::optional<double> is a double that may be missing, like a pointer
    // that may be NULL but without the pointer; here it is missing when the two glyphs
    // have no ink at any common height (a space, or a comma beside a superior figure),
    // so they could never touch. Test with `if (g)`, read with `*g`.
    std::optional<double> glyphGap(quint32 left, quint32 right) const;

    // The same for two characters (each set as one glyph, no ligatures).
    // (A different name from glyphGap on purpose: C++ would turn gap('H', 'H') into
    // glyph numbers 72 and 72, since it prefers char → integer over char → QChar.)
    std::optional<double> gap(QChar left, QChar right) const;

    quint32 glyphFor(QChar c) const;

    // Two glyphs from different fonts, sizes or baselines (an italic f before a roman
    // parenthesis, a superscript). Each side gives its font's profiles, the glyph, where
    // its origin is (in sp, from any common point), its scale (sp per design unit) and
    // how far its baseline is raised (sp). The result is the smallest horizontal gap
    // between their inks, in sp, or missing if they share no height.
    struct Side {
        const GlyphProfiles *profiles = nullptr;
        quint32 glyph = 0;
        double origin = 0;
        double scale = 1;
        double raise = 0;
    };
    static std::optional<double> gapBetween(const Side &left, const Side &right);

private:
    // One glyph's profile. Band k covers heights from (first + k) * band to
    // (first + k + 1) * band, measured upward from the baseline. A band with no ink
    // has left > right.
    struct Profile {
        int first = 0;
        QVector<double> left, right;
        double advance = 0;
    };
    const Profile &profile(quint32 glyph) const;

    QRawFont m_font;
    double m_band = 4;
    // Both caches start empty and fill as glyphs and pairs are met (`mutable`: see
    // FontShaper.h). A pair's key is the two glyph numbers in one 64-bit integer.
    mutable QHash<quint32, Profile> m_profiles;
    mutable QHash<quint64, std::optional<double>> m_gaps;
};
