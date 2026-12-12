// What a .tx file holds: readable JSON, the same as the Swift TX writes,
//     {"format": "TX", "version": 1, "settings": {...}, "text": "...",
//      "paragraphs": [...], "styles": [...]}
// so documents move freely between the two. (TXFile in TXDocument.swift.)

#pragma once

#include "model/DocumentSettings.h"
#include "model/Styles.h"

#include <QByteArray>
#include <QString>

struct TXFile
{
    DocumentSettings settings = DocumentSettings::standard();
    QString text;                          // paragraphs separated by "\n"
    QList<ParagraphStyle> paragraphs;      // each paragraph's own settings (may be shorter)
    CharStyles styles;                     // one per UTF-16 unit of `text` (may be empty)

    bool operator==(const TXFile &) const = default;

    // The file's bytes: pretty-printed JSON with sorted keys, as the Swift TX writes.
    QByteArray toBytes() const;

    // Reads a file's bytes. On failure, `error` says why, for the user, and the result
    // is std::nullopt.
    static std::optional<TXFile> fromBytes(const QByteArray &bytes, QString *error = nullptr);
};
