// Platform.h for Linux and Windows.

#include "platform/Platform.h"

namespace Platform {

bool keepsRunningWithNoWindows()
{
    return false;
}

Qt::KeyboardModifiers optionKey()
{
    return Qt::ControlModifier;
}

void prepareApplication()
{
}

Qt::KeyboardModifiers commandControl()
{
    return Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier;
}

}  // namespace Platform
