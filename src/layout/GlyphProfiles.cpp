#include "layout/GlyphProfiles.h"

#include <QPainterPath>
#include <QPolygonF>

#include <algorithm>
#include <cmath>
#include <limits>

GlyphProfiles::GlyphProfiles(const QRawFont &font)
    : m_font(font)
{
    m_band = std::max(1.0, font.unitsPerEm() / 250.0);
}

quint32 GlyphProfiles::glyphFor(QChar c) const
{
    const QList<quint32> glyphs = m_font.glyphIndexesForString(QString(c));
    return glyphs.isEmpty() ? 0 : glyphs.first();
}

const GlyphProfiles::Profile &GlyphProfiles::profile(quint32 glyph) const
{
    if (auto it = m_profiles.constFind(glyph); it != m_profiles.constEnd())
        return it.value();

    Profile p;
    const QList<QPointF> advances = m_font.advancesForGlyphIndexes(QList<quint32>{glyph});
    p.advance = advances.isEmpty() ? 0 : advances.first().x();

    // The outline as polygons: Qt flattens the Bézier curves into short straight
    // edges. Qt's y grows downward, so heights above the baseline are negated.
    const QList<QPolygonF> polygons = m_font.pathForGlyph(glyph).toSubpathPolygons();
    double top = -std::numeric_limits<double>::infinity(), bottom = -top;
    for (const QPolygonF &polygon : polygons)
        for (const QPointF &point : polygon) {
            top = std::max(top, -point.y());
            bottom = std::min(bottom, -point.y());
        }
    if (bottom > top)                      // no ink at all (a space)
        return m_profiles.insert(glyph, p).value();

    p.first = int(std::floor(bottom / m_band));
    const int count = int(std::floor(top / m_band)) - p.first + 1;
    p.left.fill(std::numeric_limits<double>::infinity(), count);
    p.right.fill(-std::numeric_limits<double>::infinity(), count);

    // Each edge widens the bands it passes through. The part of the edge inside a band
    // is clipped exactly, so the profile never misses ink between two sample lines.
    for (const QPolygonF &polygon : polygons) {
        for (qsizetype i = 0; i + 1 < polygon.size(); ++i) {
            const double x0 = polygon[i].x(), y0 = -polygon[i].y();
            const double x1 = polygon[i + 1].x(), y1 = -polygon[i + 1].y();
            const double low = std::min(y0, y1), high = std::max(y0, y1);
            const int kLow = std::max(0, int(std::floor(low / m_band)) - p.first);
            const int kHigh = std::min(count - 1, int(std::floor(high / m_band)) - p.first);
            for (int k = kLow; k <= kHigh; ++k) {
                const double bandLow = (p.first + k) * m_band, bandHigh = bandLow + m_band;
                // Where the edge enters and leaves the band.
                double xa = x0, xb = x1;
                if (high > low) {
                    const double ya = std::max(low, bandLow), yb = std::min(high, bandHigh);
                    xa = x0 + (x1 - x0) * (ya - y0) / (y1 - y0);
                    xb = x0 + (x1 - x0) * (yb - y0) / (y1 - y0);
                }
                p.left[k] = std::min({p.left[k], xa, xb});
                p.right[k] = std::max({p.right[k], xa, xb});
            }
        }
    }
    return m_profiles.insert(glyph, p).value();
}

std::optional<double> GlyphProfiles::glyphGap(quint32 left, quint32 right) const
{
    const quint64 key = (quint64(left) << 32) | right;
    if (auto it = m_gaps.constFind(key); it != m_gaps.constEnd())
        return it.value();

    const Profile &a = profile(left);
    const Profile &b = profile(right);
    std::optional<double> result;
    // The bands both glyphs reach, by height.
    const int from = std::max(a.first, b.first);
    const int to = std::min(a.first + int(a.left.size()), b.first + int(b.left.size()));
    for (int band = from; band < to; ++band) {
        const int ka = band - a.first, kb = band - b.first;
        if (a.left[ka] > a.right[ka] || b.left[kb] > b.right[kb])
            continue;                      // one of them has no ink at this height
        const double g = a.advance + b.left[kb] - a.right[ka];
        if (!result || g < *result)
            result = g;
    }
    m_gaps.insert(key, result);
    return result;
}

std::optional<double> GlyphProfiles::gap(QChar left, QChar right) const
{
    return glyphGap(glyphFor(left), glyphFor(right));
}

std::optional<double> GlyphProfiles::gapBetween(const Side &left, const Side &right)
{
    if (!left.profiles || !right.profiles)
        return std::nullopt;
    const Profile &a = left.profiles->profile(left.glyph);
    const Profile &b = right.profiles->profile(right.glyph);
    const double bandA = left.profiles->m_band * left.scale;     // band heights in sp
    const double bandB = right.profiles->m_band * right.scale;
    std::optional<double> result;
    for (int ka = 0; ka < int(a.left.size()); ++ka) {
        if (a.left[ka] > a.right[ka])
            continue;
        // This band of the left glyph, in sp above the common baseline.
        const double low = (a.first + ka) * bandA + left.raise, high = low + bandA;
        const double inkA = left.origin + a.right[ka] * left.scale;
        // The right glyph's bands at those heights.
        const int kLow = std::max(0, int(std::floor((low - right.raise) / bandB)) - b.first);
        const int kHigh = std::min(int(b.left.size()) - 1, int(std::floor((high - right.raise) / bandB)) - b.first);
        for (int kb = kLow; kb <= kHigh; ++kb) {
            if (b.left[kb] > b.right[kb])
                continue;
            const double g = right.origin + b.left[kb] * right.scale - inkA;
            if (!result || g < *result)
                result = g;
        }
    }
    return result;
}
