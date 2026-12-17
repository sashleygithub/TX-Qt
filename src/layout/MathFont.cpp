#include "layout/MathFont.h"

#include <QFile>
#include <QMutex>

#include <cmath>

namespace {

// The MATH table is big-endian, as every OpenType table: these read its numbers.
class Table
{
public:
    explicit Table(const QByteArray &data) : m_d(data) {}
    bool has(int offset, int bytes) const { return offset >= 0 && offset + bytes <= m_d.size(); }
    int u16(int offset) const
    {
        if (!has(offset, 2))
            return 0;
        return (quint8(m_d[offset]) << 8) | quint8(m_d[offset + 1]);
    }
    int s16(int offset) const { return qint16(quint16(u16(offset))); }

    // A Coverage table: the glyphs it lists, each with its index in the list.
    QHash<quint32, int> coverage(int offset) const
    {
        QHash<quint32, int> result;
        const int format = u16(offset);
        if (format == 1) {
            const int count = u16(offset + 2);
            for (int i = 0; i < count; ++i)
                result.insert(quint32(u16(offset + 4 + 2 * i)), i);
        } else if (format == 2) {
            const int ranges = u16(offset + 2);
            for (int r = 0; r < ranges; ++r) {
                const int at = offset + 4 + 6 * r;
                const int first = u16(at), last = u16(at + 2), startIndex = u16(at + 4);
                for (int g = first; g <= last; ++g)
                    result.insert(quint32(g), startIndex + g - first);
            }
        }
        return result;
    }

private:
    const QByteArray &m_d;
};

}  // namespace

std::shared_ptr<const MathFont> MathFont::forTextFamily(const QString &family)
{
    // Each font is read once and shared (layout happens on the main thread, but a
    // mutex keeps this safe anyway).
    static QMutex mutex;
    static QHash<QString, std::shared_ptr<const MathFont>> loaded;
    QString file = "latinmodern-math.otf";
    if (family.contains("Termes", Qt::CaseInsensitive) || family.contains("Times", Qt::CaseInsensitive))
        file = "texgyretermes-math.otf";
    else if (family.contains("Pagella", Qt::CaseInsensitive) || family.contains("Palatino", Qt::CaseInsensitive))
        file = "texgyrepagella-math.otf";
    QMutexLocker lock(&mutex);
    std::shared_ptr<const MathFont> &font = loaded[file];
    if (!font) {
        QFile f(":/fonts/" + file);
        // A font compiled into TX always opens; (void) says we mean to ignore the result,
        // as in C, which Qt 6.10 and later flag with [[nodiscard]].
        (void)f.open(QIODevice::ReadOnly);
        font = std::make_shared<const MathFont>(f.readAll());
    }
    return font;
}

MathFont::MathFont(const QByteArray &data)
{
    // First at any size, to learn the units per em; then at that many pixels, so every
    // length Qt reports is in design units (as FontShaper does).
    QRawFont probe(data, 1000, QFont::PreferNoHinting);
    if (!probe.isValid())
        return;
    m_unitsPerEm = std::max(16, int(std::lround(probe.unitsPerEm())));
    m_raw = QRawFont(data, m_unitsPerEm, QFont::PreferNoHinting);
    const QByteArray math = m_raw.fontTable("MATH");
    if (math.isEmpty())
        return;
    readTable(math);
    m_valid = true;
}

void MathFont::readTable(const QByteArray &math)
{
    const Table t(math);
    const int constants = t.u16(4), glyphInfo = t.u16(6), variants = t.u16(8);

    // MathConstants: four 16-bit numbers, then MathValueRecords (a value and a device
    // table's offset, 4 bytes each) in the order of the specification.
    int at = constants;
    m_c.scriptPercentScaleDown = t.s16(at);
    m_c.scriptScriptPercentScaleDown = t.s16(at + 2);
    m_c.displayOperatorMinHeight = t.u16(at + 6);
    at += 8;
    auto next = [&]() {
        const int v = t.s16(at);
        at += 4;
        return v;
    };
    next();                                              // mathLeading
    m_c.axisHeight = next();
    m_c.accentBaseHeight = next();
    next();                                              // flattenedAccentBaseHeight
    m_c.subscriptShiftDown = next();
    m_c.subscriptTopMax = next();
    m_c.subscriptBaselineDropMin = next();
    m_c.superscriptShiftUp = next();
    m_c.superscriptShiftUpCramped = next();
    m_c.superscriptBottomMin = next();
    m_c.superscriptBaselineDropMax = next();
    m_c.subSuperscriptGapMin = next();
    m_c.superscriptBottomMaxWithSubscript = next();
    m_c.spaceAfterScript = next();
    m_c.upperLimitGapMin = next();
    m_c.upperLimitBaselineRiseMin = next();
    m_c.lowerLimitGapMin = next();
    m_c.lowerLimitBaselineDropMin = next();
    for (int i = 0; i < 10; ++i)                         // stack and stretch-stack values
        next();
    m_c.fractionNumeratorShiftUp = next();
    m_c.fractionNumeratorDisplayStyleShiftUp = next();
    m_c.fractionDenominatorShiftDown = next();
    m_c.fractionDenominatorDisplayStyleShiftDown = next();
    m_c.fractionNumeratorGapMin = next();
    m_c.fractionNumDisplayStyleGapMin = next();
    m_c.fractionRuleThickness = next();
    m_c.fractionDenominatorGapMin = next();
    m_c.fractionDenomDisplayStyleGapMin = next();
    for (int i = 0; i < 8; ++i)                          // skewed fractions, overbar, underbar
        next();
    m_c.radicalVerticalGap = next();
    m_c.radicalDisplayStyleVerticalGap = next();
    m_c.radicalRuleThickness = next();
    m_c.radicalExtraAscender = next();
    m_c.radicalKernBeforeDegree = next();
    m_c.radicalKernAfterDegree = next();
    m_c.radicalDegreeBottomRaisePercent = t.s16(at);

    // MathGlyphInfo: the italic corrections.
    if (glyphInfo > 0) {
        const int italics = glyphInfo + t.u16(glyphInfo);
        if (italics > glyphInfo) {
            const QHash<quint32, int> covered = t.coverage(italics + t.u16(italics));
            const int count = t.u16(italics + 2);
            for (auto it = covered.cbegin(); it != covered.cend(); ++it)
                if (it.value() < count)
                    m_italics.insert(it.key(), t.s16(italics + 4 + 4 * it.value()));
        }
        // The top accent attachments: the same shape of table.
        const int accents = glyphInfo + t.u16(glyphInfo + 2);
        if (accents > glyphInfo) {
            const QHash<quint32, int> covered = t.coverage(accents + t.u16(accents));
            const int count = t.u16(accents + 2);
            for (auto it = covered.cbegin(); it != covered.cend(); ++it)
                if (it.value() < count)
                    m_topAccents.insert(it.key(), t.s16(accents + 4 + 4 * it.value()));
        }
    }

    // MathVariants: the larger sizes and the assemblies of the glyphs that grow upward.
    if (variants > 0) {
        m_minConnectorOverlap = t.u16(variants);
        const QHash<quint32, int> covered = t.coverage(variants + t.u16(variants + 2));
        const int count = t.u16(variants + 6);
        for (auto it = covered.cbegin(); it != covered.cend(); ++it) {
            if (it.value() >= count)
                continue;
            const int construction = variants + t.u16(variants + 10 + 2 * it.value());
            const int assembly = t.u16(construction);
            const int variantCount = t.u16(construction + 2);
            QList<Variant> list;
            for (int v = 0; v < variantCount; ++v)
                list.append({quint32(t.u16(construction + 4 + 4 * v)), t.u16(construction + 6 + 4 * v)});
            m_vertical.insert(it.key(), list);
            if (assembly > 0) {
                const int a = construction + assembly;
                const int parts = t.u16(a + 4);
                QList<Part> pieces;
                for (int p = 0; p < parts; ++p) {
                    const int r = a + 6 + 10 * p;
                    pieces.append({quint32(t.u16(r)), t.u16(r + 2), t.u16(r + 4), t.u16(r + 6),
                                   (t.u16(r + 8) & 1) != 0});
                }
                m_assemblies.insert(it.key(), pieces);
            }
        }
    }
}

quint32 MathFont::glyph(char32_t c) const
{
    const QList<quint32> glyphs = m_raw.glyphIndexesForString(QString::fromUcs4(&c, 1));
    return glyphs.isEmpty() ? 0 : glyphs.first();
}

int MathFont::advance(quint32 glyph) const
{
    const QList<QPointF> a = m_raw.advancesForGlyphIndexes(QList<quint32>{glyph});
    return a.isEmpty() ? 0 : int(std::lround(a.first().x()));
}

MathFont::Ink MathFont::ink(quint32 glyph) const
{
    if (auto it = m_inks.constFind(glyph); it != m_inks.constEnd())
        return it.value();
    const QRectF r = m_raw.boundingRect(glyph);     // y grows downward, as on screen
    Ink ink;
    if (!r.isEmpty()) {
        ink.left = int(std::lround(r.left()));
        ink.right = int(std::lround(r.right()));
        ink.top = int(std::lround(-r.top()));
        ink.bottom = int(std::lround(-r.bottom()));
    }
    m_inks.insert(glyph, ink);
    return ink;
}

int MathFont::italicCorrection(quint32 glyph) const
{
    return m_italics.value(glyph, 0);
}

std::optional<int> MathFont::topAccent(quint32 glyph) const
{
    if (auto it = m_topAccents.constFind(glyph); it != m_topAccents.constEnd())
        return it.value();
    return std::nullopt;
}

QList<MathFont::Variant> MathFont::verticalVariants(quint32 glyph) const
{
    return m_vertical.value(glyph);
}

QList<MathFont::Part> MathFont::verticalAssembly(quint32 glyph) const
{
    return m_assemblies.value(glyph);
}
