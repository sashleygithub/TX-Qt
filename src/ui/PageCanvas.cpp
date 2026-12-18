#include "ui/PageCanvas.h"

#include <QGlyphRun>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>

#include <algorithm>   // std::min, std::max
#include <cmath>

namespace {
// C++ idiom: an unnamed namespace makes its contents private to this file, as
// `static` does in C. constexpr is a constant the compiler knows (like #define, but typed).
constexpr double kGap = 24;     // pixels of gray around the page
}

PageCanvas::PageCanvas(QWidget *parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);              // takes the keyboard when clicked
    setAttribute(Qt::WA_InputMethodEnabled);      // and the input method's text
    setCursor(Qt::IBeamCursor);
    setMouseTracking(true);                       // mouseMoveEvent without a button down, too
    // The insertion point blinks, as the Mac's does: on and off every half second.
    m_blink.setInterval(530);
    connect(&m_blink, &QTimer::timeout, this, [this] {
        m_caretOn = !m_caretOn;
        update(caretRect().toAlignedRect().adjusted(-2, -2, 2, 2));
    });
}

namespace {

// sp to big points (the page's unit here): 72.27 TeX points are 72 big points.
double spToBp(Scaled sp)
{
    return double(sp) / kSpPerPoint * 7200.0 / 7227.0;
}

}  // namespace

void PageCanvas::layOut(const TXFile &file)
{
    m_file = file;
    const DocumentSettings &s = file.settings;
    m_pageWidth = spToBp(s.pageWidth);
    m_pageHeight = spToBp(s.pageHeight);
    m_typesetter.setFile(file);
    updateMinimumSize();
    update();
    if (m_typesetter.substitutions() != m_shownSubstitutions) {
        m_shownSubstitutions = m_typesetter.substitutions();
        emit substitutionsChanged(m_shownSubstitutions);
    }
}

void PageCanvas::setShowOverfullMarks(bool show)
{
    m_showOverfull = show;
    update();
}

// TeX marks an overfull line with a black bar in the right margin (plain TeX's
// \overfullrule=5pt), so it can't go unnoticed. TX draws it in red beside the column's
// right edge, while the margin guides show; it is never printed.
void PageCanvas::drawOverfullMarks(QPainter &p, double k)
{
    m_overfullTips.clear();
    if (!m_showOverfull || !guidesShown())
        return;
    for (const Typesetter::PlacedLine &placed : m_typesetter.lines()) {
        // The paragraph's own \hfuzz, if it has one, else the document's.
        const ParagraphStyle own = m_file.paragraphs.value(placed.paragraph);
        const Scaled fuzz = own && own->hfuzz ? *own->hfuzz : m_file.settings.hfuzz;
        if (placed.line.overfullBy <= fuzz)
            continue;
        const QRectF page = pageRect(placed.page);
        const double baseline = page.top() + spToBp(placed.baseline()) * k;
        const double ascent = spToBp(placed.builder->shaper().capHeight()) * k;
        const double descent = spToBp(placed.builder->spec().size) * 0.22 * k;
        const double right = page.left() + spToBp(placed.left + placed.measure) * k;
        const QRectF mark(right + 3, baseline - ascent, 5 * k, ascent + descent);
        p.fillRect(mark, QColor(255, 0, 0));
        m_overfullTips.append({mark.adjusted(-4, -2, 4, 2), placed.line.overfullBy});   // a little easier to hit
    }
}

void PageCanvas::setBookNumbering(int chaptersBefore, const QString &contentsTitle)
{
    m_typesetter.setChaptersBefore(chaptersBefore);
    m_typesetter.setContentsTitle(contentsTitle);
    layOut(m_file);
}

QStringList PageCanvas::loremIpsum()
{
    return {
        "Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt ut labore et dolore magna aliqua. Ut enim ad minim veniam, quis nostrud exercitation ullamco laboris nisi ut aliquip ex ea commodo consequat. Duis aute irure dolor in reprehenderit in voluptate velit esse cillum dolore eu fugiat nulla pariatur. Excepteur sint occaecat cupidatat non proident, sunt in culpa qui officia deserunt mollit anim id est laborum.",
        "Curabitur pretium tincidunt lacus. Nulla gravida orci a odio. Nullam varius, turpis et commodo pharetra, est eros bibendum elit, nec luctus magna felis sollicitudin mauris. Integer in mauris eu nibh euismod gravida. Duis ac tellus et risus vulputate vehicula. Donec lobortis risus a elit. Etiam tempor. Ut ullamcorper, ligula eu tempor congue, eros est euismod turpis, id tincidunt sapien risus a quam. Maecenas fermentum consequat mi. Donec fermentum. Pellentesque malesuada nulla a mi.",
        "Duis sapien sem, aliquet nec, commodo eget, consequat quis, neque. Aliquam faucibus, elit ut dictum aliquet, felis nisl adipiscing sapien, sed malesuada diam lacus eget erat. Cras mollis scelerisque nunc. Nullam arcu. Aliquam consequat. Curabitur augue lorem, dapibus quis, laoreet et, pretium ac, nisi. Aenean magna nisl, mollis quis, molestie eu, feugiat in, orci. In hac habitasse platea dictumst.",
        "Fusce convallis, mauris imperdiet gravida bibendum, nisl turpis suscipit mauris, sed placerat ipsum urna sed risus. In convallis tellus a mauris. Curabitur non elit ut libero tristique sodales. Mauris a lacus. Donec mattis semper leo. In hac habitasse platea dictumst. Vivamus facilisis diam at odio. Mauris dictum, nisi eget consequat elementum, lacus ligula molestie metus, non feugiat orci magna ac sem. Donec turpis.",
    };
}

QStringList PageCanvas::gettysburgAddress()
{
    // The Bliss copy, the version on the Lincoln Memorial.
    return {
        "Four score and seven years ago our fathers brought forth on this continent, a new nation, conceived in Liberty, and dedicated to the proposition that all men are created equal.",
        "Now we are engaged in a great civil war, testing whether that nation, or any nation so conceived and so dedicated, can long endure. We are met on a great battle-field of that war. We have come to dedicate a portion of that field, as a final resting place for those who here gave their lives that that nation might live. It is altogether fitting and proper that we should do this.",
        "But, in a larger sense, we can not dedicate\u2014we can not consecrate\u2014we can not hallow\u2014this ground. The brave men, living and dead, who struggled here, have consecrated it, far above our poor power to add or detract. The world will little note, nor long remember what we say here, but it can never forget what they did here. It is for us the living, rather, to be dedicated here to the unfinished work which they who fought here have thus far so nobly advanced. It is rather for us to be here dedicated to the great task remaining before us\u2014that from these honored dead we take increased devotion to that cause for which they gave the last full measure of devotion\u2014that we here highly resolve that these dead shall not have died in vain\u2014that this nation, under God, shall have a new birth of freedom\u2014and that government of the people, by the people, for the people, shall not perish from the earth.",
    };
}

std::pair<int, double> PageCanvas::pageOffset(double y) const
{
    const double k = scale();
    const double stride = m_pageHeight * k + kGap;
    const int page = std::clamp(int(std::floor((y - kGap) / stride)), 0, m_typesetter.pageCount() - 1);
    const double down = (y - pageRect(page).top()) / (m_pageHeight * k);
    return {page, std::clamp(down, 0.0, 1.0)};
}

double PageCanvas::yAt(std::pair<int, double> place) const
{
    return pageRect(place.first).top() + place.second * m_pageHeight * scale();
}

PageCanvas::PagePoint PageCanvas::pagePoint(QPointF at) const
{
    PagePoint place;
    place.page = pageOffset(at.y()).first;
    const QRectF page = pageRect(place.page);
    place.across = (at.x() - page.left()) / page.width();
    place.down = (at.y() - page.top()) / page.height();
    return place;
}

QPointF PageCanvas::pointAt(const PagePoint &place) const
{
    const QRectF page = pageRect(place.page);
    return QPointF(page.left() + place.across * page.width(), page.top() + place.down * page.height());
}

void PageCanvas::setViewSize(ViewSize size)
{
    m_viewSize = size;
    updateMinimumSize();
    update();                   // ask for a repaint (setNeedsDisplay: in Cocoa)
    emit magnificationChanged();
}

void PageCanvas::setMagnification(double times)
{
    m_magnification = std::clamp(times, kLeastMagnification, kMostMagnification);
    if (m_viewSize == ViewSize::Magnified)
        setViewSize(ViewSize::Magnified);   // the new size, and a repaint
}

double PageCanvas::currentMagnification() const
{
    return scale() / (logicalDpiX() / 72.0);
}

void PageCanvas::setShowMarginGuides(bool show)
{
    m_showMarginGuides = show;
    update();
}

QSize PageCanvas::visibleSize() const
{
    // The part of the window the pages are seen in: the scroll area's viewport, the
    // canvas's parent (the canvas itself grows to hold every page).
    return parentWidget() ? parentWidget()->size() : size();
}

double PageCanvas::scale() const
{
    // Actual Size: a point on the page is a point on the screen. Qt's "logical DPI" is
    // 72 on the Mac and usually 96 on Linux and Windows, so this is 1 on the Mac.
    const double actual = logicalDpiX() / 72.0;
    const QSize visible = visibleSize();
    const double fitWidth = (visible.width() - 2 * kGap) / m_pageWidth;
    const double fitHeight = (visible.height() - 2 * kGap) / m_pageHeight;

    switch (m_viewSize) {
    case ViewSize::FitPage:    return std::max(0.05, std::min(fitWidth, fitHeight));
    case ViewSize::FitWidth:   return std::max(0.05, fitWidth);
    case ViewSize::ActualSize: return actual;
    case ViewSize::Magnified:  return actual * m_magnification;
    }
    return actual;    // not reached; keeps compilers that can't see that quiet
}

QRectF PageCanvas::pageRect(int page) const
{
    // The pages one below the other, centered across, kGap apart.
    const double k = scale();
    const double w = m_pageWidth * k, h = m_pageHeight * k;
    const double x = std::max(kGap, (width() - w) / 2);
    return QRectF(x, kGap + page * (h + kGap), w, h);
}

void PageCanvas::updateMinimumSize()
{
    // The scroll area makes the canvas at least as big as the window, and bigger when
    // the minimum size says so; then the scroll bars appear.
    const double k = scale();
    const int pages = m_typesetter.pageCount();
    const int height = int(kGap + pages * (m_pageHeight * k + kGap));
    // At a fixed size the page may be wider than the window: then it scrolls sideways too.
    const bool fixed = m_viewSize == ViewSize::ActualSize || m_viewSize == ViewSize::Magnified;
    const int width = fixed ? int(m_pageWidth * k + 2 * kGap) : 0;
    setMinimumSize(width, height);
}

void PageCanvas::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateMinimumSize();         // the pages' size follows the window's
    if (m_viewSize == ViewSize::FitPage || m_viewSize == ViewSize::FitWidth)
        emit magnificationChanged();
}

void PageCanvas::paintEvent(QPaintEvent *event)
{
    QPainter p(this);            // drawing ends when `p` is destroyed, at the end of this function
    p.setRenderHint(QPainter::Antialiasing);

    // The gray around the pages: middle gray in a light theme, darker in a dark one,
    // as in the Swift TX. The pages stay white either way.
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    p.fillRect(rect(), dark ? QColor::fromRgbF(0.25, 0.25, 0.25) : QColor::fromRgbF(0.5, 0.5, 0.5));

    const double k = scale();
    for (int n = 0; n < m_typesetter.pageCount(); ++n) {
        const QRectF page = pageRect(n);
        if (!page.adjusted(-10, -10, 10, 10).intersects(event->rect()))
            continue;            // scrolled out of sight: not drawn
        // A soft shadow: a few widening, fading rectangles under the page.
        for (int i = 1; i <= 8; ++i) {
            QPainterPath shadow;
            shadow.addRoundedRect(page.adjusted(-i, -i + 2, i, i + 2), i, i);
            p.fillPath(shadow, QColor(0, 0, 0, 10));
        }
        p.fillRect(page, Qt::white);
        p.setPen(QPen(QColor(0, 0, 0, 51), 1));
        p.drawRect(page.adjusted(0.5, 0.5, -0.5, -0.5));

        // Margin guides: a thin blue rectangle around the text area (each column's).
        if (guidesShown()) {
            QColor blue(0, 122, 255);
            blue.setAlphaF(0.55);
            p.setPen(QPen(blue, 1));
            p.setBrush(Qt::NoBrush);
            const Margins m = m_typesetter.margins(n);
            const Columns columns = m_typesetter.columns(n);
            for (int c = 0; c < columns.count; ++c) {
                const double left = spToBp(m.left + m_typesetter.columnOffset(c, n));
                const QRectF text(page.left() + left * k, page.top() + spToBp(m.top) * k,
                                  spToBp(m_typesetter.columnWidth(n)) * k, spToBp(m_typesetter.textHeight(n)) * k);
                if (text.width() > 0 && text.height() > 0)
                    p.drawRect(text.adjusted(0.5, 0.5, -0.5, -0.5));
            }
            drawPageButton(p, n);
        }
    }
    drawSelection(p, k);
    drawNoteMatch(p, k);
    drawText(p, k, event->rect());
    drawSpelling(p, k, event->rect());
    drawOverfullMarks(p, k);
    drawInvisibles(p, k);
    drawParagraphButtons(p);
    drawCharacterButton(p);
    drawCaret(p, k);
    drawTeXCommand(p);
    drawDragLabel(p);
}

// Each paragraph has a small round button in the left margin, level with the middle
// of its first line's lowercase letters, that opens the paragraph's own settings: an
// open gray circle, or a filled blue one when the paragraph has settings of its own.
// They are shown with the margin guides (F2 hides both, to see the page as it prints).
QList<PageCanvas::ParagraphButton> PageCanvas::paragraphButtons() const
{
    QList<ParagraphButton> buttons;
    if (!guidesShown())
        return buttons;
    const double k = scale();
    const double size = 9;
    for (const Typesetter::PlacedLine &line : m_typesetter.lines()) {
        if (!line.isFirstOfParagraph)
            continue;
        const QRectF page = pageRect(line.page);
        const double xHeight = spToBp(line.builder->shaper().xHeight()) * k;
        const QPointF center(page.left() + spToBp(line.left) * k - 14,
                             page.top() + spToBp(line.baseline()) * k - xHeight / 2);
        buttons.append({line.paragraph, QRectF(center.x() - size / 2, center.y() - size / 2, size, size)});
    }
    return buttons;
}

void PageCanvas::drawParagraphButtons(QPainter &p)
{
    for (const ParagraphButton &button : paragraphButtons()) {
        const bool hasOwn = button.paragraph < m_file.paragraphs.size()
                            && m_file.paragraphs[button.paragraph].has_value();
        const QRectF circle = button.rect.adjusted(0.5, 0.5, -0.5, -0.5);
        if (hasOwn) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 122, 255, 204));
        } else {
            p.setPen(QPen(QColor(120, 120, 120), 1));
            p.setBrush(Qt::NoBrush);
        }
        p.drawEllipse(circle);
    }
    p.setBrush(Qt::NoBrush);
}

QRectF PageCanvas::characterButtonRect() const
{
    if (!guidesShown() || !hasSelection() || m_typesetter.lines().isEmpty())
        return {};
    const Typesetter::PlacedLine &line = m_typesetter.lines()[lineOf(std::max(m_caret, m_anchor))];
    const double k = scale(), size = 9;
    const QRectF page = pageRect(line.page);
    const double xHeight = spToBp(line.builder->shaper().xHeight()) * k;
    // In the margin to the right of its line's column.
    const QPointF center(page.left() + spToBp(line.left + line.measure) * k + 22,
                         page.top() + spToBp(line.baseline()) * k - xHeight / 2);
    return QRectF(center.x() - size / 2, center.y() - size / 2, size, size);
}

void PageCanvas::drawCharacterButton(QPainter &p)
{
    const QRectF button = characterButtonRect();
    if (button.isEmpty())
        return;
    p.save();
    p.setPen(QPen(QColor(230, 0, 0, 217), 1.5));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(button.adjusted(0.5, 0.5, -0.5, -0.5));
    p.restore();
}

// Each page has a "Page N" button at its top right, shown with the margin guides,
// that opens the page's own settings: outlined, or filled blue when the page has
// margins or columns of its own.
QRect PageCanvas::pageButtonRect(int page) const
{
    if (!guidesShown() || page < 0 || page >= m_typesetter.pageCount())
        return {};
    const QFontMetrics metrics(font());
    const QString title = tr("Page %1").arg(page + 1);
    const int w = metrics.horizontalAdvance(title) + 14, h = metrics.height() + 4;
    const QRectF paper = pageRect(page);
    return QRect(int(paper.right()) - 8 - w, int(paper.top()) + 8, w, h);
}

void PageCanvas::drawPageButton(QPainter &p, int page)
{
    const QRect button = pageButtonRect(page);
    if (button.isEmpty())
        return;
    const int number = page + 1;
    bool hasOwn = false;
    for (const PageMargins &own : m_file.settings.pageMargins)
        hasOwn = hasOwn || own.page == number;
    for (const PageColumns &own : m_file.settings.pageColumns)
        hasOwn = hasOwn || own.page == number;
    const QRectF shape = QRectF(button).adjusted(0.5, 0.5, -0.5, -0.5);
    const bool hovered = page == m_hoveredPage;      // under the pointer: drawn darker
    p.save();                          // (save and restore the pen and brush, as CGContextSaveGState)
    if (hasOwn) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 122, 255, hovered ? 255 : 204));
        p.drawRoundedRect(shape, 4, 4);
        p.setPen(Qt::white);
    } else {
        p.setPen(QPen(hovered ? QColor(70, 70, 70) : QColor(120, 120, 120), hovered ? 1.5 : 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(shape, 4, 4);
        p.setPen(hovered ? QColor(30, 30, 30) : QColor(60, 60, 60));
    }
    p.setFont(font());
    p.drawText(button, Qt::AlignCenter, tr("Page %1").arg(number));
    p.restore();
}

QRect PageCanvas::paragraphButtonRect(int paragraph) const
{
    for (const ParagraphButton &button : paragraphButtons()) {
        if (button.paragraph == paragraph)
            return button.rect.toAlignedRect();
    }
    return {};
}

int PageCanvas::caretParagraph() const
{
    // The paragraphs before the insertion point end with "\n": count them.
    return int(QStringView(m_file.text).left(m_caret).count(u'\n'));
}

Scaled PageCanvas::measureOf(int paragraph) const
{
    for (const Typesetter::PlacedLine &line : m_typesetter.lines()) {
        if (line.paragraph == paragraph)
            return m_typesetter.columnWidth(line.page);
    }
    return m_typesetter.columnWidth(0);
}

void PageCanvas::drawText(QPainter &p, double k, const QRect &visible, int onlyPage)
{
    // Where page n is: in the window, or (printing one page) at the painter's origin.
    // A page other than `onlyPage` isn't drawn at all.
    auto rectOf = [&](int n) {
        return onlyPage < 0 ? pageRect(n) : QRectF(0, 0, m_pageWidth * k, m_pageHeight * k);
    };
    auto skipped = [&](int n) { return onlyPage >= 0 && n != onlyPage; };
    // Each word is drawn with the font at its design size (units per em pixels, as it
    // was measured), shrunk by the painter to the size on screen. So the letters sit
    // exactly where TeX's arithmetic put them, at any zoom.
    p.setPen(Qt::black);
    // A string in a font, starting at x on the baseline (in widget pixels).
    auto drawWithShaper = [&](const FontShaper &shaper, double x, double baseline, const QString &text) {
        const double emBp = spToBp(shaper.size());
        p.save();
        p.translate(x, baseline);
        p.scale(emBp * k / shaper.unitsPerEm(), emBp * k / shaper.unitsPerEm());
        // The glyphs where the shaper put them (with the collision guard's spacing),
        // rather than drawText, which would shape the text again without it.
        for (const QGlyphRun &run : shaper.glyphRuns(text))
            p.drawGlyphRun(QPointF(0, 0), run);
        p.restore();
    };
    // ... in a builder's font: imitation small capitals a run at a time, the smaller
    // capitals in their own font.
    auto drawString = [&](const LineBuilder &builder, double x, double baseline, const QString &text) {
        // Raised or lowered letters (\raise, \lower) sit off the baseline: up is
        // minus on the screen, where y grows downwards.
        baseline -= spToBp(builder.spec().raise) * k;
        const FontShaper *small = builder.smallCapsShaper();
        if (!small) {
            drawWithShaper(builder.shaper(), x, baseline, text);
            return;
        }
        for (const LineBuilder::CapsRun &run : builder.capsRuns(text)) {
            const FontShaper &shaper = run.small ? *small : builder.shaper();
            drawWithShaper(shaper, x, baseline, run.text);
            x += spToBp(shaper.width(run.text)) * k;
        }
    };
    // The text's lines, then the footnotes' and the marginal notes'.
    QList<const Typesetter::PlacedLine *> all;
    for (const Typesetter::PlacedLine &placed : m_typesetter.lines())
        all.append(&placed);
    for (const Typesetter::NoteLine &note : m_typesetter.footnoteLines())
        all.append(&note.line);
    for (const Typesetter::NoteLine &note : m_typesetter.marginLines())
        all.append(&note.line);
    for (const Typesetter::PlacedLine *line : std::as_const(all)) {
        const Typesetter::PlacedLine &placed = *line;
        if (skipped(placed.page))
            continue;
        const QRectF page = rectOf(placed.page);
        const double baseline = page.top() + spToBp(placed.baseline()) * k;
        const double lineHeight = spToBp(placed.lineSpacing) * k * 2;
        if (baseline + lineHeight < visible.top() || baseline - lineHeight > visible.bottom())
            continue;
        const QList<LineItem> &items = placed.line.items;
        for (int i = 0; i < items.size(); ++i) {
            const LineItem &item = items[i];
            // Underlining and strikethrough: under each word, and the space between two
            // words that both have it.
            auto decorations = [&](const LineItem &it) -> const LineBuilder * {
                const LineBuilder *b = it.builder ? it.builder.get() : placed.builder.get();
                // A word, or a horizontal space (an hbox one character long; a \kern
                // after a letter has none), underlined as a blank to write on.
                const bool drawn = it.kind == LineItem::Kind::Word || (it.kind == LineItem::Kind::HBox && it.length == 1);
                return drawn && (b->spec().underline || b->spec().strikethrough) ? b : nullptr;
            };
            const LineBuilder *decorated = decorations(item);
            if (!decorated && item.isSpace() && i > 0 && i + 1 < items.size()) {
                const LineBuilder *before = decorations(items[i - 1]), *after = decorations(items[i + 1]);
                if (before && after)
                    decorated = before;
            }
            if (decorated) {
                const QFontMetricsF metrics(decorated->shaper().designFont());     // in design units
                const double perUnit = spToBp(decorated->spec().size) * k / decorated->shaper().unitsPerEm();
                const double thickness = std::max(1.0, metrics.lineWidth() * perUnit);
                // A justified space is set wider or narrower: as far as the next item.
                const Scaled width = item.isSpace() ? items[i + 1].x - item.x : item.width;
                const double x0 = page.left() + spToBp(placed.left + item.x) * k, x1 = x0 + spToBp(width) * k;
                if (decorated->spec().underline)
                    p.fillRect(QRectF(x0, baseline + metrics.underlinePos() * perUnit, x1 - x0, thickness), Qt::black);
                if (decorated->spec().strikethrough)
                    p.fillRect(QRectF(x0, baseline - metrics.strikeOutPos() * perUnit, x1 - x0, thickness), Qt::black);
            }
            const LineBuilder &builder = item.builder ? *item.builder : *placed.builder;
            // A footnote mark: its number, raised (LaTeX's \textsuperscript), in the
            // box the line builder left for it.
            if (item.kind == LineItem::Kind::HBox && item.length == 1 && placed.paragraph >= 0) {
                const int number = m_typesetter.footnoteNumbers().value(placed.paragraphStart + item.start);
                if (number > 0) {
                    const Scaled size = builder.spec().size;
                    drawString(*m_typesetter.footnoteMarkBuilder(*placed.builder, size),
                               page.left() + spToBp(placed.left + item.x) * k, baseline - spToBp(size) * 0.41 * k,
                               QString::number(number));
                }
            }
            // Leaders: a period every 4.5mu (a quarter em), at the same places on every
            // line (as TeX's \leaders lines its boxes up from the left edge), so the
            // dots of a table of contents form columns.
            if (item.kind == LineItem::Kind::Leaders) {
                const Scaled step = builder.quad() * 18 / 40;              // \@dotsep: 4.5mu
                const Scaled x0 = placed.left + item.x, x1 = x0 + item.width;
                for (Scaled x = (x0 + step - 1) / step * step; x + step <= x1; x += step)
                    drawString(builder, page.left() + spToBp(x) * k, baseline, ".");
            }
            // A drop cap: its ink against the left edge, its baseline on a line below.
            if (item.kind == LineItem::Kind::DropCap && item.builder) {
                const Scaled inkLeft = item.builder->shaper().inkLeft(item.text);
                drawString(*item.builder, page.left() + spToBp(placed.left + item.x - inkLeft) * k,
                           baseline + spToBp(item.drop) * k, item.text);
                continue;
            }
            // A formula: its glyphs and rules (and on the screen, its empty slots).
            if (item.kind == LineItem::Kind::Math && item.math) {
                const int c = placed.paragraphStart + item.start;
                // Its empty slots show with the invisibles (F1), or while it is being edited.
                const bool editing = m_math && m_math->character == c && placed.paragraph >= 0;
                drawMathBox(p, *item.math, QPointF(page.left() + spToBp(placed.left + item.x) * k, baseline), k,
                            onlyPage < 0 && (m_showInvisibles || editing), editing);
                continue;
            }
            if (item.kind != LineItem::Kind::Word && item.kind != LineItem::Kind::Label)
                continue;
            drawString(builder, page.left() + spToBp(placed.left + item.x) * k, baseline, item.text);
        }
    }
    // Each footnote's number before its first line, raised, at the end of a 1.8em
    // indent (as LaTeX's \@makefntext puts it); and the rules above the footnotes.
    for (const Typesetter::NoteLine &foot : m_typesetter.footnoteLines()) {
        if (foot.number == 0)
            continue;
        const LineBuilder &b = *foot.line.builder;
        const LineBuilderPtr mark = m_typesetter.footnoteMarkBuilder(b, b.spec().size);
        const QString text = QString::number(foot.number);
        if (skipped(foot.line.page))
            continue;
        const QRectF page = rectOf(foot.line.page);
        const Scaled x = foot.line.left + b.quad() * 18 / 10 - mark->width(text);
        drawString(*mark, page.left() + spToBp(x) * k,
                   page.top() + (spToBp(foot.line.baseline()) - spToBp(b.spec().size) * 0.41) * k, text);
    }
    for (const Typesetter::Rule &rule : m_typesetter.footnoteRules()) {
        if (skipped(rule.page))
            continue;
        const QRectF page = rectOf(rule.page);
        p.fillRect(QRectF(page.left() + spToBp(rule.left) * k, page.top() + spToBp(rule.y) * k,
                          spToBp(rule.width) * k, std::max(0.4 * k, 0.5)), Qt::black);
    }
    // Headers and footers.
    for (int n = 0; n < m_typesetter.pageCount(); ++n) {
        if (skipped(n))
            continue;
        const QRectF page = rectOf(n);
        if (!page.intersects(visible))
            continue;
        for (const Typesetter::RunningPart &part : m_typesetter.headersAndFooters(n)) {
            // A mark with a logo in it: word by word, each in its own font (raised,
            // lowered, kerned or smaller), as the lines of the text are drawn.
            if (!part.items.isEmpty()) {
                for (const LineItem &item : part.items) {
                    if (item.kind != LineItem::Kind::Word && item.kind != LineItem::Kind::Label)
                        continue;
                    drawString(item.builder ? *item.builder : *part.builder,
                               page.left() + spToBp(part.x + item.x) * k, page.top() + spToBp(part.baseline) * k,
                               item.text);
                }
                continue;
            }
            const FontShaper &shaper = part.builder->shaper();
            const double emBp = spToBp(part.builder->spec().size);
            p.save();
            p.translate(page.left() + spToBp(part.x) * k, page.top() + spToBp(part.baseline) * k);
            p.scale(emBp * k / shaper.unitsPerEm(), emBp * k / shaper.unitsPerEm());
            for (const QGlyphRun &run : shaper.glyphRuns(part.text))
                p.drawGlyphRun(QPointF(0, 0), run);
            p.restore();
        }
    }
}
