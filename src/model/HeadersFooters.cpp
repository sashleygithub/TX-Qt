#include "model/HeadersFooters.h"

#include "model/Json.h"

#include <QJsonArray>

namespace {
// The keys of the six parts in the file.
const char *const partKeys[6] = {"headerLeft", "headerCenter", "headerRight",
                                 "footerLeft", "footerCenter", "footerRight"};

QJsonArray stylesToJson(const CharStyles &styles)
{
    QJsonArray a;
    for (const CharStyle &style : styles)
        a.append(StyleRuns::styleToJson(style));
    return a;
}

CharStyles stylesFromJson(const QJsonValue &v)
{
    CharStyles styles;
    for (const QJsonValue &item : v.toArray())
        styles.append(StyleRuns::styleFromJson(item));
    while (styles.size() < 6)
        styles.append(std::nullopt);
    return styles;
}
}  // namespace

CharStyle HeadersFooters::style(int part, int index) const
{
    const CharStyles &list = isLeftPage(index) ? leftStyles : styles;
    return part < list.size() ? list[part] : std::nullopt;
}

bool HeadersFooters::isEmpty() const
{
    const QString left = twoSided ? leftParts.join(QString()) : QString();
    return (parts.join(QString()) + left).isEmpty();
}

QString HeadersFooters::pageNumber(int index) const
{
    if (mainMatterPage && index + 1 >= *mainMatterPage)
        return QString::number(mainMatterNumber + (index + 1 - *mainMatterPage));
    const int n = firstNumber + (index + 1 - firstPage);
    return roman ? romanNumeral(n) : QString::number(n);
}

QString HeadersFooters::text(const QString &part, int index, const QString &left, const QString &right) const
{
    QString t = part;
    t.replace(pageNumberMark, pageNumber(index));
    t.replace(leftMark, left);
    t.replace(rightMark, right);
    return t;
}

QString HeadersFooters::romanNumeral(int number)
{
    if (number < 1)
        return QString::number(number);
    static const int values[] = {1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1};
    static const char *const letters[] = {"m", "cm", "d", "cd", "c", "xc", "l", "xl", "x", "ix", "v", "iv", "i"};
    QString result;
    int n = number;
    for (int k = 0; k < 13; ++k) {
        while (n >= values[k]) {
            result += letters[k];
            n -= values[k];
        }
    }
    return result;
}

QJsonObject HeadersFooters::toJson() const
{
    QJsonObject o;
    for (int k = 0; k < 6; ++k)
        o.insert(partKeys[k], k < parts.size() ? parts[k] : QString());
    o.insert("firstPage", firstPage);
    o.insert("firstNumber", firstNumber);
    o.insert("roman", roman);
    o.insert("styles", stylesToJson(styles));
    Json::put(o, "headerDistance", headerDistance);
    Json::put(o, "footerDistance", footerDistance);
    o.insert("twoSided", twoSided);
    o.insert("leftParts", QJsonArray::fromStringList(leftParts));
    o.insert("leftStyles", stylesToJson(leftStyles));
    Json::put(o, "mainMatterPage", mainMatterPage);
    o.insert("mainMatterNumber", mainMatterNumber);
    return o;
}

HeadersFooters HeadersFooters::fromJson(const QJsonObject &o)
{
    // Older files have none of this: every key may be missing.
    HeadersFooters h;
    for (int k = 0; k < 6; ++k)
        h.parts[k] = Json::string(o, partKeys[k]).value_or(QString());
    h.firstPage = Json::integer(o, "firstPage").value_or(1);
    h.firstNumber = Json::integer(o, "firstNumber").value_or(1);
    h.roman = Json::boolean(o, "roman").value_or(false);
    h.styles = stylesFromJson(o.value("styles"));
    h.headerDistance = Json::integer(o, "headerDistance");
    h.footerDistance = Json::integer(o, "footerDistance");
    h.twoSided = Json::boolean(o, "twoSided").value_or(false);
    h.leftParts = Json::strings(o, "leftParts").value_or(QStringList());
    while (h.leftParts.size() < 6)
        h.leftParts.append(QString());
    h.leftStyles = stylesFromJson(o.value("leftStyles"));
    h.mainMatterPage = Json::integer(o, "mainMatterPage");
    h.mainMatterNumber = Json::integer(o, "mainMatterNumber").value_or(1);
    return h;
}
