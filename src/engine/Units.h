// Lengths, as TeX keeps them: whole numbers of "scaled points" (sp), 65536 sp = 1pt,
// so TX and TeX agree exactly. (Units.swift in the Swift TX.)

#pragma once

#include <QList>
#include <QString>

#include <cstdint>
#include <optional>

// C++ idiom: `using` is the modern typedef. int32_t, as TeX's own `scaled` and the C
// engine's tx_scaled: TeX's largest length (\maxdimen) is just under 2^30 sp.
using Scaled = int32_t;

constexpr Scaled kSpPerPoint = 65536;

// The units a TeX user knows.
enum class Unit { pt, bp, pc, dd, cc, in, cm, mm, sp, em, en, ex };

// Until a font is chosen, one em is 10pt (TeX's default body size).
constexpr double kDefaultEmSp = 10.0 * kSpPerPoint;

// C++ idiom: a namespace of plain functions, where the Swift TX had an enum with
// static functions.
namespace Units {

QList<Unit> all();                      // every unit, in menu order
QString symbol(Unit unit);              // "pt", "in", ...: shown in menus and accepted when typing
QString title(Unit unit);               // "pt (point)", for the unit pop-up menu
double spPer(Unit unit, double emSp = kDefaultEmSp);   // how many sp in one `unit`

}  // namespace Units

namespace Length {

// A number in `unit` to sp, rounded to the nearest sp; and back.
Scaled toSp(double value, Unit unit, double emSp = kDefaultEmSp);
double fromSp(Scaled value, Unit unit, double emSp = kDefaultEmSp);

// Text such as "1.25in", "30 mm", "2,5cm" or a bare "12" (in `defaultUnit`).
// C++17 idiom: std::optional<Scaled> is a Scaled or nothing (std::nullopt), as Swift's
// Scaled? is: nothing when the text isn't a valid length of 0 or more.
std::optional<Scaled> parse(const QString &text, Unit defaultUnit, double emSp = kDefaultEmSp);
// The same, allowing a minus sign in front (for indents).
std::optional<Scaled> parseSigned(const QString &text, Unit defaultUnit, double emSp = kDefaultEmSp);

// For display: up to 3 decimals, trailing zeros removed ("25.4", "1").
QString format(Scaled value, Unit unit, double emSp = kDefaultEmSp);
QString formatNumber(double number);

}  // namespace Length
