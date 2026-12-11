#include "engine/Units.h"

#include <cmath>

QList<Unit> Units::all()
{
    return {Unit::pt, Unit::bp, Unit::pc, Unit::dd, Unit::cc, Unit::in,
            Unit::cm, Unit::mm, Unit::sp, Unit::em, Unit::en, Unit::ex};
}

QString Units::symbol(Unit unit)
{
    switch (unit) {
    case Unit::pt: return "pt";
    case Unit::bp: return "bp";
    case Unit::pc: return "pc";
    case Unit::dd: return "dd";
    case Unit::cc: return "cc";
    case Unit::in: return "in";
    case Unit::cm: return "cm";
    case Unit::mm: return "mm";
    case Unit::sp: return "sp";
    case Unit::em: return "em";
    case Unit::en: return "en";
    case Unit::ex: return "ex";
    }
    return {};
}

QString Units::title(Unit unit)
{
    switch (unit) {
    case Unit::pt: return "pt (point)";
    case Unit::bp: return "bp (big point)";
    case Unit::pc: return "pc (pica)";
    case Unit::dd: return "dd (didot point)";
    case Unit::cc: return "cc (cicero)";
    case Unit::in: return "in (inch)";
    case Unit::cm: return "cm (centimetre)";
    case Unit::mm: return "mm (millimetre)";
    case Unit::sp: return "sp (scaled point)";
    case Unit::em: return "em";
    case Unit::en: return "en";
    case Unit::ex: return "ex";
    }
    return {};
}

double Units::spPer(Unit unit, double emSp)
{
    const double pt = kSpPerPoint;
    switch (unit) {
    case Unit::pt: return pt;
    case Unit::bp: return pt * 7227.0 / 7200.0;          // TeX: 72 bp = 72.27 pt
    case Unit::pc: return pt * 12.0;
    case Unit::dd: return pt * 1238.0 / 1157.0;
    case Unit::cc: return pt * 12.0 * 1238.0 / 1157.0;
    case Unit::in: return pt * 72.27;
    case Unit::cm: return pt * 7227.0 / 254.0;
    case Unit::mm: return pt * 7227.0 / 2540.0;
    case Unit::sp: return 1.0;
    case Unit::em: return emSp;
    case Unit::en: return emSp / 2.0;
    case Unit::ex: return emSp * 0.43;                   // Computer Modern's x-height is about .43em
    }
    return pt;
}

Scaled Length::toSp(double value, Unit unit, double emSp)
{
    // std::round rounds halves away from zero, as Swift's rounded() does.
    return Scaled(std::round(value * Units::spPer(unit, emSp)));
}

double Length::fromSp(Scaled value, Unit unit, double emSp)
{
    return double(value) / Units::spPer(unit, emSp);
}

std::optional<Scaled> Length::parse(const QString &text, Unit defaultUnit, double emSp)
{
    QString s = text.trimmed();
    s.replace(',', '.');                                  // the European decimal comma
    if (s.isEmpty())
        return std::nullopt;

    // The leading number, then the unit's letters.
    QString numberPart, unitPart;
    for (QChar ch : s) {
        if (unitPart.isEmpty() && (ch.isDigit() || ch == '.'))
            numberPart += ch;
        else if (ch == ' ' && unitPart.isEmpty())
            continue;
        else
            unitPart += ch;
    }

    bool ok = false;                                      // QString::toDouble reports failure through a bool *
    const double value = numberPart.toDouble(&ok);
    if (!ok || value < 0)
        return std::nullopt;

    Unit unit = defaultUnit;
    if (!unitPart.isEmpty()) {
        const QString wanted = unitPart.toLower();
        bool found = false;
        for (Unit u : Units::all()) {
            if (Units::symbol(u) == wanted) {
                unit = u;
                found = true;
                break;
            }
        }
        if (!found)
            return std::nullopt;
    }
    return toSp(value, unit, emSp);
}

std::optional<Scaled> Length::parseSigned(const QString &text, Unit defaultUnit, double emSp)
{
    const QString s = text.trimmed();
    if (s.startsWith('-')) {
        std::optional<Scaled> value = parse(s.mid(1), defaultUnit, emSp);
        if (!value)
            return std::nullopt;
        return -*value;                                   // *value: what the optional holds
    }
    return parse(s, defaultUnit, emSp);
}

QString Length::format(Scaled value, Unit unit, double emSp)
{
    return formatNumber(fromSp(value, unit, emSp));
}

QString Length::formatNumber(double number)
{
    QString text = QString::number(number, 'f', 3);
    while (text.endsWith('0'))
        text.chop(1);
    if (text.endsWith('.'))
        text.chop(1);
    if (text == "-0")
        text = "0";
    return text;
}
