#include "layout/FontCatalog.h"

#include <QFont>
#include <QFontDatabase>
#include <QFontInfo>
#include <QHash>
#include <QRawFont>

namespace {

// The built-in look-alikes, by the start of a PostScript name (lowercase).
struct LookAlike {
    const char *prefix;
    const char *family;
};
const LookAlike lookAlikes[] = {
    {"times", "TeX Gyre Termes"},       {"nimbusroman", "TeX Gyre Termes"},
    {"palatino", "TeX Gyre Pagella"},   {"bookantiqua", "TeX Gyre Pagella"},
    {"baskerville", "TeX Gyre Pagella"}, {"hoeflertext", "TeX Gyre Pagella"},
    {"helvetica", "TeX Gyre Heros"},    {"arial", "TeX Gyre Heros"},
    {"optima", "TeX Gyre Heros"},       {"gillsans", "TeX Gyre Heros"},
    {"avenir", "TeX Gyre Heros"},
    {"courier", "TeX Gyre Cursor"},
    {"lmroman", "Latin Modern Roman"},  {"cmr", "Latin Modern Roman"},
};

bool isInstalled(const QString &family)
{
    return QFontDatabase::families().contains(family, Qt::CaseInsensitive);
}

// "HoeflerText" and "Hoefler Text" match: spaces don't count.
QString squeezed(const QString &s)
{
    QString out = s;
    out.remove(' ');
    return out.toLower();
}

// Reads a big-endian 16-bit number from a font table, as C would from a byte buffer.
quint16 u16(const QByteArray &data, int at)
{
    if (at + 1 >= data.size())
        return 0;
    return quint16((quint8(data[at]) << 8) | quint8(data[at + 1]));
}

// What each PostScript name stands for, as found so far: kept for the program's life.
// postScriptName() puts in every name it reads from a font, so a font chosen in a
// font dialog is always found again, whatever its name looks like.
QHash<QString, FontFace> &faceCache()
{
    static QHash<QString, FontFace> cache;      // made once, the first time
    return cache;
}

}  // namespace

FontFace FontCatalog::resolve(const QString &postScriptName)
{
    QHash<QString, FontFace> &cache = faceCache();
    if (auto it = cache.constFind(postScriptName); it != cache.constEnd())
        return it.value();

    // "Family-Style": the family before the hyphen, the style after it.
    const qsizetype dash = postScriptName.indexOf('-');
    const QString base = dash >= 0 ? postScriptName.left(dash) : postScriptName;
    const QString style = dash >= 0 ? postScriptName.mid(dash + 1).toLower() : QString();

    FontFace face;
    face.bold = style.contains("bold") || style.contains("black") || style.contains("heavy");
    face.italic = style.contains("italic") || style.contains("oblique");

    // An installed family whose name, without its spaces, is the name's first part:
    // "TeXGyreTermes" is "TeX Gyre Termes", "HoeflerText" is "Hoefler Text".
    const QString wanted = squeezed(base);
    // Latin Modern goes by "LM Roman 10" on some systems and "Latin Modern Roman" on
    // others; TX always asks for the second, which works everywhere.
    if (wanted.startsWith("lmroman"))
        face.family = "Latin Modern Roman";
    // Failing that, the family with the longest name that starts the PostScript
    // name: "TimesNewRomanPSMT" is "Times New Roman", "ArialMT" is "Arial".
    QString longest;
    for (const QString &family : QFontDatabase::families()) {
        if (!face.family.isEmpty())
            break;
        const QString name = squeezed(family);
        if (name == wanted) {
            face.family = family;
            break;
        }
        if (name.size() >= 4 && wanted.startsWith(name) && name.size() > squeezed(longest).size())
            longest = family;
    }
    if (face.family.isEmpty())
        face.family = longest;
    // Names whose family part doesn't spell the family ("LMRoman10" is "Latin Modern
    // Roman"), and fonts that aren't here: the built-in look-alike.
    if (face.family.isEmpty() || !isInstalled(face.family)) {
        const bool latinModern = wanted.startsWith("lmroman");
        face.family = "TeX Gyre Termes";
        for (const LookAlike &l : lookAlikes) {
            if (wanted.startsWith(l.prefix)) {
                face.family = l.family;
                break;
            }
        }
        // Latin Modern's own names are not a substitution.
        face.substituted = !latinModern;
    }
    cache.insert(postScriptName, face);
    return face;
}

// Note what a PostScript name read from a font stands for, and return it.
static QString remember(const QString &name, const QString &family, bool bold, bool italic)
{
    if (!name.isEmpty() && !faceCache().contains(name))
        faceCache().insert(name, FontFace{family, bold, italic, false});
    return name;
}

QString FontCatalog::postScriptName(const QString &family, bool bold, bool italic)
{
    QFont font(family);
    font.setBold(bold);
    font.setItalic(italic);
    if (!isInstalled(family))
        return QString();
    // A family without the face asked for (no bold of its own, say): the system
    // fakes it from another face, whose name would be wrong here. TX's own name then.
    const QFontInfo info(font);
    const bool exact = info.bold() == bold && info.italic() == italic;
    // The OpenType "name" table: a list of records, each a platform, an encoding, a
    // language, a name ID and where the string is. Name ID 6 is the PostScript name.
    const QByteArray name = exact ? QRawFont::fromFont(font).fontTable("name") : QByteArray();
    const int count = u16(name, 2), storage = u16(name, 4);
    for (int i = 0; i < count; ++i) {
        const int record = 6 + 12 * i;
        const int platform = u16(name, record);
        const int nameId = u16(name, record + 6);
        const int length = u16(name, record + 8), offset = u16(name, record + 10);
        if (nameId != 6)
            continue;
        const QByteArray bytes = name.mid(storage + offset, length);
        if (platform == 3 || platform == 0) {        // Windows or Unicode: UTF-16, big-endian
            QString s;
            for (int k = 0; k + 1 < bytes.size(); k += 2)
                s += QChar(u16(bytes, k));
            return remember(s, family, bold, italic);
        }
        return remember(QString::fromLatin1(bytes), family, bold, italic);   // Macintosh: one byte a character
    }
    // No name in the font (or no table to read): a name of TX's own making, in the
    // same "Family-Style" form, which resolve() reads back.
    const QString style = bold && italic ? "BoldItalic" : bold ? "Bold" : italic ? "Italic" : "Regular";
    return remember(QString(family).remove(' ') + "-" + style, family, bold, italic);
}
