// The gray work area with the page on it (PageCanvasView in the Swift TX). For now it
// draws one blank page with its margin guides; text, more pages and editing come in
// later phases.

#pragma once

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

protected:
    void paintEvent(QPaintEvent *event) override;    // drawRect: in Cocoa
    void resizeEvent(QResizeEvent *event) override;

private:
    double scale() const;                            // screen pixels per big point
    QRectF pageRect() const;                         // where the page is, in widget pixels
    void updateMinimumSize();

    // The page and its margins in big points (1/72 inch) until the document model
    // (Phase 4) brings DocumentSettings, in scaled points as TeX keeps them.
    double m_pageWidth, m_pageHeight;
    double m_marginTop, m_marginBottom, m_marginLeft, m_marginRight;

    ViewSize m_viewSize = ViewSize::FitPage;
    bool m_showMarginGuides = true;
};
