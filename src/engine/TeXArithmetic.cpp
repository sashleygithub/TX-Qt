#include "engine/TeXArithmetic.h"

#include <QChar>

int SpaceFactor::code(char32_t ch, bool french)
{
    if (french && (ch == U'.' || ch == U'?' || ch == U'!' || ch == U':' || ch == U';' || ch == U','))
        return 1000;
    switch (ch) {
    case U'.': case U'?': case U'!':
        return 3000;
    case U':':
        return 2000;
    case U';':
        return 1500;
    case U',':
        return 1250;
    case U')': case U'\'': case U']': case U'’': case U'”':
        return 0;
    default:
        return QChar::isUpper(ch) ? 999 : 1000;
    }
}

int SpaceFactor::after(char32_t ch, int current, bool french)
{
    const int s = code(ch, french);
    if (s == 1000)
        return 1000;
    if (s < 1000)
        return s > 0 ? s : current;     // 0 leaves it unchanged
    if (current < 1000)
        return 1000;                    // "S." in "U.S."
    return s;
}
