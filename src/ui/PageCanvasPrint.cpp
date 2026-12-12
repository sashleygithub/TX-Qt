// File > Export as PDF and Print: the pages as they will print, each its true size,
// the text in its fonts (embedded in the PDF), and nothing else: no margin guides,
// invisibles, selection or marks. (PageCanvasView.pdfData and TXDocument's
// printOperation in the Swift TX.)

#include "ui/PageCanvas.h"

#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QPrintDialog>
#include <QPrinter>

#include <climits>

// The document's page as Qt describes paper: its size in points, with landscape
// given as a portrait size turned (QPageSize keeps sizes upright).
QPageLayout PageCanvas::pageLayout() const
{
    const bool landscape = m_pageWidth > m_pageHeight;
    const QSizeF upright = landscape ? QSizeF(m_pageHeight, m_pageWidth) : QSizeF(m_pageWidth, m_pageHeight);
    return QPageLayout(QPageSize(upright, QPageSize::Point, QString(), QPageSize::ExactMatch),
                       landscape ? QPageLayout::Landscape : QPageLayout::Portrait, QMarginsF(0, 0, 0, 0));
}

// Pages `from` to `to` (counted from 0) on a PDF writer or a printer. The device's
// unit is a dot at its resolution, so a big point (1/72 inch) is resolution/72 dots.
void PageCanvas::paintPages(QPagedPaintDevice &device, int resolution, int from, int to)
{
    QPainter p(&device);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    const double k = resolution / 72.0;
    const QRect everywhere(INT_MIN / 4, INT_MIN / 4, INT_MAX / 2, INT_MAX / 2);
    for (int n = from; n <= to; ++n) {
        if (n > from)
            device.newPage();
        drawText(p, k, everywhere, n);
    }
}

bool PageCanvas::writePdf(const QString &path, const QString &title)
{
    QPdfWriter writer(path);
    writer.setPageLayout(pageLayout());
    writer.setResolution(1200);              // fine enough that no position is rounded visibly
    writer.setCreator(QStringLiteral("TX"));
    writer.setTitle(title);
    if (m_typesetter.pageCount() == 0)
        return false;
    paintPages(writer, writer.resolution(), 0, m_typesetter.pageCount() - 1);
    return true;                             // QPdfWriter writes the file when it goes away
}

// The system's print dialog (printer, copies, page range), then the pages at their
// true size, with no margins added by the printer dialog: the page's own margins are
// already in it.
void PageCanvas::print(const QString &title)
{
    const int pages = m_typesetter.pageCount();
    if (pages == 0)
        return;
    QPrinter printer(QPrinter::HighResolution);
    printer.setPageLayout(pageLayout());
    printer.setFullPage(true);
    printer.setDocName(title);
    printer.setFromTo(1, pages);
    QPrintDialog dialog(&printer, window());
    dialog.setMinMax(1, pages);
    dialog.setOption(QAbstractPrintDialog::PrintPageRange);
    if (dialog.exec() != QDialog::Accepted)
        return;
    int from = 0, to = pages - 1;
    if (printer.printRange() == QPrinter::PageRange && printer.fromPage() > 0) {
        from = std::clamp(printer.fromPage() - 1, 0, pages - 1);
        to = std::clamp(printer.toPage() - 1, from, pages - 1);
    }
    paintPages(printer, printer.resolution(), from, to);
}
