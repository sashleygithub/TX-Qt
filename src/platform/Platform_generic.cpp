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

bool hasWindowTabs()
{
    return false;
}

void prepareTabs(QWidget *)
{
}

void addAsTab(QWidget *, QWidget *)
{
}

void tabCommand(QWidget *, TabCommand)
{
}

bool tabBarShown(QWidget *)
{
    return false;
}

}  // namespace Platform
