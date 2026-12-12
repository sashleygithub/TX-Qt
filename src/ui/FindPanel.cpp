#include "ui/FindPanel.h"

#include "ui/PageCanvas.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

FindPanel *FindPanel::shared()
{
    // A static local is made once, the first time through (as dispatch_once would).
    static FindPanel *panel = new FindPanel;
    return panel;
}

FindPanel::FindPanel()
    : QWidget(nullptr, Qt::Tool)              // a utility window that floats over the documents
{
    setWindowTitle(tr("Find"));
    setAttribute(Qt::WA_QuitOnClose, false);  // closing it never quits TX
    m_find = new QLineEdit;
    m_find->setObjectName("find");
    m_find->setMinimumWidth(340);
    m_replace = new QLineEdit;
    m_replace->setObjectName("replace");
    m_ignoreCase = new QCheckBox(tr("Ignore case"));
    m_ignoreCase->setChecked(true);
    m_status = new QLabel;                    // in the normal text color: easy to read

    auto *form = new QFormLayout;
    form->addRow(tr("Find:"), m_find);
    form->addRow(tr("Replace:"), m_replace);
    form->addRow(QString(), m_ignoreCase);

    auto button = [this](const QString &title, void (FindPanel::*action)()) {
        // C++ idiom: `void (FindPanel::*action)()` is a pointer to a method, the
        // nearest thing to a selector; connect calls it on this panel.
        auto *b = new QPushButton(title);
        b->setAutoDefault(false);
        connect(b, &QPushButton::clicked, this, action);
        return b;
    };
    auto *next = new QPushButton(tr("Next"));
    next->setDefault(true);
    connect(next, &QPushButton::clicked, this, [this] { find(false); });
    auto *previous = new QPushButton(tr("Previous"));
    previous->setAutoDefault(false);
    connect(previous, &QPushButton::clicked, this, [this] { find(true); });
    auto *buttons = new QHBoxLayout;
    buttons->addWidget(button(tr("Replace All"), &FindPanel::replaceAll));
    buttons->addWidget(button(tr("Replace"), &FindPanel::replace));
    buttons->addWidget(button(tr("Replace && Find"), &FindPanel::replaceAndFind));   // && shows one &
    buttons->addWidget(previous);
    buttons->addWidget(next);
    // Return in either box finds the next match.
    connect(m_find, &QLineEdit::returnPressed, this, [this] { find(false); });
    connect(m_replace, &QLineEdit::returnPressed, this, [this] { find(false); });

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addLayout(buttons);
    layout->addWidget(m_status);
}

QString FindPanel::findString()
{
    QClipboard *clipboard = QApplication::clipboard();
    if (clipboard->supportsFindBuffer())
        clipboard->setText(m_find->text(), QClipboard::FindBuffer);
    return m_find->text();
}

void FindPanel::showPanel(bool replacing)
{
    QClipboard *clipboard = QApplication::clipboard();
    if (m_find->text().isEmpty() && clipboard->supportsFindBuffer())
        m_find->setText(clipboard->text(QClipboard::FindBuffer));
    m_status->clear();
    show();
    raise();
    activateWindow();
    QLineEdit *box = replacing ? m_replace : m_find;
    box->setFocus();
    box->selectAll();
}

void FindPanel::find(bool backwards)
{
    PageCanvas *canvas = PageCanvas::current();
    if (!canvas || findString().isEmpty()) {
        QApplication::beep();
        return;
    }
    m_status->setText(canvas->findNext(findString(), backwards, m_ignoreCase->isChecked()) ? QString()
                                                                                          : tr("Not found"));
}

void FindPanel::replace()
{
    PageCanvas *canvas = PageCanvas::current();
    if (!canvas || findString().isEmpty()) {
        QApplication::beep();
        return;
    }
    m_status->setText(canvas->replaceSelection(findString(), m_replace->text(), m_ignoreCase->isChecked())
                          ? QString()
                          : tr("The selection isn’t a match"));
}

void FindPanel::replaceAndFind()
{
    PageCanvas *canvas = PageCanvas::current();
    if (!canvas || findString().isEmpty()) {
        QApplication::beep();
        return;
    }
    canvas->replaceSelection(findString(), m_replace->text(), m_ignoreCase->isChecked());
    find(false);
}

void FindPanel::replaceAll()
{
    PageCanvas *canvas = PageCanvas::current();
    if (!canvas || findString().isEmpty()) {
        QApplication::beep();
        return;
    }
    const int count = canvas->replaceAll(findString(), m_replace->text(), m_ignoreCase->isChecked());
    m_status->setText(count == 0 ? tr("Not found") : count == 1 ? tr("1 replaced") : tr("%1 replaced").arg(count));
}

void FindPanel::useSelection()
{
    PageCanvas *canvas = PageCanvas::current();
    const QString selected = canvas ? canvas->selectedPlainText() : QString();
    if (selected.isEmpty()) {
        QApplication::beep();
        return;
    }
    m_find->setText(selected);
    findString();                             // shares it
}
