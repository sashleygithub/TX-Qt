// Platform.h for the Mac. A .mm file is Objective-C++: Objective-C and C++ in one
// file, so Mac-only features (AppKit) can be reached here when TX needs them.

#include "platform/Platform.h"

namespace Platform {

bool keepsRunningWithNoWindows()
{
    return true;
}

Qt::KeyboardModifiers optionKey()
{
    return Qt::AltModifier;
}

Qt::KeyboardModifiers commandControl()
{
    // On the Mac, Qt calls the Command key "Control" and the Control key "Meta", so
    // that Ctrl+S in TX's code means Command-S on the Mac and Ctrl+S elsewhere.
    return Qt::ControlModifier | Qt::MetaModifier;
}

}  // namespace Platform
