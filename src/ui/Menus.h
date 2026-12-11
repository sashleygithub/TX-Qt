// TX's menus, the same as in the Swift TX (AppDelegate.buildMenuBar). Each document
// window has its own menu bar; on the Mac, Qt shows the front window's at the top of
// the screen.
//
// Commands not yet ported from the Swift TX are in place but dimmed, so the menus
// double as a list of what is left to do.

#pragma once

class QMenuBar;
class DocumentWindow;

namespace Menus {

void build(QMenuBar *bar, DocumentWindow *window);

}
