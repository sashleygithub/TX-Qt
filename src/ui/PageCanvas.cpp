#include "ui/PageCanvas.h"

#include <QLocale>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>   // std::min, std::max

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
}
