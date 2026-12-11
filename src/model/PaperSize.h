// The standard paper sizes, in portrait orientation (PaperSize.swift).

#pragma once

#include "engine/Units.h"

#include <QList>
#include <QString>

#include <optional>

struct PaperSize
{
    QString name;
    Scaled width;
    Scaled height;

    static const QList<PaperSize> &european();   // A3 ... B5
    static const QList<PaperSize> &american();   // Letter ... Statement
    static const QList<PaperSize> &all();
    static std::optional<PaperSize> named(const QString &name);
    static inline const QString customName = "Custom";
};
