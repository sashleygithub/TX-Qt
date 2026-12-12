// The keyboard shortcuts and mouse actions that the Shortcuts panel lists (see
// ShortcutsPanel.h). (Shortcuts.swift.)
//
// Most of the list is read from the menus as they are, so a command given a key in
// Menus.cpp shows by itself. Keys and clicks that aren't menu commands (typing a dash,
// Page Down, Shift-dragging a margin) are in Shortcuts::extras(): when one is added
// to TX, it must be added there too.

#pragma once

#include <QList>
#include <QString>
#include <QtCore/qnamespace.h>

class QMenuBar;

// One line of the list: the keys (or the click), and what they do. (A plain struct,
// as in C; QString and QList free their memory themselves when the struct goes.)
struct Shortcut {
    QString keys;
    QString action;
};

struct ShortcutSection {
    QString title;
    QList<Shortcut> shortcuts;
};

namespace Shortcuts {

// Keys and clicks that no menu shows, written as this system writes keys (⌥⌘ on the
// Mac, Ctrl+Alt+ elsewhere). `commandControl` and `option` are Platform::commandControl()
// and Platform::optionKey().
QList<ShortcutSection> extras(Qt::KeyboardModifiers commandControl, Qt::KeyboardModifiers option);

// Every command in the menu bar's menus (and their submenus) that has a key, a
// section for each menu.
QList<ShortcutSection> fromMenus(const QMenuBar *bar);

// The commands used most, picked from the menus' sections (fromMenus), for the
// panel's first tab.
ShortcutSection essentials(const QList<ShortcutSection> &menus);

// The sections with only the shortcuts whose keys or description contain `query`
// (ignoring case).
QList<ShortcutSection> matching(const QString &query, const QList<ShortcutSection> &sections);

// Keys as this system writes them: a modifier on its own ("⇧" or "Shift+") and a
// whole key combination.
QString modifierText(Qt::KeyboardModifiers modifiers);
QString keyText(Qt::KeyboardModifiers modifiers, Qt::Key key);

}  // namespace Shortcuts
