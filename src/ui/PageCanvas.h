// The gray work area with the page on it (PageCanvasView in the Swift TX). For now it
// draws one blank page with its margin guides; text, more pages and editing come in
// later phases.

#pragma once

#include "layout/LineBuilder.h"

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

    // The text, paragraphs separated by "\n". For now the canvas sets it on the first
    // page, justified in the body font; the document model (Phase 4) and pages
    // (Phase 5) take over from here.
    QString text() const { return m_text; }
    void appendParagraphs(const QStringList &paragraphs);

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
    void layOutText();
    void drawText(QPainter &p, const QRectF &page, double k) const;

    // A placed line of the text: where its baseline is, from the top margin, in sp.
    struct PlacedLine {
        BuiltLine line;
        Scaled baseline = 0;
    };

    // The page and its margins in big points (1/72 inch) until the document model
    // (Phase 4) brings DocumentSettings, in scaled points as TeX keeps them.
    double m_pageWidth, m_pageHeight;
    double m_marginTop, m_marginBottom, m_marginLeft, m_marginRight;

    QString m_text;
    LineBuilderPtr m_builder;                   // the body font
    Scaled m_lineSpacing = 12 * kSpPerPoint;    // \baselineskip
    Scaled m_paragraphSpacing = 6 * kSpPerPoint; // \parskip
    QList<PlacedLine> m_lines;

    ViewSize m_viewSize = ViewSize::FitPage;
    bool m_showMarginGuides = true;
};
