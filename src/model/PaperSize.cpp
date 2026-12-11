#include "model/PaperSize.h"

namespace {
PaperSize mm(const QString &name, double w, double h)
{
    return {name, Length::toSp(w, Unit::mm), Length::toSp(h, Unit::mm)};
}
PaperSize inches(const QString &name, double w, double h)
{
    return {name, Length::toSp(w, Unit::in), Length::toSp(h, Unit::in)};
}
}  // namespace

const QList<PaperSize> &PaperSize::european()
{
    static const QList<PaperSize> sizes{mm("A3", 297, 420), mm("A4", 210, 297), mm("A5", 148, 210),
                                        mm("A6", 105, 148), mm("B4", 250, 353), mm("B5", 176, 250)};
    return sizes;
}

const QList<PaperSize> &PaperSize::american()
{
    static const QList<PaperSize> sizes{inches("Letter", 8.5, 11), inches("Legal", 8.5, 14),
                                        inches("Tabloid", 11, 17), inches("Executive", 7.25, 10.5),
                                        inches("Statement", 5.5, 8.5)};
    return sizes;
}

const QList<PaperSize> &PaperSize::all()
{
    static const QList<PaperSize> sizes = european() + american();
    return sizes;
}

std::optional<PaperSize> PaperSize::named(const QString &name)
{
    for (const PaperSize &size : all())
        if (size.name == name)
            return size;
    return std::nullopt;
}
