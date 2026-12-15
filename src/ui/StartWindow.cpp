#include "ui/StartWindow.h"

#include "ui/Application.h"
#include "ui/Menus.h"
#include "ui/RecentFiles.h"

#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>

namespace {
// The one start window, or nullptr. QPointer is a weak pointer: it becomes nullptr by
// itself when the window is deleted (like a __weak variable in Objective-C).
QPointer<StartWindow> current;
}

StartWindow::StartWindow()
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle("TX");
    setMinimumSize(480, 360);
    Menus::buildStart(menuBar(), this);
    const QRect screen = this->screen()->availableGeometry();
    const int h = screen.height() * 2 / 3;
    resize(h * 85 / 100, h);
}

void StartWindow::showWindow(const QRect &place)
{
    if (!current)
        current = new StartWindow;
    if (!place.isEmpty()) {
        current->setWindowState(current->windowState() & ~Qt::WindowMaximized);
        current->setGeometry(place);
    } else {
        current->setWindowState(current->windowState() | Qt::WindowMaximized);
    }
    current->show();
    current->raise();
    current->activateWindow();
}

QRect StartWindow::place()
{
    if (!current || !current->isVisible())
        return QRect();
    return current->geometry();
}

bool StartWindow::fillsScreen()
{
    return current && current->isVisible() && current->isMaximized();
}

void StartWindow::dismiss()
{
    if (current)
        current->close();
}

void StartWindow::showEvent(QShowEvent *event)
{
    rebuild();               // the recent documents may have changed since it was last shown
    QMainWindow::showEvent(event);
}

void StartWindow::paintEvent(QPaintEvent *)
{
    // The work area's gray, as behind the pages.
    QPainter p(this);
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    p.fillRect(rect(), dark ? QColor::fromRgbF(0.25, 0.25, 0.25) : QColor::fromRgbF(0.5, 0.5, 0.5));
}

void StartWindow::rebuild()
{
    // A fresh central widget each time; setCentralWidget deletes the old one.
    auto *center = new QWidget;
    auto *column = new QVBoxLayout(center);        // a vertical NSStackView
    column->addStretch();

    auto *buttons = new QHBoxLayout;
    buttons->addStretch();
    auto *newButton = new QPushButton(tr("New Document"));
    auto *openButton = new QPushButton(tr("Open…"));
    buttons->addWidget(newButton);
    buttons->addSpacing(12);
    buttons->addWidget(openButton);
    buttons->addStretch();
    column->addLayout(buttons);
    Application *app = Application::instance();
    connect(newButton, &QPushButton::clicked, app, &Application::newDocument);
    connect(openButton, &QPushButton::clicked, app, &Application::openDocument);

    const QStringList recent = RecentFiles::paths().mid(0, 6);
    if (!recent.isEmpty()) {
        column->addSpacing(22);
        // The heading is a label, not a name: small capitals, spaced out and dimmer,
        // with a rule under it, so it can't be read as one of the files.
        auto *heading = new QLabel(tr("Recent Documents"));
        heading->setAlignment(Qt::AlignCenter);
        QFont small = heading->font();
        small.setCapitalization(QFont::AllUppercase);
        small.setLetterSpacing(QFont::AbsoluteSpacing, 1.5);
        small.setPointSizeF(small.pointSizeF() * 0.85);
        heading->setFont(small);
        heading->setStyleSheet("color: rgba(255, 255, 255, 0.6);");
        column->addWidget(heading);
        auto *rule = new QFrame;
        rule->setFixedSize(220, 1);
        rule->setStyleSheet("background: rgba(255, 255, 255, 0.35);");
        column->addSpacing(2);
        column->addWidget(rule, 0, Qt::AlignHCenter);
        column->addSpacing(6);
        for (const QString &path : recent) {
            // A link-like button: the file's name, its full path as the tooltip.
            auto *link = new QPushButton(QFileInfo(path).completeBaseName());
            link->setFlat(true);
            link->setCursor(Qt::PointingHandCursor);
            link->setToolTip(path);
            link->setStyleSheet("QPushButton { color: white; border: none; font-size: 15px; }"
                                "QPushButton:hover { text-decoration: underline; }");
            column->addWidget(link, 0, Qt::AlignHCenter);
            connect(link, &QPushButton::clicked, app, [app, path] { app->openFile(path); });
        }
    }
    column->addStretch();
    setCentralWidget(center);
    newButton->setFocus();
}
