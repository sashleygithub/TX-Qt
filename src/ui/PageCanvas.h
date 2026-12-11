// The gray work area with the page on it (PageCanvasView in the Swift TX). For now it
// draws the document's first page, its text and its margin guides; more pages and
// editing come in later phases.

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
    double scale() const;                            // screen pixels per big point
    QRectF pageRect() const;                         // where the page is, in widget pixels
    void updateMinimumSize();
    void drawText(QPainter &p, const QRectF &page, double k) const;

    // The page and its margins in big points (1/72 inch, the screen's points), from
    // the document's settings in TeX's scaled points.
    double m_pageWidth = 612, m_pageHeight = 792;
    double m_marginTop = 72, m_marginBottom = 72, m_marginLeft = 72, m_marginRight = 72;

    Typesetter m_typesetter;                    // the text, set in lines

    ViewSize m_viewSize = ViewSize::FitPage;
    bool m_showMarginGuides = true;
};
