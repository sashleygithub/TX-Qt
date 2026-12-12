// The Shortcuts panel (Help > Show TX Shortcuts, or F5): a small floating panel that
// lists TX's shortcuts (Shortcuts.h), set like a page of a manual: a tab for each
// heading, and a search box that looks through all of them. The type is as large as
// fits, from 20pt down to 16pt. (ShortcutsPanel.swift.)

#pragma once

#include "ui/Shortcuts.h"

#include <QPointer>
#include <QWidget>

class QLineEdit;
class QTabBar;
class QTextBrowser;

class ShortcutsPanel : public QWidget
{
    Q_OBJECT

public:
    // The one panel, made the first time it is asked for (as a +sharedPanel method).
    static ShortcutsPanel *shared();

    // F5: show the panel (listing `bar`'s menu commands), or hide it if it shows.
    // `commandControl` and `option`: Platform::commandControl() and optionKey().
    void toggle(const QMenuBar *bar, Qt::KeyboardModifiers commandControl, Qt::KeyboardModifiers option);
    void showPanel(const QMenuBar *bar, Qt::KeyboardModifiers commandControl, Qt::KeyboardModifiers option);

    // For the tests: the sections and the text shown.
    const QList<ShortcutSection> &sections() const { return m_sections; }
    QString shownText() const;
    QLineEdit *searchBox() const { return m_search; }
    QTabBar *tabs() const { return m_tabs; }

    // The list as HTML: keys on the left, what they do on the right in a book face.
    static QString html(const QList<ShortcutSection> &sections, bool headings, double size);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    ShortcutsPanel();
    void render();

    QTabBar *m_tabs;
    QLineEdit *m_search;
    QTextBrowser *m_text;
    QList<ShortcutSection> m_sections;
    // The window that was in front when the panel opened, which gets the keyboard back
    // when it closes. (QPointer becomes null by itself if the window goes, as a weak
    // reference does in Objective-C.)
    QPointer<QWidget> m_previous;
};
