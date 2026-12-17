#include "ui/Application.h"

#include "layout/Fonts.h"
#include "platform/Platform.h"
#include "ui/LicensesDialog.h"
#include "ui/DocumentWindow.h"
#include "ui/Document.h"
#include "model/PlainText.h"
#include "ui/Menus.h"
#include "ui/RecentFiles.h"
#include "ui/StartWindow.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QIcon>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>

Application::Application(int &argc, char **argv)
    : QApplication(argc, argv)    // the "initializer list": runs QApplication's constructor first, as [super init]
{
    setApplicationName("TX");
    setApplicationDisplayName("TX");
    setOrganizationName("TX");
    setApplicationVersion(TX_VERSION);

    // The windows' icon on Linux and Windows (the Mac takes the app's icon from TX.app).
    setWindowIcon(QIcon(":/icons/TX.png"));

    Platform::prepareApplication();     // on the Mac: no Writing Tools in the menus
    Fonts::registerBuiltIn();      // TeX Gyre and Latin Modern, inside TX (resources/fonts)

    // On the Mac an app stays open with no windows, with its menu bar: a menu bar
    // with no parent is the one the Mac shows when no window is open. Clicking TX in
    // the Dock then makes the app "active" again, and the start window comes back.
    setQuitOnLastWindowClosed(!Platform::keepsRunningWithNoWindows());
    if (Platform::keepsRunningWithNoWindows()) {
        Menus::buildStart(new QMenuBar(nullptr), nullptr);    // kept for the program's life
        connect(this, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive && !m_quitting && topLevelWindowsShown() == 0)
                StartWindow::showWindow();
        });
    }
}

int Application::topLevelWindowsShown() const
{
    int count = 0;
    for (QWidget *widget : topLevelWidgets())
        if (widget->isWindow() && widget->isVisible() && qobject_cast<QMainWindow *>(widget))
            ++count;
    return count;
}

DocumentWindow *Application::makeWindow()
{
    // C++ idiom: `new` makes an object on the heap, as alloc/init does. Qt deletes the
    // window when it closes (WA_DeleteOnClose, set in DocumentWindow), so nobody calls delete.
    auto *window = new DocumentWindow();   // `auto`: the compiler works out the type
    Platform::prepareTabs(window);         // on the Mac, it opens as a tab of the window in front

    // In the start window's place, if it is showing (filling the screen if it does);
    // the first document, when TX starts, fills the screen; another goes a little
    // below and to the right of the frontmost document.
    const QRect place = StartWindow::place();
    if (StartWindow::fillsScreen() || (place.isEmpty() && !hasDocumentWindow(window)))
        window->setWindowState(Qt::WindowMaximized);       // show() then shows it so
    else if (!place.isEmpty())
        window->setGeometry(place);
    else if (auto *front = qobject_cast<DocumentWindow *>(activeWindow()))
        window->move(front->pos() + QPoint(24, 24));
    return window;
}

void Application::showWindow(DocumentWindow *window)
{
    // The document in front, if there is one: the new one becomes its tab (the Mac).
    QWidget *front = qobject_cast<DocumentWindow *>(activeWindow());
    if (!front) {
        for (QWidget *widget : topLevelWidgets())
            if (widget != window && widget->isVisible() && qobject_cast<DocumentWindow *>(widget))
                front = widget;
    }
    window->show();
    if (front)
        Platform::addAsTab(window, front);
    StartWindow::dismiss();     // after the document shows, so TX never has no window
}

void Application::newDocument()
{
    showWindow(makeWindow());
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
    showWindow(window);
}

bool Application::showsAdvancedSettings()
{
    return QSettings().value("advancedSettings", false).toBool();
}

void Application::setShowsAdvancedSettings(bool on)
{
    QSettings().setValue("advancedSettings", on);
}

bool Application::typesTeXCommands()
{
    return QSettings().value("texCommands", true).toBool();
}

void Application::setTypesTeXCommands(bool on)
{
    QSettings().setValue("texCommands", on);
}

bool Application::checksSpelling()
{
    return QSettings().value("checkSpelling", true).toBool();
}

void Application::setChecksSpelling(bool on)
{
    QSettings().setValue("checkSpelling", on);
}

bool Application::hasDocumentWindow(const QWidget *except) const
{
    for (QWidget *widget : topLevelWidgets())
        if (widget != except && qobject_cast<DocumentWindow *>(widget) && widget->isVisible())
            return true;
    return false;
}

void Application::openFromAnotherLaunch(const QStringList &files)
{
    for (const QString &file : files)
        openFile(file);
    if (!files.isEmpty())
        return;                       // openFile brought the file's window forward
    QWidget *front = activeWindow();
    if (!front) {
        for (QWidget *widget : topLevelWidgets())
            if (widget->isVisible() && widget->isWindow() && qobject_cast<DocumentWindow *>(widget))
                front = widget;
    }
    if (front) {
        // Out of the Dock or taskbar if minimized, keeping it maximized if it was.
        front->setWindowState(front->windowState() & ~Qt::WindowMinimized);
        front->raise();
        front->activateWindow();
    } else {
        StartWindow::showWindow();
    }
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
    m_quitting = true;                    // no start window as the documents close
    closeAllWindows();
    if (hasDocumentWindow()) {            // the user chose Cancel: keep running
        m_quitting = false;
        return;
    }
    quit();
}

// The address in the About box, where people can write to TX's designer. A forwarding
// address, so the designer's own address isn't published. Empty: no address is shown.
static const char *const kContactAddress = "settees.griffin_5u@icloud.com";

void Application::showAbout()
{
    QString text = tr("<h3>TX %1</h3><p>A typesetting program built on the TeX algorithms.</p>")
                       .arg(applicationVersion())
                   + tr("<p>Designed by Stephen S. Ashley.<br>Written by Claude.</p>");
    const QString address = QString::fromUtf8(kContactAddress);
    if (!address.isEmpty())
        text += tr("<p>Write to the designer: <a href=\"mailto:%1\">%1</a></p>").arg(address.toHtmlEscaped());
    // The copyright, and what the GPL asks a program to show: that it is free software
    // and comes with no warranty. The credits and license texts are behind Licenses….
    text += tr("<p><small>Copyright © 2026 Stephen S. Ashley.<br>TX is free software under the GNU "
               "General Public License, and comes with no warranty.</small></p>");
    // As QMessageBox::about, with a second button. (A message box closes whichever
    // button is pressed, so Licenses… opens its window after the box has gone.)
    QMessageBox box(activeWindow());
    box.setWindowTitle(tr("About TX"));
    box.setTextFormat(Qt::RichText);
    box.setText(text);
    box.setIconPixmap(windowIcon().pixmap(64, 64));
    QPushButton *licenses = box.addButton(tr("Licenses…"), QMessageBox::ActionRole);
    box.addButton(QMessageBox::Ok);
    box.exec();
    if (box.clickedButton() == licenses) {
        auto *dialog = new LicensesDialog(activeWindow());
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->show();
    }
}

bool Application::event(QEvent *e)
{
    if (e->type() == QEvent::FileOpen) {
        openFile(static_cast<QFileOpenEvent *>(e)->file());
        return true;
    }
    return QApplication::event(e);        // everything else: what QApplication does ([super ...])
}

void Application::importText()
{
    const QString path = QFileDialog::getOpenFileName(activeWindow(), tr("Import Text"), QString(),
                                                      tr("Text files (*.txt *.text *.md);;All files (*)"));
    if (path.isEmpty())
        return;
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(activeWindow(), tr("TX"), tr("The file \u201C%1\u201D could not be read.").arg(path) + "\n\n"
                                                              + in.errorString());
        return;
    }
    DocumentWindow *window = makeWindow();
    Document *document = window->document();
    document->startWith(PlainText::document(PlainText::read(in.readAll()), document->file().settings));
    showWindow(window);
}
