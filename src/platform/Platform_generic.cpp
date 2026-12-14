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

bool addTitleBarLight(QWidget *, std::function<void()>)
{
    return false;
}

void setTitleBarLight(QWidget *, const QColor &, const QString &)
{
}

Qt::KeyboardModifiers commandControl()
{
    return Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier;
}

}  // namespace Platform
