#include "ui/ShortcutsPanel.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QScrollBar>
#include <QTabBar>
#include <QTextBrowser>
#include <QTextDocument>
#include <QVBoxLayout>

ShortcutsPanel *ShortcutsPanel::shared()
{
    // C++ idiom: a static local is made once, the first time this line runs (and
    // thread-safely), like a singleton made with dispatch_once.
    static ShortcutsPanel *panel = new ShortcutsPanel;
    return panel;
}

ShortcutsPanel::ShortcutsPanel()
    : QWidget(nullptr, Qt::Tool)
{
    setWindowTitle(tr("TX Shortcuts"));
    setAttribute(Qt::WA_MacAlwaysShowToolWindow, false);    // hides while TX is in the background
    resize(780, 560);
    setMinimumSize(440, 280);
    m_tabs = new QTabBar;
    m_tabs->setExpanding(false);
    m_tabs->setUsesScrollButtons(true);
    m_tabs->setDrawBase(false);
    m_search = new QLineEdit;
    m_search->setPlaceholderText(tr("Search shortcuts"));
    m_search->setClearButtonEnabled(true);
    m_search->setMaximumWidth(300);
    QPalette palette = m_search->palette();     // a placeholder dark enough to read
    palette.setColor(QPalette::PlaceholderText, QColor(90, 90, 90));
    m_search->setPalette(palette);
    m_text = new QTextBrowser;
    m_text->setFrameShape(QFrame::NoFrame);
    m_text->setOpenLinks(false);
    m_text->document()->setDocumentMargin(16);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 10, 0, 0);
    layout->setSpacing(8);
    layout->addWidget(m_tabs, 0, Qt::AlignHCenter);
    layout->addWidget(m_search, 0, Qt::AlignHCenter);
    layout->addWidget(m_text, 1);
    connect(m_tabs, &QTabBar::currentChanged, this, [this] {
        if (!m_search->text().isEmpty()) {
            QSignalBlocker quiet(m_search);     // no second render for the emptied box
            m_search->clear();
        }
        render();
    });
    connect(m_search, &QLineEdit::textChanged, this, [this] { render(); });
}

void ShortcutsPanel::toggle(const QMenuBar *bar, Qt::KeyboardModifiers commandControl, Qt::KeyboardModifiers option)
{
    if (isVisible()) {
        hide();
        if (m_previous)
            m_previous->activateWindow();
    } else {
        showPanel(bar, commandControl, option);
    }
}

void ShortcutsPanel::showPanel(const QMenuBar *bar, Qt::KeyboardModifiers commandControl, Qt::KeyboardModifiers option)
{
    if (QApplication::activeWindow() != this)
        m_previous = QApplication::activeWindow();
    // Read again each time, since menu titles change (Show/Hide) and new commands may
    // have keys.
    const QString chosen = m_tabs->currentIndex() >= 0 ? m_tabs->tabText(m_tabs->currentIndex()) : QString();
    const QList<ShortcutSection> menus = Shortcuts::fromMenus(bar);
    m_sections = QList<ShortcutSection>{Shortcuts::essentials(menus)} + Shortcuts::extras(commandControl, option) + menus;
    {
        QSignalBlocker quiet(m_tabs);           // one render below, not one per tab
        while (m_tabs->count() > 0)
            m_tabs->removeTab(0);
        int index = 0;
        for (int i = 0; i < m_sections.size(); ++i) {
            m_tabs->addTab(m_sections[i].title);
            if (m_sections[i].title == chosen)
                index = i;
        }
        m_tabs->setCurrentIndex(index);
    }
    show();
    raise();
    activateWindow();
    m_search->setFocus();                      // typing searches at once
    render();
}

QString ShortcutsPanel::html(const QList<ShortcutSection> &sections, bool headings, double size)
{
    const double k = size / 16;
    auto escape = [](const QString &s) { return s.toHtmlEscaped(); };
    QString out = QString("<html><body style=\"font-family: 'TeX Gyre Pagella', 'Palatino', serif; font-size: %1pt;\">")
                      .arg(size);
    if (sections.isEmpty())
        out += QObject::tr("No shortcut matches.");
    for (const ShortcutSection &section : sections) {
        if (headings)
            out += QString("<p style=\"font-size: %1pt; font-weight: 600; margin-top: %2px; margin-bottom: %3px;\">%4</p>")
                       .arg(17 * k).arg(int(10 * k)).arg(int(4 * k)).arg(escape(section.title));
        out += QString("<table cellspacing=\"0\" cellpadding=\"%1\" width=\"100%\">").arg(int(3 * k));
        for (const Shortcut &s : section.shortcuts) {
            out += QString("<tr><td width=\"%1\" style=\"font-family: sans-serif; font-size: %2pt; font-weight: 500;\">"
                           "%3</td><td>%4</td></tr>")
                       .arg(int(190 * k)).arg(13.5 * k).arg(escape(s.keys)).arg(escape(s.action));
        }
        out += "</table>";
    }
    return out + "</body></html>";
}

void ShortcutsPanel::render()
{
    const QString query = m_search->text().trimmed();
    QList<ShortcutSection> shown;
    if (!query.isEmpty())
        shown = Shortcuts::matching(query, m_sections);
    else if (m_tabs->currentIndex() >= 0 && m_tabs->currentIndex() < m_sections.size())
        shown = {m_sections[m_tabs->currentIndex()]};
    // The largest type, up to 20pt, at which the list fits without scrolling (by half
    // points; 16pt if even that doesn't fit).
    const QSize room = m_text->viewport()->size();
    double size = 20;
    QTextDocument trial;
    trial.setDocumentMargin(m_text->document()->documentMargin());
    trial.setDefaultFont(m_text->font());
    trial.setTextWidth(room.width());
    for (; size > 16; size -= 0.5) {
        trial.setHtml(html(shown, !query.isEmpty(), size));
        if (trial.size().height() <= room.height())
            break;
    }
    m_text->setHtml(html(shown, !query.isEmpty(), size));
    m_text->verticalScrollBar()->setValue(0);
}

QString ShortcutsPanel::shownText() const
{
    return m_text->toPlainText();
}

void ShortcutsPanel::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (!m_sections.isEmpty())
        render();
}

// Escape closes the panel (first emptying the search box, if it has anything), and so
// does F5 (the menu's F5 belongs to the document window, which doesn't have the keys now).
void ShortcutsPanel::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_F5) {
        hide();
        if (m_previous)
            m_previous->activateWindow();
        return;
    }
    if (event->key() == Qt::Key_Escape) {
        if (!m_search->text().isEmpty()) {
            m_search->clear();
            return;
        }
        hide();
        if (m_previous)
            m_previous->activateWindow();
        return;
    }
    QWidget::keyPressEvent(event);
}
