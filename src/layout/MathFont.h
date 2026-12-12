// An OpenType math font (Latin Modern Math, TeX Gyre Termes Math, TeX Gyre Pagella
// Math), with what TeX needs from it: the font's MATH table, which holds what TeX's
// \fontdimen parameters of families 2 and 3 held for Computer Modern (the axis height,
// how far superscripts go up, the thickness of a fraction's rule), each glyph's italic
// correction, and the larger sizes and the pieces of the symbols that grow (roots,
// parentheses, big operators). See the OpenType specification's "MATH" table.
//
// Lengths are in the font's design units (1000 to the em in these fonts), the same on
// every system. MathLayout turns them into sp.

#pragma once

#include <QHash>
#include <QList>
#include <QRawFont>
#include <QRectF>
#include <QString>

#include <memory>
#include <optional>

class MathFont
{
public:
    // The MATH table's constants we use, in design units (percentages for the two scale-downs).
    struct Constants {
        int scriptPercentScaleDown = 70, scriptScriptPercentScaleDown = 50;
        int displayOperatorMinHeight = 0;
        int axisHeight = 0, accentBaseHeight = 0;
        int subscriptShiftDown = 0, subscriptTopMax = 0, subscriptBaselineDropMin = 0;
        int superscriptShiftUp = 0, superscriptShiftUpCramped = 0, superscriptBottomMin = 0;
        int superscriptBaselineDropMax = 0, subSuperscriptGapMin = 0, superscriptBottomMaxWithSubscript = 0;
        int spaceAfterScript = 0;
        int upperLimitGapMin = 0, upperLimitBaselineRiseMin = 0, lowerLimitGapMin = 0, lowerLimitBaselineDropMin = 0;
        int fractionNumeratorShiftUp = 0, fractionNumeratorDisplayStyleShiftUp = 0;
        int fractionDenominatorShiftDown = 0, fractionDenominatorDisplayStyleShiftDown = 0;
        int fractionNumeratorGapMin = 0, fractionNumDisplayStyleGapMin = 0, fractionRuleThickness = 0;
        int fractionDenominatorGapMin = 0, fractionDenomDisplayStyleGapMin = 0;
        int radicalVerticalGap = 0, radicalDisplayStyleVerticalGap = 0, radicalRuleThickness = 0;
        int radicalExtraAscender = 0, radicalKernBeforeDegree = 0, radicalKernAfterDegree = 0;
        int radicalDegreeBottomRaisePercent = 60;
    };

    // A larger size of a glyph, and how tall (or wide) it is.
    struct Variant {
        quint32 glyph = 0;
        int advance = 0;
    };
    // A piece of a glyph built from parts (a very tall root sign: its bottom, a
    // straight piece repeated as often as needed, its top), listed bottom to top.
    struct Part {
        quint32 glyph = 0;
        int startConnector = 0, endConnector = 0, fullAdvance = 0;
        bool extender = false;
    };

    // The built-in font for a document font's family: TeX Gyre Termes Math for Termes
    // (and Times), Pagella Math for Pagella (and Palatino), Latin Modern Math for the rest.
    static std::shared_ptr<const MathFont> forTextFamily(const QString &family);
    // A font file's bytes (for the tests too).
    explicit MathFont(const QByteArray &data);

    bool isValid() const { return m_valid; }
    QString familyName() const { return m_raw.familyName(); }
    int unitsPerEm() const { return m_unitsPerEm; }
    const Constants &constants() const { return m_c; }

    // The glyph for a character (0 if the font has none).
    quint32 glyph(char32_t c) const;
    int advance(quint32 glyph) const;
    // A glyph's ink, in design units, y upward from the baseline (as TeX's height and
    // depth: top is the height, -bottom the depth).
    struct Ink {
        int left = 0, right = 0, top = 0, bottom = 0;
    };
    Ink ink(quint32 glyph) const;
    int italicCorrection(quint32 glyph) const;
    // Where an accent goes over a glyph (or, for an accent, its own middle); nothing
    // if the font doesn't say.
    std::optional<int> topAccent(quint32 glyph) const;
    QList<Variant> verticalVariants(quint32 glyph) const;
    QList<Part> verticalAssembly(quint32 glyph) const;
    int minConnectorOverlap() const { return m_minConnectorOverlap; }

    // The font at a pixel size of one em = units per em, for drawing (as FontShaper).
    const QRawFont &rawFont() const { return m_raw; }

private:
    void readTable(const QByteArray &math);
    QRawFont m_raw;
    bool m_valid = false;
    int m_unitsPerEm = 1000;
    Constants m_c;
    QHash<quint32, int> m_italics;
    QHash<quint32, int> m_topAccents;
    QHash<quint32, QList<Variant>> m_vertical;
    QHash<quint32, QList<Part>> m_assemblies;
    int m_minConnectorOverlap = 0;
    mutable QHash<quint32, Ink> m_inks;
};
