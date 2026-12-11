// The gray work area with the page on it (PageCanvasView in the Swift TX). For now it
// draws the document's pages, one below the other, with their text and margin
// guides; editing comes in Phase 6.

#pragma once

#include "layout/Typesetter.h"

#include <QWidget>

class PageCanvas : public QWidget
{
    Q_OBJECT

public:
    // C++11 idiom: an `enum class` keeps its names inside it (ViewSize::FitPage), and
    // won't silently turn into an int, unlike a C enum.
    enum class ViewSize { FitPage, FitWidth, ActualSize };

    explicit PageCanvas(QWidget *parent = nullptr);

    ViewSize viewSize() const { return m_viewSize; }
    void setViewSize(ViewSize size);

    bool showMarginGuides() const { return m_showMarginGuides; }
    void setShowMarginGuides(bool show);

    // Shows a document: its page size and margins, and its text set in lines.
    void setFile(const TXFile &file);

    // Edit > Insert Lorem Ipsum (F12) and Insert Gettysburg Address (F11): real text
    // to try the spacing and hyphenation on.
    static QStringList loremIpsum();
    static QStringList gettysburgAddress();

protected:
    void paintEvent(QPaintEvent *event) override;    // drawRect: in Cocoa
    void resizeEvent(QResizeEvent *event) override;

private:
    QSize visibleSize() const;
    double scale() const;                            // screen pixels per big point
    QRectF pageRect(int page) const;                 // where page n is (0 = the first), in widget pixels
    void updateMinimumSize();
    void drawText(QPainter &p, double k, const QRect &visible) const;

    // The page's size in big points (1/72 inch, the screen's points), from the
    // document's settings in TeX's scaled points.
    double m_pageWidth = 612, m_pageHeight = 792;

    Typesetter m_typesetter;                    // the text, set in lines

    ViewSize m_viewSize = ViewSize::FitPage;
    bool m_showMarginGuides = true;
};
