// The documents used most recently, newest first, for File > Open Recent and for
// reopening the last document at launch (RecentDocuments in TXDocument.swift). Kept in
// TX's settings (QSettings: the defaults on the Mac, the registry on Windows, a file
// in ~/.config on Linux).

#pragma once

#include <QStringList>

namespace RecentFiles {

QStringList paths();                   // leaving out files that are no longer there
void note(const QString &path);        // opened or saved: to the top of the list
void clear();

}  // namespace RecentFiles
