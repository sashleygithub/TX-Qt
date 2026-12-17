// View > Show Invisibles (F1): marks for what TeX sees but doesn't print, in red over
// the page (never printed): ties (~), control spaces, tabs, fills, line breaks and
// paragraph ends (¶); thin braces around characters with settings of their own, as a
// TeX user would group them ({\bf like this}); brackets around horizontal spaces;
// index markers as red flags, with their entries listed under the column (as LaTeX's
// showidx package lists them); page and column breaks, vertical fills and vertical
// spaces. A brace selects its characters and opens their settings; an index entry
// opens to be changed. (drawInvisibles and drawBraces in PageCanvasView.swift.)

#include "ui/PageCanvas.h"

#include "ui/HyphenationDialog.h"
#include "ui/IndexEntryDialog.h"
#include "engine/Hyphenator.h"
#include "model/TextEditor.h"
#include "ui/Document.h"

#include <QApplication>
#include <QPainter>

#include "engine/Units.h"

namespace {

const QColor kRed(230, 0, 0);

double spToBp(Scaled sp)                 // TeX's points to big points (the screen's)
{
    return double(sp) / kSpPerPoint * 7200.0 / 7227.0;
}
const QColor kBlue(0, 122, 255);

// A mark in the interface's font, `size` pixels tall, its middle at `center`.
void drawMark(QPainter &p, const QString &mark, double size, const QPointF &center)
{
    QFont font = p.font();
    font.setPixelSize(std::max(4, int(std::lround(size))));
    p.setFont(font);
    const QRectF ink = QFontMetricsF(font).tightBoundingRect(mark);   // the ink, from the origin
    p.drawText(QPointF(center.x() - ink.center().x(), center.y() - ink.center().y()), mark);
}

// A label across a line, with a line to either side of it: "--- Page Break ---".
void drawRuleWithLabel(QPainter &p, const QString &label, double x0, double x1, double y, const QColor &color,
                       bool dashed)
{
    QFont font = p.font();
    font.setPixelSize(11);
    p.setFont(font);
    const QFontMetricsF metrics(font);
    const double w = metrics.horizontalAdvance(label), mid = (x0 + x1) / 2;
    QPen pen(color, 1);
    if (dashed)
        pen.setDashPattern({3, 2});
    p.setPen(pen);
    p.drawLine(QPointF(x0, y), QPointF(mid - w / 2 - 4, y));
    p.drawLine(QPointF(mid + w / 2 + 4, y), QPointF(x1, y));
    p.drawText(QPointF(mid - w / 2, y + metrics.capHeight() / 2), label);
}

}  // namespace

void PageCanvas::setShowInvisibles(bool show)
{
    m_showInvisibles = show;
    update();
}

// Where text position `position` is on the screen: x, and its line's baseline.
QPointF PageCanvas::screenPoint(int position) const
{
    const QList<Typesetter::PlacedLine> &lines = m_typesetter.lines();
    if (lines.isEmpty())
        return {};
    const Typesetter::PlacedLine &l = lines[lineOf(position)];
    const QRectF page = pageRect(l.page);
    const double k = scale();
    return QPointF(page.left() + spToBp(l.left + xOf(position - l.paragraphStart, l)) * k,
                   page.top() + spToBp(l.baseline()) * k);
}

void PageCanvas::drawInvisibles(QPainter &p, double k)
{
    m_braceHits.clear();
    m_indexHits.clear();
    m_hyphenHits.clear();
    m_spaceHits.clear();
    m_vboxEnds.clear();
    m_hboxEnds.clear();
    if (!m_showInvisibles)
        return;
    p.save();
    const QList<Typesetter::PlacedLine> &lines = m_typesetter.lines();

    // The marks in the lines.
    for (const Typesetter::PlacedLine &placed : lines) {
        const QRectF page = pageRect(placed.page);
        const double em = spToBp(placed.builder->quad()) * k;
        const double baseline = page.top() + spToBp(placed.baseline()) * k;
        const double middle = baseline - spToBp(placed.builder->shaper().xHeight()) * k / 2;
        auto x = [&](Scaled sp) { return page.left() + spToBp(placed.left + sp) * k; };
        p.setPen(kRed);
        for (const LineItem &item : placed.line.items) {
            const QPointF center(x(item.x + item.width / 2), middle);
            switch (item.kind) {
            case LineItem::Kind::Tie:
                drawMark(p, "~", em * 0.6, center);
                break;
            case LineItem::Kind::ControlSpace:
                drawMark(p, "@", em * 0.4, center);
                break;
            case LineItem::Kind::Tab:
                drawMark(p, QString(QChar(0x2192)), em * 0.6, center);    // an arrow
                break;
            case LineItem::Kind::Fill: {
                // A thin line across the room it takes, with a bar at each end: |-----|.
                const double x0 = x(item.x), x1 = x(item.x + item.width);
                const double thin = std::max(1.0, em * 0.04), bar = em * 0.25;
                p.fillRect(QRectF(x0, middle - thin / 2, std::max(thin, x1 - x0), thin), kRed);
                p.fillRect(QRectF(x0, middle - bar / 2, thin, bar), kRed);
                p.fillRect(QRectF(x1 - thin, middle - bar / 2, thin, bar), kRed);
                break;
            }
            case LineItem::Kind::Word: {
                // Imitation small capitals (the font has none of its own): a dotted red
                // line over the word.
                const LineBuilder &b = item.builder ? *item.builder : *placed.builder;
                if (b.imitatesSmallCaps()) {
                    const double y = baseline - spToBp(b.shaper().capHeight()) * k - em * 0.18;
                    const double dot = std::max(1.0, em * 0.06);
                    for (double d = x(item.x); d + dot <= x(item.x + item.width); d += dot * 2.5)
                        p.fillRect(QRectF(d, y, dot, dot), kRed);
                }
                break;
            }
            case LineItem::Kind::Newline:              // LaTeX's \\ : a return arrow after the line
                drawMark(p, QString(QChar(0x21B5)), em * 0.6, QPointF(x(item.x) + em * 0.35, middle));
                break;
            case LineItem::Kind::LineBreak:            // \linebreak: an arrow to a bar
                drawMark(p, QString(QChar(0x21E5)), em * 0.6, QPointF(x(item.x) + em * 0.35, middle));
                break;
            default:
                break;
            }
        }
        // A line that ends a paragraph (other than the last) ended with Return.
        if (placed.line.endsParagraph) {
            QFont font = p.font();
            font.setPixelSize(std::max(4, int(std::lround(em))));
            p.setFont(font);
            p.drawText(QPointF(x(placed.line.width) + em * 0.05, baseline), QString(QChar(0x00B6)));
        }
    }

    // A hyphen that hyphenation put at a line's end (with the guides): a click on it
    // opens Hyphenation for its word; under the pointer, a blue ring around it.
    if (guidesShown()) {
        for (const Typesetter::PlacedLine &placed : lines) {
            if (placed.line.items.isEmpty())
                continue;
            const LineItem &item = placed.line.items.last();
            if (item.kind != LineItem::Kind::Word || !item.text.endsWith('-') || item.length != item.text.size() - 1)
                continue;
            const LineBuilder &b = item.builder ? *item.builder : *placed.builder;
            const QRectF page = pageRect(placed.page);
            const double baseline = page.top() + spToBp(placed.baseline()) * k;
            const double x0 = page.left() + spToBp(placed.left + item.x + b.offset(item.text, item.length)) * k;
            const double x1 = page.left() + spToBp(placed.left + item.x + item.width) * k;
            const double size = spToBp(b.spec().size) * k;
            const QRectF rect(x0 - 1, baseline - size * 0.7, std::max(4.0, x1 - x0) + 2, size * 0.95);
            if (rect == m_hoveredHyphen) {
                p.setPen(QPen(QColor(0, 122, 255), 1.5));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(rect.adjusted(-1, -1, 1, 1), 2, 2);
            }
            m_hyphenHits.append({rect, placed.paragraphStart + item.start + item.length - 1});
        }
    }

    // The places where each word could be hyphenated: a small blue triangle just
    // under the baseline, pointing up at the place (a click opens the Hyphenation
    // dialog for the word).
    for (const Typesetter::PlacedLine &placed : lines) {
        const QRectF page = pageRect(placed.page);
        const double baseline = page.top() + spToBp(placed.baseline()) * k;
        for (const LineItem &item : placed.line.items) {
            if (item.kind != LineItem::Kind::Word || item.hyphens.isEmpty())
                continue;
            const LineBuilder &b = item.builder ? *item.builder : *placed.builder;
            for (const LineItem::Hyphen &h : item.hyphens) {
                const double x = page.left() + spToBp(placed.left + item.x + b.offset(item.text, h.offset)) * k;
                // Larger under the pointer.
                const double size = m_hoveredHyphen.contains(QPointF(x, baseline + 3)) ? 4.5 : 3;
                const QPolygonF mark({QPointF(x, baseline + 1), QPointF(x + size, baseline + 1 + 2 * size),
                                      QPointF(x - size, baseline + 1 + 2 * size)});
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(0, 122, 255));
                p.drawPolygon(mark);
                m_hyphenHits.append({QRectF(x - 5, baseline - 2, 10, 10), placed.paragraphStart + item.start + h.offset});
            }
        }
    }

    // Braces around each run of characters with the same settings of their own;
    // brackets around each horizontal space; a flag at each index marker.
    const CharStyles &styles = m_file.styles;
    QHash<int, QList<int>> columnNotes;      // page * 1000 + column: its index markers, in order
    QFont thin = font();
    int start = 0;
    for (int i = 1; i <= styles.size() && !lines.isEmpty(); ++i) {
        if (i < styles.size() && styles[i] == styles[start] && m_file.text[i] != '\n')
            continue;
        const CharStyle &style = styles[start];
        const bool run = style && !style->isEmpty() && m_file.text[start] != '\n';
        if (run) {
            const Typesetter::PlacedLine &l = lines[lineOf(start)];
            const LineBuilder *b = builderAt(start);
            const double size = spToBp(b ? b->spec().size : l.builder->spec().size) * k;
            thin.setPixelSize(std::max(5, int(std::lround(size * 0.9))));
            thin.setWeight(QFont::Light);
            p.setFont(thin);
            p.setPen(kRed);
            const QFontMetricsF metrics(thin);
            if (style->indexEntry) {
                for (int c = start; c < i; ++c) {
                    // A red flag: a pole from below the baseline to above the letters,
                    // with a pennant at the top, and the marker's number beside it.
                    const QPointF at = screenPoint(c);
                    const QRectF pole(at.x() - 0.75, at.y() - size * 0.95, 1.5, size * 1.25);
                    p.fillRect(pole, kRed);
                    QPolygonF flag({QPointF(at.x(), pole.top()), QPointF(at.x() + size * 0.4, pole.top() + size * 0.15),
                                    QPointF(at.x(), pole.top() + size * 0.3)});
                    p.setBrush(kRed);
                    p.setPen(Qt::NoPen);
                    p.drawPolygon(flag);
                    p.setPen(kRed);
                    const Typesetter::PlacedLine &line = lines[lineOf(c)];
                    QList<int> &list = columnNotes[line.page * 1000 + line.column];
                    list.append(c);
                    QFont bold = font();
                    bold.setBold(true);
                    bold.setPixelSize(std::max(9, int(size * 0.55)));
                    p.setFont(bold);
                    p.drawText(QPointF(at.x() + size * 0.42, pole.top() + size * 0.3), QString::number(list.size()));
                    m_indexHits.append({QRectF(at.x() - 2, pole.top(), size * 0.9, pole.height()), c});
                }
            } else if (style->boxWidth) {
                for (int c = start; c < i; ++c) {
                    const QPointF left = screenPoint(c), right = screenPoint(c + 1);
                    const double w = metrics.horizontalAdvance('[');
                    p.drawText(QPointF(left.x() - w, left.y()), "[");
                    p.drawText(QPointF(right.x(), right.y()), "]");
                    m_hboxEnds.append({QRectF(left.x() - w - 2, left.y() - metrics.ascent(), w + 4, metrics.height()),
                                       c, false});
                    m_hboxEnds.append({QRectF(right.x() - 2, right.y() - metrics.ascent(), w + 4, metrics.height()),
                                       c, true});
                }
            } else if (!style->footnote && !style->marginNote) {
                // "{" ends where the run begins; "}" starts where it ends. Under the
                // pointer, bold and a little larger.
                const QPointF open = screenPoint(start), close = screenPoint(i);
                const double w = metrics.horizontalAdvance('{');
                if (m_hoveredBrace == std::pair<int, int>(start, i)) {
                    QFont bold = thin;
                    bold.setWeight(QFont::Bold);
                    bold.setPixelSize(std::max(5, int(std::lround(size * 1.05))));
                    p.setFont(bold);
                    p.setPen(QColor(255, 0, 0));
                    const double wb = QFontMetricsF(bold).horizontalAdvance('{');
                    p.drawText(QPointF(open.x() - wb, open.y()), "{");
                    p.drawText(QPointF(close.x(), close.y()), "}");
                    p.setFont(thin);
                    p.setPen(kRed);
                } else {
                    p.drawText(QPointF(open.x() - w, open.y()), "{");
                    p.drawText(QPointF(close.x(), close.y()), "}");
                }
                m_braceHits.append({QRectF(open.x() - w, open.y() - metrics.ascent(), w, metrics.height()), start, i});
                m_braceHits.append({QRectF(close.x(), close.y() - metrics.ascent(), w, metrics.height()), start, i});
            }
        }
        start = i;
    }

    // The index entries of each column, numbered, in red under the column.
    for (auto it = columnNotes.cbegin(); it != columnNotes.cend(); ++it) {
        const int page = it.key() / 1000, column = it.key() % 1000;
        const QRectF paper = pageRect(page);
        const double left = paper.left() + spToBp(m_typesetter.margins(page).left + m_typesetter.columnOffset(column, page)) * k;
        const double width = spToBp(m_typesetter.columnWidth(page)) * k;
        double top = paper.top() + spToBp(m_typesetter.margins(page).top + m_typesetter.textHeight(page)) * k + 6;
        QFont small = font();
        small.setPixelSize(std::max(10, int(std::lround(spToBp(m_file.settings.fontSize) * k * 0.8))));
        p.setFont(small);
        p.setPen(kRed);
        for (int n = 0; n < it.value().size(); ++n) {
            const int c = it.value()[n];
            const QStringList entry = m_file.styles.value(c) ? m_file.styles[c]->indexEntry.value_or(QStringList())
                                                             : QStringList();
            const QString note = QString::number(n + 1) + "  "
                                 + (entry.isEmpty() ? QStringLiteral("?") : entry.join(QString(" › ")));
            const QRectF bounds = p.boundingRect(QRectF(left, top, width, 1000), Qt::TextWordWrap, note);
            p.drawText(bounds, Qt::TextWordWrap, note);
            m_indexHits.append({bounds, c});
            top = bounds.bottom() + 1;
        }
    }

    // Page and column breaks: a dashed blue line under the last line before each.
    for (int i = 1; i < lines.size(); ++i) {
        const Typesetter::PlacedLine &l = lines[i];
        if (!l.isFirstOfParagraph || l.paragraph >= m_file.paragraphs.size() || !m_file.paragraphs[l.paragraph]
            || !m_file.paragraphs[l.paragraph]->pageBreakBefore)
            continue;
        const Typesetter::PlacedLine &before = lines[i - 1];
        const PageBreak kind = *m_file.paragraphs[l.paragraph]->pageBreakBefore;
        const QString label = kind == PageBreak::Column     ? tr("Column Break")
                              : kind == PageBreak::FillPage ? tr("Page Break (page filled)")
                                                            : tr("Page Break");
        const QRectF page = pageRect(before.page);
        const double y = page.top() + (spToBp(before.baseline()) + spToBp(before.builder->spec().size) * 0.3 + 3) * k;
        drawRuleWithLabel(p, label, page.left() + spToBp(before.left) * k,
                          page.left() + spToBp(before.left + before.measure) * k, y, kBlue, true);
    }

    // Vertical fills and vertical spaces: a thin red line down the room they take, with
    // a bar at each end, and what it is.
    for (int i = 0; i < lines.size(); ++i) {
        const Typesetter::PlacedLine &l = lines[i];
        if (!l.isFirstOfParagraph || l.paragraph >= m_file.paragraphs.size() || !m_file.paragraphs[l.paragraph])
            continue;
        const ParagraphOverrides &o = *m_file.paragraphs[l.paragraph];
        const QRectF page = pageRect(l.page);
        const double x = page.left() + spToBp(l.left + l.measure / 2) * k;
        const double bottom = page.top() + spToBp(l.baseline() - l.lineSpacing) * k;
        double top = 0;
        QString label;
        if (o.vboxBefore && *o.vboxBefore > 0) {
            top = bottom - spToBp(*o.vboxBefore) * k;
            label = tr("Vertical Space %1pt").arg(Length::format(*o.vboxBefore, Unit::pt));
        } else if (o.vfillBefore == true) {
            top = page.top() + spToBp(l.top) * k;
            if (i > 0 && lines[i - 1].page == l.page && lines[i - 1].column == l.column)
                top = page.top() + spToBp(lines[i - 1].baseline() + lines[i - 1].line.depth) * k;
            label = tr("Vertical Fill");
        } else {
            continue;
        }
        if (bottom - top < 2)
            continue;
        if (o.vboxBefore && *o.vboxBefore > 0) {
            // Its ends, to drag; the line between them, to click for the dialog.
            m_vboxEnds.append({QRectF(x - 8, top - 4, 16, 8), l.paragraph, true});
            m_vboxEnds.append({QRectF(x - 8, bottom - 4, 16, 8), l.paragraph, false});
            m_spaceHits.append({QRectF(x - 6, top + 4, 12, bottom - top - 8), l.paragraphStart});
        }
        p.setPen(QPen(kRed, 1));
        p.drawLine(QPointF(x, top), QPointF(x, bottom));
        p.drawLine(QPointF(x - 5, top), QPointF(x + 5, top));
        p.drawLine(QPointF(x - 5, bottom), QPointF(x + 5, bottom));
        QFont small = font();
        small.setPixelSize(11);
        p.setFont(small);
        if (bottom - top > 16)
            p.drawText(QPointF(x + 6, (top + bottom) / 2 + 4), label);
    }
    p.restore();
}

// A click with the invisibles shown: on a brace, select its characters and open their
// settings; on an index marker or its entry, change or remove the entry. True if the
// click was taken.
bool PageCanvas::invisiblesClick(const QPointF &point)
{
    if (!m_showInvisibles)
        return false;
    for (const IndexHit &hit : std::as_const(m_indexHits)) {
        if (hit.rect.adjusted(-2, -1, 2, 1).contains(point)) {
            editIndexEntry(hit.character);
            return true;
        }
    }
    for (const IndexHit &hit : std::as_const(m_hyphenHits)) {
        if (hit.rect.contains(point)) {
            showHyphenation(hit.character);
            return true;
        }
    }
    if (startSpaceDrag(point))
        return true;
    for (const IndexHit &hit : std::as_const(m_spaceHits)) {
        if (hit.rect.contains(point)) {
            m_anchor = m_caret = hit.character;    // at the start of its paragraph
            update();
            insertVerticalSpace();
            return true;
        }
    }
    for (const BraceHit &hit : std::as_const(m_braceHits)) {
        if (hit.rect.adjusted(-2, 0, 2, 0).contains(point)) {
            m_anchor = hit.from;
            m_caret = hit.to;
            update();
            emit characterSettingsRequested();
            return true;
        }
    }
    return false;
}

// An end of a vertical space or a bracket of a horizontal space grabbed: dragging it
// changes the space's size (a click alone changes nothing), as in the Swift TX.
bool PageCanvas::startSpaceDrag(const QPointF &point)
{
    if (!m_document)
        return false;
    const TXFile &file = m_document->file();
    for (const EndHit &hit : std::as_const(m_vboxEnds)) {
        if (!hit.rect.contains(point) || hit.index >= file.paragraphs.size() || !file.paragraphs[hit.index]
            || !file.paragraphs[hit.index]->vboxBefore)
            continue;
        m_document->endTyping();       // the whole drag is one step for Undo
        m_spaceDrag = SpaceDrag{true, hit.index, hit.far, *file.paragraphs[hit.index]->vboxBefore, point};
        return true;
    }
    for (const EndHit &hit : std::as_const(m_hboxEnds)) {
        if (!hit.rect.contains(point) || hit.index >= file.styles.size() || !file.styles[hit.index]
            || !file.styles[hit.index]->boxWidth)
            continue;
        m_document->endTyping();
        m_spaceDrag = SpaceDrag{false, hit.index, hit.far, *file.styles[hit.index]->boxWidth, point};
        return true;
    }
    return false;
}

void PageCanvas::dragSpace(const QPointF &point, bool fine)
{
    if (!m_spaceDrag || !m_document)
        return;
    const SpaceDrag &drag = *m_spaceDrag;
    // How far the pointer moved the grabbed end outward, in big points: the top end
    // up, the bottom end down, the right bracket right, the left bracket left.
    double moved = drag.vertical ? drag.from.y() - point.y() : point.x() - drag.from.x();
    if (!drag.far)
        moved = -moved;
    Scaled size = drag.size + Length::toSp(moved / scale(), Unit::bp);
    if (!fine)
        size = Scaled(std::llround(size / 32768.0) * 32768);    // to the nearest half point
    size = std::max(size, kSpPerPoint);                           // 1pt at least
    TXFile changed = m_document->file();
    if (drag.vertical) {
        if (drag.index >= changed.paragraphs.size() || !changed.paragraphs[drag.index])
            return;
        changed.paragraphs[drag.index]->vboxBefore = size;
        m_dragLabel = tr("Height  %1 pt").arg(Length::format(size, Unit::pt));
    } else {
        if (drag.index >= changed.styles.size() || !changed.styles[drag.index])
            return;
        changed.styles[drag.index]->boxWidth = size;
        m_dragLabel = tr("Width  %1 pt").arg(Length::format(size, Unit::pt));
    }
    m_dragPoint = point;
    if (!(changed == m_document->file()))
        m_document->change(drag.vertical ? tr("Change Vertical Space") : tr("Change Horizontal Space"), changed, true);
    update();
}

bool PageCanvas::endSpaceDrag()
{
    if (!m_spaceDrag)
        return false;
    m_spaceDrag.reset();
    m_dragLabel.clear();
    if (m_document)
        m_document->endTyping();
    update();
    return true;
}

// Change an index entry, or remove its marker.
void PageCanvas::editIndexEntry(int c)
{
    if (!m_document || c < 0 || c >= m_file.styles.size() || !m_file.styles[c] || !m_file.styles[c]->indexEntry)
        return;
    IndexEntryDialog dialog(tr("Index Entry"), *m_file.styles[c]->indexEntry,
                            m_file.styles[c]->indexSortAs.value_or(QString()), true, window());
    const int result = dialog.exec();
    if (result == QDialog::Rejected)
        return;
    if (result == QDialog::Accepted && !dialog.entry().isEmpty()) {
        if (dialog.entry() == *m_file.styles[c]->indexEntry && dialog.sortAs() == m_file.styles[c]->indexSortAs)
            return;
        TXFile file = m_document->file();
        file.styles[c]->indexEntry = dialog.entry();
        file.styles[c]->indexSortAs = dialog.sortAs();
        m_document->change(tr("Change Index Entry"), file, false);
        return;
    }
    m_anchor = c;
    m_caret = c + 1;
    edit(tr("Remove Index Entry"), false, [](TextEditor &editor) { return editor.deleteSelection(); });
}

void PageCanvas::showHyphenation(int position)
{
    // The word around the place: the letters on either side of it.
    const QString &text = m_file.text;
    int at = position >= 0 ? position : std::min(m_caret, m_anchor);
    int from = std::clamp(at, 0, int(text.size())), to = from;
    while (from > 0 && text[from - 1].isLetter())
        --from;
    while (to < text.size() && text[to].isLetter())
        ++to;
    const QString word = text.mid(from, to - from);
    if (word.size() < 2) {
        QApplication::beep();
        return;
    }
    HyphenationDialog dialog(word, Hyphenator::shared(), window());
    if (dialog.exec() != QDialog::Accepted)
        return;
    // Every document's lines, broken again with the new exceptions.
    for (QWidget *widget : QApplication::allWidgets()) {
        // qobject_cast: a checked downcast, as -isKindOfClass: and a cast in Objective-C.
        if (PageCanvas *canvas = qobject_cast<PageCanvas *>(widget)) {
            canvas->layOut(canvas->m_file);
            canvas->update();
        }
    }
}
