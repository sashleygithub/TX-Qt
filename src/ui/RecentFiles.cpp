#include "ui/RecentFiles.h"

#include <QFileInfo>
#include <QSettings>

namespace {
const char *const key = "recentDocuments";
constexpr int limit = 10;
}

QStringList RecentFiles::paths()
{
    QStringList result;
    for (const QString &path : QSettings().value(key).toStringList())
        if (QFileInfo::exists(path))
            result.append(path);
    return result;
}

void RecentFiles::note(const QString &path)
{
    const QString canonical = QFileInfo(path).canonicalFilePath();
    if (canonical.isEmpty())
        return;
    QStringList list = QSettings().value(key).toStringList();
    list.removeAll(canonical);
    list.prepend(canonical);
    while (list.size() > limit)
        list.removeLast();
    QSettings().setValue(key, list);
}

void RecentFiles::clear()
{
    QSettings().setValue(key, QStringList());
}
