// The only interface to code that differs by system. Platform_mac.mm implements it
// for the Mac, Platform_generic.cpp for Linux and Windows; nothing else in TX may test
// which system it is on. Keep it small: Qt already does most Mac behavior by itself
// (the menu bar at the top, the Command key, sheets, Dark Mode, file dialogs).

#pragma once        // the modern form of #ifndef FOO_H / #define FOO_H / #endif

#include <QtCore/qnamespace.h>     // Qt::KeyboardModifiers
#include <QtGui/QColor>
#include <QtCore/QStringList>

#include <functional>

class QString;
class QWidget;

// C++ idiom: a namespace groups names, as a prefix does in C (Platform::name rather
// than platform_name). It holds plain functions; there is no object to make.
namespace Platform {

// True on systems where an app keeps running with no windows open (the Mac).
bool keepsRunningWithNoWindows();

// The modifier keys that the Mac version writes as Command-Control (Format > Style's
// Chapter to Subsubsection, Format > Position). Control-Command on the Mac;
// Ctrl+Alt+Shift elsewhere, because Ctrl+Meta is the Windows key and Ctrl+Alt+arrows
// switch workspaces on Linux.
Qt::KeyboardModifiers commandControl();

// The modifier TX uses for typing its special spaces and fills (a tie, a control space,
// a fill): Option on the Mac, where Option-Space is already the no-break space; Ctrl
// on Linux and Windows, where Alt-Space opens the window menu and Alt-Tab switches
// programs.
Qt::KeyboardModifiers optionKey();

// Called once, when the app starts. On the Mac it keeps macOS from adding Writing
// Tools (Apple Intelligence) and Services to TX's menus; elsewhere it does nothing.
void prepareApplication();

// The math light in a window's title bar, level with the red, yellow and green window
// buttons and their size, at the right end (the Mac); `clicked` runs when it is clicked.
// Returns false where the system draws title bars itself (Linux, Windows): there the
// window shows the light in a toolbar instead.
bool addTitleBarLight(QWidget *window, std::function<void()> clicked);
// The light's color and tool tip, once addTitleBarLight has made it.
void setTitleBarLight(QWidget *window, const QColor &color, const QString &toolTip);

// Documents as tabs of one window (the Mac's own window tabs, as in the Swift TX:
// View > Show Tab Bar and Show All Tabs, and the tab commands AppKit adds to the
// Window menu). Elsewhere each document has a window of its own and these do nothing.
bool hasWindowTabs();
// Before `window` is first shown: it can join TX's other documents as a tab.
void prepareTabs(QWidget *window);
// After `window` is shown: make it a tab of `front`'s window, if it isn't one already.
void addAsTab(QWidget *window, QWidget *front);
enum class TabCommand { ToggleTabBar, ShowAllTabs };
void tabCommand(QWidget *window, TabCommand command);
bool tabBarShown(QWidget *window);

// Spelling, by the system's own checker: NSSpellChecker on the Mac, the Windows spell
// checker (Windows 8 and later), Hunspell on Linux (loaded when TX first checks a
// word, with the dictionary for the system's language, if one is installed). Each
// takes one word: letters, with apostrophes inside it.
bool canCheckSpelling();                         // false: no checker or no dictionary
bool isSpelledRight(const QString &word);        // true when it can't check
QStringList spellingGuesses(const QString &word);
void learnSpelling(const QString &word);         // never flagged again, in any document

}  // namespace Platform
