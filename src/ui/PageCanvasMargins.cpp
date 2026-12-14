// Dragging the margin guides: more of the PageCanvas class (as an Objective-C category
// would be), from PageCanvasView.swift's "Dragging".

#include "ui/PageCanvas.h"

#include "engine/Units.h"

#include "ui/Document.h"

#include <QToolTip>
#include <QPainter>

#include <algorithm>
#include <cmath>

namespace {

const double kGrab = 5;            // how near the pointer must be to a guide, in pixels
const double kLeastText = 36;      // margins can't squeeze the text area below this (bp)

double bp(Scaled sp) { return Length::fromSp(sp, Unit::bp); }

// The step margins snap to while dragged, in the unit they are shown in.
double snapStep(Unit unit)
{
    switch (unit) {
    case Unit::in:  return 0.01;
    case Unit::pc: case Unit::cc: case Unit::cm: case Unit::em: case Unit::en: case Unit::ex: return 0.05;
    case Unit::sp:  return 1000;
    default:        return 0.5;    // pt, bp, dd, mm
    }
}

}  // namespace

QRectF PageCanvas::textAreaRect(int page) const
{
    const QRectF paper = pageRect(page);
    const double k = scale();
    const Margins m = m_typesetter.margins(page);
    return QRectF(paper.left() + bp(m.left) * k, paper.top() + bp(m.top) * k,
                  bp(m_typesetter.textWidth(page)) * k, bp(m_typesetter.textHeight(page)) * k);
}

// Which guide edges are under the point: one for a side, two near a corner.
QList<PageCanvas::Edge> PageCanvas::edgesAt(const QPointF &p, int *page) const
{
    if (!guidesShown())
        return {};
    for (int n = 0; n < m_typesetter.pageCount(); ++n) {
        const QRectF t = textAreaRect(n);
        if (t.width() <= 0 || t.height() <= 0)
            continue;
        const bool inX = p.x() >= t.left() - kGrab && p.x() <= t.right() + kGrab;
        const bool inY = p.y() >= t.top() - kGrab && p.y() <= t.bottom() + kGrab;
        QList<Edge> found;
        const double dLeft = std::abs(p.x() - t.left()), dRight = std::abs(p.x() - t.right());
        if (inY && std::min(dLeft, dRight) <= kGrab)
            found.append(dLeft <= dRight ? Edge::Left : Edge::Right);
        const double dTop = std::abs(p.y() - t.top()), dBottom = std::abs(p.y() - t.bottom());
        if (inX && std::min(dTop, dBottom) <= kGrab)
            found.append(dTop <= dBottom ? Edge::Top : Edge::Bottom);
        if (!found.isEmpty()) {
            *page = n;
            return found;
        }
    }
    return {};
}

void PageCanvas::updatePointer(const QPointF &point)
{
    Qt::CursorShape shape = Qt::IBeamCursor;
    QString label;
    std::pair<int, int> brace{-1, -1};
    int pageButton = -1;
    QRectF hyphen;
    // The letters of the word around a place in the text, for a label.
    auto wordAround = [this](int position) {
        const QString &text = m_file.text;
        int from = std::clamp(position, 0, int(text.size())), to = from;
        while (from > 0 && text[from - 1].isLetter())
            --from;
        while (to < text.size() && text[to].isLetter())
            ++to;
        return text.mid(from, to - from);
    };

    int page = 0;
    const QList<Edge> edges = edgesAt(point, &page);
    if (edges.size() == 2)
        shape = Qt::CrossCursor;
    else if (edges.size() == 1)
        shape = edges[0] == Edge::Left || edges[0] == Edge::Right ? Qt::SizeHorCursor : Qt::SizeVerCursor;
    // Over an overfull mark: how much the line is too wide, in TeX's words.
    for (const auto &tip : std::as_const(m_overfullTips))
        if (tip.first.contains(point))
            label = tr("Overfull line: %1pt too wide").arg(Length::format(tip.second, Unit::pt));
    // A hyphen at a line's end, or a place a word may break: a click opens Hyphenation.
    for (const IndexHit &hit : std::as_const(m_hyphenHits)) {
        if (hit.rect.contains(point)) {
            hyphen = hit.rect;
            shape = Qt::PointingHandCursor;
            if (label.isEmpty())
                label = tr("Click to change how \u201C%1\u201D is hyphenated").arg(wordAround(hit.character));
            break;
        }
    }
    if (m_showInvisibles && hyphen.isEmpty()) {
        bool found = false;
        auto over = [&](Qt::CursorShape s, const QString &text) {
            shape = s;
            if (label.isEmpty())
                label = text;
            found = true;
        };
        for (const IndexHit &hit : std::as_const(m_indexHits))
            if (!found && hit.rect.adjusted(-2, -1, 2, 1).contains(point))
                over(Qt::PointingHandCursor, tr("Click to change the index entry"));
        for (const EndHit &hit : std::as_const(m_hboxEnds))
            if (!found && hit.rect.contains(point))
                over(Qt::SizeHorCursor, tr("Drag to change the width"));
        for (const EndHit &hit : std::as_const(m_vboxEnds))
            if (!found && hit.rect.contains(point))
                over(Qt::SizeVerCursor, tr("Drag to change the height"));
        for (const IndexHit &hit : std::as_const(m_spaceHits))
            if (!found && hit.rect.contains(point))
                over(Qt::PointingHandCursor, tr("Click to type the height"));
        for (const BraceHit &hit : std::as_const(m_braceHits)) {
            if (!found && hit.rect.adjusted(-2, 0, 2, 0).contains(point)) {
                brace = {hit.from, hit.to};
                over(Qt::PointingHandCursor, tr("Click for the settings of these characters"));
            }
        }
    }
    // The buttons: Page N, a paragraph's, and the selection's.
    for (int n = 0; n < m_typesetter.pageCount(); ++n) {
        if (pageButtonRect(n).adjusted(-2, -2, 2, 2).contains(point.toPoint())) {
            pageButton = n;
            shape = Qt::PointingHandCursor;
        }
    }
    for (const ParagraphButton &button : paragraphButtons())
        if (button.rect.adjusted(-3, -3, 3, 3).contains(point))
            shape = Qt::PointingHandCursor;
    if (characterButtonRect().adjusted(-3, -3, 3, 3).contains(point)) {
        shape = Qt::PointingHandCursor;
        if (label.isEmpty())
            label = tr("Click for the settings of these characters");
    }

    setCursor(shape);
    if (brace != m_hoveredBrace || pageButton != m_hoveredPage || hyphen != m_hoveredHyphen
        || label != m_hoverLabel || (!label.isEmpty() && point != m_hoverPoint)) {
        m_hoveredBrace = brace;
        m_hoveredPage = pageButton;
        m_hoveredHyphen = hyphen;
        m_hoverLabel = label;
        m_hoverPoint = point;
        update();
    }
}

// The pointer left the canvas: nothing is under it any more.
void PageCanvas::leaveEvent(QEvent *event)
{
    QWidget::leaveEvent(event);
    if (m_hoveredBrace.first >= 0 || m_hoveredPage >= 0 || !m_hoveredHyphen.isEmpty() || !m_hoverLabel.isEmpty()) {
        m_hoveredBrace = {-1, -1};
        m_hoveredPage = -1;
        m_hoveredHyphen = QRectF();
        m_hoverLabel.clear();
        update();
    }
}

bool PageCanvas::startMarginDrag(const QPointF &point, bool everyPage)
{
    if (!m_document)
        return false;
    int page = 0;
    const QList<Edge> edges = edgesAt(point, &page);
    if (edges.isEmpty())
        return false;
    m_dragEdges = edges;
    m_grabbedPage = page;
    m_dragPage = everyPage ? std::nullopt : std::optional<int>(page);
    m_document->endTyping();           // the whole drag is one step for Undo
    dragMargins(point, false);
    return true;
}

void PageCanvas::dragMargins(const QPointF &p, bool fine)
{
    const QRectF r = pageRect(m_grabbedPage);
    const double k = scale();
    const TXFile &file = m_document->file();
    DocumentSettings s = file.settings;
    const Unit unit = s.displayUnit();
    // The margins being changed: the page's own as it shows them (it gets them now if
    // it had none), or the document's.
    Margins m = m_dragPage ? m_typesetter.margins(*m_dragPage) : s.margins();
    // Every page, from a mirrored left page: the guides there show the document's
    // margins swapped, so its left guide is the document's right margin.
    const bool flip = !m_dragPage && s.mirrorMargins && m_grabbedPage % 2 == 1;
    if (flip)
        m = m.mirrored();
    const double width = bp(s.pageWidth), height = bp(s.pageHeight);

    QStringList parts;
    for (Edge edge : m_dragEdges) {
        // The pointer's distance from the paper's edge, in big points; the most the
        // margin may be; and a reference to the margin itself.
        double raw = 0, limit = 0;
        Scaled *margin = nullptr;      // a C pointer: which of m's four to set
        QString name;
        switch (edge) {
        case Edge::Left:   raw = (p.x() - r.left()) / k;   limit = width - bp(m.right) - kLeastText;   margin = &m.left;   name = tr("Left");   break;
        case Edge::Right:  raw = (r.right() - p.x()) / k;  limit = width - bp(m.left) - kLeastText;    margin = &m.right;  name = tr("Right");  break;
        case Edge::Top:    raw = (p.y() - r.top()) / k;    limit = height - bp(m.bottom) - kLeastText; margin = &m.top;    name = tr("Top");    break;
        case Edge::Bottom: raw = (r.bottom() - p.y()) / k; limit = height - bp(m.top) - kLeastText;    margin = &m.bottom; name = tr("Bottom"); break;
        }
        const Scaled most = std::max(0, Length::toSp(limit, Unit::bp));
        Scaled sp = std::clamp(Length::toSp(std::max(0.0, raw), Unit::bp), 0, most);
        if (!fine) {
            const double step = snapStep(unit);
            const double value = std::round(Length::fromSp(sp, unit) / step) * step;
            sp = std::clamp(Length::toSp(value, unit), 0, most);
        }
        *margin = sp;
        parts.append(QString("%1  %2 %3").arg(name, Length::format(sp, unit), Units::symbol(unit)));
    }
    if (m_dragPage) {
        // This page's own margins, in the list kept in page order.
        const int number = *m_dragPage + 1;
        erase_if(s.pageMargins, [number](const PageMargins &own) { return own.page == number; });
        s.pageMargins.append({number, m});
        std::sort(s.pageMargins.begin(), s.pageMargins.end(),
                  [](const PageMargins &a, const PageMargins &b) { return a.page < b.page; });
        parts.append(tr("(page %1 only)").arg(number));
    } else {
        const Margins documentMargins = flip ? m.mirrored() : m;
        // Pages with margins of their own take the dragged margin too, so it is the
        // same on every page; their other margins stay as they were.
        const Margins old = s.margins();
        for (PageMargins &own : s.pageMargins) {
            if (documentMargins.left != old.left) own.margins.left = documentMargins.left;
            if (documentMargins.right != old.right) own.margins.right = documentMargins.right;
            if (documentMargins.top != old.top) own.margins.top = documentMargins.top;
            if (documentMargins.bottom != old.bottom) own.margins.bottom = documentMargins.bottom;
        }
        s.marginLeft = documentMargins.left;
        s.marginRight = documentMargins.right;
        s.marginTop = documentMargins.top;
        s.marginBottom = documentMargins.bottom;
        parts.append(tr("(all pages)"));
    }
    m_dragLabel = parts.join("   ");
    m_dragPoint = p;
    TXFile changed = file;
    changed.settings = s;
    if (!(changed == file))
        m_document->change(tr("Change Margins"), changed, true);   // one Undo step for the drag
    update();
}

void PageCanvas::endMarginDrag()
{
    if (m_dragEdges.isEmpty())
        return;
    m_dragEdges.clear();
    m_dragLabel.clear();
    if (m_document) {
        m_document->endTyping();
        // The margins of every page: what new documents start with.
        if (!m_dragPage)
            m_document->file().settings.save();
    }
    update();
}

// The readout that follows the pointer while something is dragged, or else the label
// saying what a click or drag does where the pointer is: white on black.
void PageCanvas::drawDragLabel(QPainter &p)
{
    if (!m_dragLabel.isEmpty())
        drawLabel(p, m_dragLabel, m_dragPoint);
    else if (!m_hoverLabel.isEmpty())
        drawLabel(p, m_hoverLabel, m_hoverPoint);
}

void PageCanvas::drawLabel(QPainter &p, const QString &text, const QPointF &point)
{
    QFont f = font();
    f.setBold(true);
    p.setFont(f);
    const QFontMetrics metrics(f);
    QRectF box(point.x() + 14, point.y() + 14, metrics.horizontalAdvance(text) + 16, metrics.height() + 8);
    // Kept in the part of the canvas that can be seen.
    const QRect seen = visibleRegion().boundingRect();
    box.moveLeft(std::clamp(box.left(), seen.left() + 4.0, std::max(seen.left() + 4.0, seen.right() - box.width() - 4)));
    box.moveTop(std::clamp(box.top(), seen.top() + 4.0, std::max(seen.top() + 4.0, seen.bottom() - box.height() - 4)));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 215));
    p.drawRoundedRect(box, 5, 5);
    p.setPen(Qt::white);
    p.drawText(box, Qt::AlignCenter, text);
}
