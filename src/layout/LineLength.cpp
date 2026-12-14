#include "layout/LineLength.h"

#include "layout/FontCatalog.h"
#include "layout/LineBuilder.h"

#include <QStringList>

#include <algorithm>
#include <cmath>

namespace {

// Ordinary prose, with the letters, capitals and punctuation of running text in
// about their usual proportions. Changing it changes the margins TX chooses.
const char *const kSample =
    "When the evening came, the travellers reached a small town by the river and looked "
    "for somewhere to stay. The first inn they tried was full, but its keeper sent them "
    "to a house at the end of the street, where an old woman gave them two quiet rooms "
    "and a supper of bread, cheese and soup. They talked late into the night about the "
    "journey ahead: the mountains to the north, the weather, which was turning cold, and "
    "whether the bridge over the gorge would still be standing after the spring floods. "
    "In the morning they paid her, thanked her for her kindness, and set out early.";

const Scaled kLeastMargin = Scaled(18LL * 65536 * 7227 / 7200);   // a quarter inch (18bp)

// A length rounded to the nearest multiple of `step`.
Scaled roundTo(Scaled value, Scaled step)
{
    return Scaled(std::llround(double(value) / step) * step);
}

}  // namespace

namespace LineLength {

int bestCharacters(int columns)
{
    return columns > 1 ? kBestPerColumn : kBestOneColumn;
}

Scaled averageCharacter(const QString &postScriptName, Scaled size)
{
    FontSpec spec;
    spec.family = FontCatalog::resolve(postScriptName).family;   // the regular face
    spec.size = size;
    const LineBuilder builder(spec);
    const QString sample = QString::fromUtf8(kSample);
    // C++ idiom: split() is componentsSeparatedByString: in Cocoa.
    const QStringList words = sample.split(' ');
    double width = 0;
    for (const QString &word : words)
        width += builder.width(word);
    width += double(words.size() - 1) * builder.interwordSpace();
    return Scaled(std::lround(width / sample.size()));
}

double charactersPerLine(Scaled textWidth, const Columns &columns, Scaled averageCharacter)
{
    if (averageCharacter <= 0)
        return 0;
    const int n = std::max(1, columns.count);
    const double column = (double(textWidth) - double(n - 1) * columns.gap) / n;
    return std::max(0.0, column / averageCharacter);
}

Scaled bestTextWidth(const Columns &columns, Scaled averageCharacter)
{
    const int n = std::max(1, columns.count);
    // 64 bits for the multiplying, as a long long in C.
    const qint64 column = qint64(bestCharacters(n)) * averageCharacter;
    return Scaled(n * column + qint64(n - 1) * columns.gap);
}

Sides bestMargins(Scaled pageWidth, Scaled left, Scaled right, const Columns &columns,
                  Scaled averageCharacter, Unit unit)
{
    const Scaled step = unit == Unit::in ? Length::toSp(0.02, Unit::in) : Length::toSp(0.5, Unit::mm);
    const Scaled both = std::max(pageWidth - bestTextWidth(columns, averageCharacter), 2 * kLeastMargin);
    const double share = left + right > 0 ? double(left) / (double(left) + right) : 0.5;
    Sides sides;
    sides.left = std::max(roundTo(Scaled(std::lround(both * share)), step), kLeastMargin);
    // Each rounded on its own, so that margins in proportion (equal ones) stay so.
    sides.right = std::max(roundTo(Scaled(std::lround(both * (1 - share))), step), kLeastMargin);
    return sides;
}

}  // namespace LineLength
