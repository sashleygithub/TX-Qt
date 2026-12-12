#include "layout/Fonts.h"

#include <QDir>
#include <QFontDatabase>

QStringList Fonts::registerBuiltIn()
{
    QStringList families;
    const QStringList files = QDir(":/fonts").entryList({"*.otf"}, QDir::Files, QDir::Name);
    for (const QString &file : files) {
        // The math fonts are read by MathFont itself, and aren't for text.
        if (file.endsWith("-math.otf"))
            continue;
        const int id = QFontDatabase::addApplicationFont(":/fonts/" + file);
        for (const QString &family : QFontDatabase::applicationFontFamilies(id))
            if (!families.contains(family))
                families.append(family);
    }
    return families;
}
