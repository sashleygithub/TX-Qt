#include "ui/Application.h"

#include "layout/Fonts.h"
#include "platform/Platform.h"
#include "ui/DocumentWindow.h"
#include "ui/RecentFiles.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QMessageBox>

Application::Application(int &argc, char **argv)
    : QApplication(argc, argv)    // the "initializer list": runs QApplication's constructor first, as [super init]
{
    setApplicationName("TX");
    setApplicationDisplayName("TX");
    setOrganizationName("TX");
    setApplicationVersion(TX_VERSION);

    Fonts::registerBuiltIn();      // TeX Gyre and Latin Modern, inside TX (resources/fonts)

    // On the Mac an app stays open with no windows (the Dock icon reopens one).
    setQuitOnLastWindowClosed(!Platform::keepsRunningWithNoWindows());
}

DocumentWindow *Application::makeWindow()
{
    // C++ idiom: `new` makes an object on the heap, as alloc/init does. Qt deletes the
    // window when it closes (WA_DeleteOnClose, set in DocumentWindow), so nobody calls delete.
    auto *window = new DocumentWindow();   // `auto`: the compiler works out the type

    // Each new window a little below and to the right of the frontmost one.
    if (auto *front = qobject_cast<DocumentWindow *>(activeWindow()))
        window->move(front->pos() + QPoint(24, 24));
    return window;
}

void Application::newDocument()
{
    DocumentWindow *window = makeWindow();
    window->show();
}

void Application::openDocument()
{
    const QStringList paths = QFileDialog::getOpenFileNames(activeWindow(), tr("Open"), QString(),
                                                            tr("TX documents (*.tx)"));
    for (const QString &path : paths)
        openFile(path);
}

void Application::openFile(const QString &path)
{
    const QString canonical = QFileInfo(path).canonicalFilePath();
    if (canonical.isEmpty()) {
        QMessageBox::warning(activeWindow(), tr("TX"), tr("The file “%1” could not be found.").arg(path));
        return;
    }

    // Already open? Bring its window to the front instead of opening it twice.
    for (QWidget *widget : topLevelWidgets()) {
        auto *window = qobject_cast<DocumentWindow *>(widget);  // nullptr if the widget isn't a DocumentWindow
        if (window && window->filePath() == canonical) {
            window->raise();
            window->activateWindow();
            return;
        }
    }

    DocumentWindow *window = makeWindow();
    QString error;
    if (!window->load(canonical, &error)) {
        delete window;                    // never shown; a plain C++ delete, as -release
        QMessageBox box(QMessageBox::Warning, tr("TX"),
                        tr("The document “%1” could not be opened.").arg(QFileInfo(path).fileName()));
        box.setInformativeText(error);
        box.exec();
        return;
    }
    window->show();
}

bool Application::hasDocumentWindow() const
{
    for (QWidget *widget : topLevelWidgets())
        if (qobject_cast<DocumentWindow *>(widget) && widget->isVisible())
            return true;
    return false;
}

void Application::openStartingDocument()
{
    const QStringList recent = RecentFiles::paths();
    if (!recent.isEmpty())
        openFile(recent.first());
    if (!hasDocumentWindow())             // nothing recent, or it couldn't be read
        newDocument();
}

void Application::quitAfterClosing()
{
    // closeAllWindows() stops at the first window whose close is refused (Cancel).
    closeAllWindows();
    if (!hasDocumentWindow())             // otherwise the user chose Cancel: keep running
        quit();
}

void Application::showAbout()
{
    QMessageBox::about(activeWindow(), tr("About TX"),
                       tr("<h3>TX %1</h3><p>A typesetting program built on the TeX algorithms.</p>")
                           .arg(applicationVersion()));
}

bool Application::event(QEvent *e)
{
    if (e->type() == QEvent::FileOpen) {
        openFile(static_cast<QFileOpenEvent *>(e)->file());
        return true;
    }
    return QApplication::event(e);        // everything else: what QApplication does ([super ...])
}
