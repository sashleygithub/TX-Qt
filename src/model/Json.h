// Small helpers for reading and writing the .tx file's JSON (QJsonObject), the way
// Swift's Codable did it in the Swift TX: an optional setting that is nil is left out
// of the file, and a missing key reads as nil (std::nullopt).

#pragma once

#include "engine/Units.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <optional>

namespace Json {

// Reading. Each gives std::nullopt when the key is missing (or null, or the wrong type).
inline std::optional<int> integer(const QJsonObject &o, const QString &key)
{
    const QJsonValue v = o.value(key);
    if (!v.isDouble())                    // JSON has only one kind of number
        return std::nullopt;
    return int(v.toInteger());
}

inline std::optional<bool> boolean(const QJsonObject &o, const QString &key)
{
    const QJsonValue v = o.value(key);
    if (!v.isBool())
        return std::nullopt;
    return v.toBool();
}

inline std::optional<QString> string(const QJsonObject &o, const QString &key)
{
    const QJsonValue v = o.value(key);
    if (!v.isString())
        return std::nullopt;
    return v.toString();
}

inline std::optional<QStringList> strings(const QJsonObject &o, const QString &key)
{
    const QJsonValue v = o.value(key);
    if (!v.isArray())
        return std::nullopt;
    QStringList list;
    for (const QJsonValue &item : v.toArray())
        list.append(item.toString());
    return list;
}

// Writing. A value that is std::nullopt is left out, as Swift's encoder leaves out nil.
inline void put(QJsonObject &o, const QString &key, const std::optional<int> &v)
{
    if (v)
        o.insert(key, *v);
}

inline void put(QJsonObject &o, const QString &key, const std::optional<bool> &v)
{
    if (v)
        o.insert(key, *v);
}

inline void put(QJsonObject &o, const QString &key, const std::optional<QString> &v)
{
    if (v)
        o.insert(key, *v);
}

inline void put(QJsonObject &o, const QString &key, const std::optional<QStringList> &v)
{
    if (v)
        o.insert(key, QJsonArray::fromStringList(*v));
}

}  // namespace Json
