#include "ui/PageCanvas.h"

#include <QLocale>
#include <QPainter>
#include <QPainterPath>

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
    // A new document gets A4 with 25 mm margins where the metric system is used, and
    // Letter with 1 inch margins elsewhere, as in the Swift TX.
    if (QLocale().measurementSystem() == QLocale::MetricSystem) {
        const double mm = 72.0 / 25.4;
        m_pageWidth = 210 * mm;
        m_pageHeight = 297 * mm;
        m_marginTop = m_marginBottom = m_marginLeft = m_marginRight = 25 * mm;
    } else {
        m_pageWidth = 8.5 * 72;
        m_pageHeight = 11 * 72;
        m_marginTop = m_marginBottom = m_marginLeft = m_marginRight = 72;
    }
    m_builder = std::make_shared<LineBuilder>(FontSpec());   // TeX Gyre Termes, 10pt
}

void PageCanvas::appendParagraphs(const QStringList &paragraphs)
{
    if (!m_text.isEmpty())
        m_text += '\n';
    m_text += paragraphs.join('\n');
    layOutText();
    update();
}

namespace {

// sp to big points (the page's unit here): 72.27 TeX points are 72 big points.
double spToBp(Scaled sp)
{
    return double(sp) / kSpPerPoint * 7200.0 / 7227.0;
}

Scaled bpToSp(double bp)
{
    return Scaled(std::llround(bp * kSpPerPoint * 7227.0 / 7200.0));
}

}  // namespace

void PageCanvas::layOutText()
{
    // Each paragraph broken into lines as TeX would, justified, one line spacing apart
    // and \parskip between paragraphs. (Only what fits on the first page is drawn.)
    m_lines.clear();
    const Scaled hsize = bpToSp(m_pageWidth - m_marginLeft - m_marginRight);
    LineBuilder::BreakOptions options;
    options.alignment = Alignment::Justified;
    Scaled baseline = 0;
    bool first = true;
    for (const QString &paragraph : m_text.split('\n')) {
        if (!first)
            baseline += m_paragraphSpacing;
        first = false;
        for (const BuiltLine &line : m_builder->breakLines(paragraph, hsize, options)) {
            baseline += m_lineSpacing;
            m_lines.append({line, baseline});
        }
    }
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

void PageCanvas::setViewSize(ViewSize size)
{
    m_viewSize = size;
    updateMinimumSize();
    update();                   // ask for a repaint (setNeedsDisplay: in Cocoa)
}

void PageCanvas::setShowMarginGuides(bool show)
{
    m_showMarginGuides = show;
    update();
}

double PageCanvas::scale() const
{
    // Actual Size: a point on the page is a point on the screen. Qt's "logical DPI" is
    // 72 on the Mac and usually 96 on Linux and Windows, so this is 1 on the Mac.
    const double actual = logicalDpiX() / 72.0;
    const double fitWidth = (width() - 2 * kGap) / m_pageWidth;
    const double fitHeight = (height() - 2 * kGap) / m_pageHeight;

    switch (m_viewSize) {
    case ViewSize::FitPage:    return std::max(0.05, std::min(fitWidth, fitHeight));
    case ViewSize::FitWidth:   return std::max(0.05, fitWidth);
    case ViewSize::ActualSize: return actual;
    }
    return actual;    // not reached; keeps compilers that can't see that quiet
}

QRectF PageCanvas::pageRect() const
{
    const double k = scale();
    const double w = m_pageWidth * k, h = m_pageHeight * k;
    // Centered across; at the top (below the gap) when the page is taller than the window.
    const double x = std::max(kGap, (width() - w) / 2);
    const double y = std::max(kGap, (height() - h) / 2);
    return QRectF(x, y, w, h);
}

void PageCanvas::updateMinimumSize()
{
    // The scroll area makes the canvas at least as big as the window, and bigger when
    // the minimum size says so; then the scroll bars appear.
    const double k = scale();
    switch (m_viewSize) {
    case ViewSize::FitPage:
        setMinimumSize(0, 0);
        break;
    case ViewSize::FitWidth:
        setMinimumSize(0, int(m_pageHeight * k + 2 * kGap));
        break;
    case ViewSize::ActualSize:
        setMinimumSize(int(m_pageWidth * k + 2 * kGap), int(m_pageHeight * k + 2 * kGap));
        break;
    }
}

void PageCanvas::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_viewSize == ViewSize::FitWidth)
        updateMinimumSize();     // the page's height follows the window's width
}

void PageCanvas::paintEvent(QPaintEvent *)
{
    QPainter p(this);            // drawing ends when `p` is destroyed, at the end of this function
    p.setRenderHint(QPainter::Antialiasing);

    // The gray around the page: middle gray in a light theme, darker in a dark one, as
    // in the Swift TX. The page stays white either way.
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    p.fillRect(rect(), dark ? QColor::fromRgbF(0.25, 0.25, 0.25) : QColor::fromRgbF(0.5, 0.5, 0.5));

    const QRectF page = pageRect();

    // A soft shadow: a few widening, fading rectangles under the page.
    for (int i = 1; i <= 8; ++i) {
        QPainterPath shadow;
        shadow.addRoundedRect(page.adjusted(-i, -i + 2, i, i + 2), i, i);
        p.fillPath(shadow, QColor(0, 0, 0, 10));
    }
    p.fillRect(page, Qt::white);
    p.setPen(QPen(QColor(0, 0, 0, 51), 1));
    p.drawRect(page.adjusted(0.5, 0.5, -0.5, -0.5));

    // Margin guides: a thin blue rectangle around the text area.
    if (m_showMarginGuides) {
        const double k = scale();
        const QRectF text(page.left() + m_marginLeft * k, page.top() + m_marginTop * k,
                          page.width() - (m_marginLeft + m_marginRight) * k,
                          page.height() - (m_marginTop + m_marginBottom) * k);
        if (text.width() > 0 && text.height() > 0) {
            QColor blue(0, 122, 255);
            blue.setAlphaF(0.55);
            p.setPen(QPen(blue, 1));
            p.setBrush(Qt::NoBrush);
            p.drawRect(text.adjusted(0.5, 0.5, -0.5, -0.5));
        }
    }

    drawText(p, page, scale());
}

void PageCanvas::drawText(QPainter &p, const QRectF &page, double k) const
{
    // Each word is drawn with the font at its design size (units per em pixels, as it
    // was measured), shrunk by the painter to the size on screen. So the letters sit
    // exactly where TeX's arithmetic put them, at any zoom.
    const double textBottom = m_pageHeight - m_marginBottom;
    p.setPen(Qt::black);
    for (const PlacedLine &placed : m_lines) {
        const double baseline = m_marginTop + spToBp(placed.baseline);
        if (baseline > textBottom)
            break;                                     // the rest is for the next pages
        for (const LineItem &item : placed.line.items) {
            if (item.kind != LineItem::Kind::Word && item.kind != LineItem::Kind::Label)
                continue;
            const LineBuilder &builder = item.builder ? *item.builder : *m_builder;
            const FontShaper &shaper = builder.shaper();
            const double emBp = spToBp(builder.spec().size);
            p.save();
            p.translate(page.left() + (m_marginLeft + spToBp(item.x)) * k, page.top() + baseline * k);
            p.scale(emBp * k / shaper.unitsPerEm(), emBp * k / shaper.unitsPerEm());
            p.setFont(shaper.designFont());
            p.drawText(QPointF(0, 0), item.text);
            p.restore();
        }
    }
}
