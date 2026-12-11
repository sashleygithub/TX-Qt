// The fonts built into TX (resources/fonts), made known to Qt so they can be used by
// name like any installed font.

#pragma once

#include <QStringList>

namespace Fonts {

// Registers the built-in fonts with Qt. Call once, after the QApplication (or
// QGuiApplication) is made. Returns the families it added ("TeX Gyre Termes", ...).
QStringList registerBuiltIn();

}  // namespace Fonts
