#include "ui/DocumentWindow.h"

#include "ui/Application.h"
#include "ui/Document.h"
#include "ui/Menus.h"
#include "ui/PageCanvas.h"
#include "ui/RecentFiles.h"
#include "ui/StartWindow.h"

#include <QCloseEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QStandardPaths>

DocumentWindow::DocumentWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setAttribute(Qt::WA_DeleteOnClose);          // free the window (and all its children) when it closes

    m_document = new Document(this);             // the window owns its document
    m_canvas = new PageCanvas;
    m_scroll = new QScrollArea(this);            // `this` is the parent: Qt deletes children with their parent
    m_scroll->setWidget(m_canvas);               // the scroll area now owns the canvas
    m_scroll->setWidgetResizable(true);          // the canvas grows with the window (see PageCanvas::sizeHint)
    m_scroll->setFrameShape(QFrame::NoFrame);
    setCentralWidget(m_scroll);

    // Qt idiom: connect(sender, signal, receiver, slot-or-lambda). When the document
    // changes, the canvas sets it anew; when it is saved or edited, the title shows it.
    connect(m_document, &Document::changed, this, [this] { m_canvas->setFile(m_document->file()); });
    connect(m_document, &Document::modifiedChanged, this, &QWidget::setWindowModified);
    connect(m_document, &Document::pathChanged, this, [this] { updateTitle(); });

    Menus::build(menuBar(), this);

    // Two thirds of the screen's height, with the shape of a page and a bit of room.
    const QRect screen = this->screen()->availableGeometry();
    const int h = screen.height() * 2 / 3;
    resize(h * 85 / 100, h);

    m_canvas->setFile(m_document->file());
    updateTitle();
}

QString DocumentWindow::filePath() const
{
    return m_document->path();
}

bool DocumentWindow::load(const QString &path, QString *error)
{
    if (!m_document->load(path, error))
        return false;
    RecentFiles::note(path);
    return true;
}

void DocumentWindow::updateTitle()
{
    // setWindowFilePath shows the file's name as the title; on the Mac it also gives
    // the title bar the document's icon and its Command-click path menu.
    // "[*]" is where Qt shows the edited mark (a dot in the close button on the Mac).
    const QString path = m_document->path();
    if (path.isEmpty()) {
        setWindowFilePath(QString());
        setWindowTitle(tr("Untitled") + "[*]");
    } else {
        setWindowTitle(QString());
        setWindowFilePath(path);
    }
}

void DocumentWindow::showError(const QString &message, const QString &detail)
{
    // A window-modal message box: a sheet on the Mac, a dialog over the window elsewhere.
    QMessageBox box(QMessageBox::Warning, tr("TX"), message, QMessageBox::Ok, this);
    box.setInformativeText(detail);
    box.setWindowModality(Qt::WindowModal);
    box.exec();
}

bool DocumentWindow::save()
{
    // A document that has never been saved has no file yet: Save asks where to put it.
    if (m_document->path().isEmpty())
        return saveAs();
    QString error;
    if (!m_document->save(&error)) {
        showError(tr("The document could not be saved."), error);
        return false;
    }
    RecentFiles::note(m_document->path());
    return true;
}

bool DocumentWindow::saveAs()
{
    QString start = m_document->path();
    if (start.isEmpty())
        start = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/" + tr("Untitled") + ".tx";
    QString path = QFileDialog::getSaveFileName(this, tr("Save As"), start, tr("TX documents (*.tx)"));
    if (path.isEmpty())
        return false;                                    // Cancel
    if (!path.endsWith(".tx", Qt::CaseInsensitive))     // Linux's dialog doesn't add it
        path += ".tx";
    QString error;
    if (!m_document->saveAs(path, &error)) {
        showError(tr("The document could not be saved."), error);
        return false;
    }
    RecentFiles::note(m_document->path());
    return true;
}

void DocumentWindow::revertToSaved()
{
    if (m_document->path().isEmpty() || !m_document->isModified())
        return;
    QMessageBox box(QMessageBox::Warning, tr("TX"),
                    tr("Do you want to revert to the version of “%1” saved on disk?")
                        .arg(QFileInfo(m_document->path()).fileName()),
                    QMessageBox::NoButton, this);
    box.setInformativeText(tr("Your changes since then will be lost; you can’t undo this."));
    QAbstractButton *revert = box.addButton(tr("Revert"), QMessageBox::DestructiveRole);
    box.addButton(QMessageBox::Cancel);
    box.setWindowModality(Qt::WindowModal);
    box.exec();
    if (box.clickedButton() != revert)
        return;
    QString error;
    if (!m_document->revert(&error))
        showError(tr("The document could not be read."), error);
}

void DocumentWindow::insertParagraphs(const QStringList &paragraphs, const QString &title)
{
    // At the end of the text for now; at the insertion point once there is one (Phase 6).
    TXFile changed = m_document->file();
    const bool empty = changed.text.isEmpty();
    const QString added = (empty ? QString() : QString("\n")) + paragraphs.join('\n');
    changed.text += added;
    if (!changed.styles.isEmpty())                       // plain type for the new text
        changed.styles.resize(changed.text.size());
    m_document->change(title, changed);
}

bool DocumentWindow::closeDocument()
{
    // Unsaved changes: ask, as Mac, Linux and Windows programs usually do.
    if (!m_document->isModified())
        return true;
    const QString name = m_document->path().isEmpty() ? tr("Untitled")
                                                      : QFileInfo(m_document->path()).fileName();
    QMessageBox box(QMessageBox::Warning, tr("TX"),
                    tr("Do you want to save the changes you made to “%1”?").arg(name),
                    QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    box.setInformativeText(tr("Your changes will be lost if you don’t save them."));
    box.setDefaultButton(QMessageBox::Save);
    box.setWindowModality(Qt::WindowModal);
    switch (box.exec()) {
    case QMessageBox::Save:    return save();      // Save As… for an untitled document
    case QMessageBox::Discard: return true;
    default:                   return false;
    }
}

void DocumentWindow::closeEvent(QCloseEvent *event)
{
    if (!closeDocument()) {
        event->ignore();         // the window stays open
        return;
    }
    // The last document closing: the start window takes its place (shown before this
    // one goes, so that Linux and Windows don't see "no windows left" and quit).
    Application *app = Application::instance();
    if (!app->isQuitting() && !app->hasDocumentWindow(this))
        StartWindow::showWindow(geometry());
    event->accept();
}

void DocumentWindow::fitPage()       { m_canvas->setViewSize(PageCanvas::ViewSize::FitPage); }
void DocumentWindow::fitWidth()      { m_canvas->setViewSize(PageCanvas::ViewSize::FitWidth); }
void DocumentWindow::actualSize()    { m_canvas->setViewSize(PageCanvas::ViewSize::ActualSize); }
void DocumentWindow::toggleMarginGuides() { m_canvas->setShowMarginGuides(!m_canvas->showMarginGuides()); }
