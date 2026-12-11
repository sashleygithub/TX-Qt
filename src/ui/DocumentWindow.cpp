#include "ui/DocumentWindow.h"

#include "ui/Menus.h"
#include "ui/PageCanvas.h"

#include <QFileInfo>
#include <QScreen>
#include <QScrollArea>

DocumentWindow::DocumentWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setAttribute(Qt::WA_DeleteOnClose);          // free the window (and all its children) when it closes

    m_canvas = new PageCanvas;
    m_scroll = new QScrollArea(this);            // `this` is the parent: Qt deletes children with their parent
    m_scroll->setWidget(m_canvas);               // the scroll area now owns the canvas
    m_scroll->setWidgetResizable(true);          // the canvas grows with the window (see PageCanvas::sizeHint)
    m_scroll->setFrameShape(QFrame::NoFrame);
    setCentralWidget(m_scroll);

    Menus::build(menuBar(), this);

    // Two thirds of the screen's height, with the shape of a page and a bit of room.
    const QRect screen = this->screen()->availableGeometry();
    const int h = screen.height() * 2 / 3;
    resize(h * 85 / 100, h);

    updateTitle();
}

void DocumentWindow::setFilePath(const QString &path)
{
    m_filePath = path;
    updateTitle();
}

void DocumentWindow::updateTitle()
{
    // setWindowFilePath shows the file's name as the title; on the Mac it also gives
    // the title bar the document's icon and its Command-click path menu.
    // "[*]" is where Qt shows the edited mark (a dot in the close button on the Mac).
    if (m_filePath.isEmpty()) {
        setWindowFilePath(QString());
        setWindowTitle(tr("Untitled") + "[*]");
    } else {
        setWindowTitle(QString());
        setWindowFilePath(m_filePath);
    }
}

void DocumentWindow::fitPage()       { m_canvas->setViewSize(PageCanvas::ViewSize::FitPage); }
void DocumentWindow::fitWidth()      { m_canvas->setViewSize(PageCanvas::ViewSize::FitWidth); }
void DocumentWindow::actualSize()    { m_canvas->setViewSize(PageCanvas::ViewSize::ActualSize); }
void DocumentWindow::toggleMarginGuides() { m_canvas->setShowMarginGuides(!m_canvas->showMarginGuides()); }
