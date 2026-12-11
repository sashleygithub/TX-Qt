#include "engine/Hyphenator.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

namespace {

QString readTextFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(file.readAll());
}

}  // namespace

Hyphenator::Hyphenator(const QString &texSource, const QString &userFile)
    : m_userFile(userFile)
{
    read(texSource, false);
    if (!userFile.isEmpty())
        read(readTextFile(userFile), true);
}

Hyphenator &Hyphenator::shared()
{
    // C++ idiom: a `static` local is made once, the first time this line runs (and
    // safely, even with threads), like dispatch_once or Swift's static let.
    static Hyphenator hyphenator(bundledSource(), userExceptionsPath());
    return hyphenator;
}

QString Hyphenator::bundledSource()
{
    // ":/" is a Qt resource: a file compiled into the program (see src/CMakeLists.txt).
    return readTextFile(":/hyphen.tex");
}

QString Hyphenator::userExceptionsPath()
{
    // ~/Library/Application Support/TX on the Mac, ~/.local/share/TX on Linux,
    // %APPDATA%\TX on Windows.
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty())
        return QString();
    return dir + "/Hyphenation Exceptions.txt";
}

// \patterns{...} and \hyphenation{...} from a TeX file (or, for the user's file, words
// one per line). % starts a comment, as in TeX.
void Hyphenator::read(const QString &source, bool userList)
{
    static const QRegularExpression blanks("[ \\t]+");
    bool inPatterns = false, inExceptions = userList;
    const QStringList lines = source.split('\n');
    for (QString line : lines) {                       // a copy of each line, so it can be changed
        const qsizetype percent = line.indexOf('%');
        if (percent >= 0)
            line.truncate(percent);
        const QStringList tokens = line.split(blanks, Qt::SkipEmptyParts);
        for (QString token : tokens) {
            token = token.trimmed();
            if (token.startsWith("\\patterns{")) {
                inPatterns = true;
                token.remove(0, int(strlen("\\patterns{")));
            }
            if (token.startsWith("\\hyphenation{")) {
                inExceptions = true;
                token.remove(0, int(strlen("\\hyphenation{")));
            }
            bool closes = false;
            if (token.endsWith('}')) {
                closes = true;
                token.chop(1);
            }
            if (!token.isEmpty()) {
                if (inPatterns)
                    addPattern(token);
                else if (inExceptions)
                    addException(token, userList);
            }
            if (closes && !userList)
                inPatterns = inExceptions = false;
        }
    }
}

// "4z1z2" is the letters "zz" with the digits 4, 1 and 2 before, between and after them.
void Hyphenator::addPattern(const QString &pattern)
{
    QString letters;
    QByteArray digits(1, 0);
    for (QChar ch : pattern) {
        if (ch >= '0' && ch <= '9') {
            digits[digits.size() - 1] = char(ch.unicode() - '0');
        } else {
            letters += ch;
            digits.append(char(0));
        }
    }
    m_patterns.insert(letters, digits);
    m_longestPattern = std::max(m_longestPattern, int(letters.size()));
}

// "ta-ble": the word "table", with a hyphen allowed after its 2nd letter.
void Hyphenator::addException(const QString &entry, bool user)
{
    QString word;
    QList<int> places;
    for (QChar ch : entry) {
        if (ch == '-')
            places.append(int(word.size()));
        else
            word += ch;
    }
    const QString key = lowercased(word);
    if (user)
        m_userExceptions.insert(key, places);
    else
        m_texExceptions.insert(key, places);
    m_cache.remove(key);
}

QString Hyphenator::lowercased(const QString &word)
{
    QString result = word;
    for (QChar &ch : result)                // QChar & : a reference, so this changes `result` itself
        ch = ch.toLower();                  // QChar::toLower is one character for one, as lc_code
    return result;
}

QList<int> Hyphenator::hyphens(const QString &word)
{
    const QString hc = lowercased(word);
    const int n = int(hc.size());
    if (n < leftHyphenMin + rightHyphenMin)
        return {};
    // C++ idiom: `auto it = ...find(...)` gives an iterator, a kind of pointer into the
    // table; end() means "not found".
    if (auto it = m_cache.constFind(hc); it != m_cache.constEnd())
        return it.value();

    QByteArray hyf(n + 1, 0);               // hyf[j]: the place after letter j
    const QList<int> *exception = nullptr;
    if (auto it = m_userExceptions.constFind(hc); it != m_userExceptions.constEnd())
        exception = &it.value();
    else if (auto it2 = m_texExceptions.constFind(hc); it2 != m_texExceptions.constEnd())
        exception = &it2.value();

    if (exception) {
        for (int j : *exception)
            if (j >= 0 && j <= n)
                hyf[j] = 1;
    } else {
        // Every piece of ".word." that is a pattern (section 923).
        const QString s = "." + hc + ".";
        const int len = int(s.size());
        for (int i = 0; i < len; ++i) {
            for (int j = i; j < std::min(len, i + m_longestPattern); ++j) {
                auto found = m_patterns.constFind(s.mid(i, j - i + 1));
                if (found == m_patterns.constEnd())
                    continue;
                // digits[d] is the place before the piece's letter d, which is after
                // letter (i + d - 1) of the word (s[0] is the dot).
                const QByteArray &digits = found.value();
                for (int d = 0; d < digits.size(); ++d) {
                    const int k = i + d - 1;
                    if (k >= 0 && k <= n && digits[d] > hyf[k])
                        hyf[k] = digits[d];
                }
            }
        }
    }

    // Not too near the ends (section 923, "found:").
    QList<int> result;
    for (int j = leftHyphenMin; j <= n - rightHyphenMin; ++j)
        if (hyf[j] % 2 == 1)
            result.append(j);
    m_cache.insert(hc, result);
    return result;
}

void Hyphenator::setException(const QString &word, const std::optional<QList<int>> &places)
{
    const QString key = lowercased(word);
    if (places)
        m_userExceptions.insert(key, *places);
    else
        m_userExceptions.remove(key);
    m_cache.clear();
    save();
}

QString Hyphenator::spelled(const QString &word, const QList<int> &places)
{
    QString result;
    for (int i = 0; i < word.size(); ++i) {
        if (i > 0 && places.contains(i))
            result += '-';
        result += word[i];
    }
    return result;
}

void Hyphenator::save() const
{
    if (m_userFile.isEmpty())
        return;
    QString text = "% TX's hyphenation exceptions, used in every document. One word per line,\n"
                   "% with a hyphen wherever it may be broken (a word with none is never broken).\n";
    QStringList keys = m_userExceptions.keys();
    keys.sort();
    for (const QString &key : keys)
        text += spelled(key, m_userExceptions.value(key)) + "\n";

    QDir().mkpath(QFileInfo(m_userFile).absolutePath());
    // QSaveFile writes to a temporary file and renames it at commit(), so a crash
    // never leaves half a file (Swift's write(atomically: true)).
    QSaveFile file(m_userFile);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        file.write(text.toUtf8());
        file.commit();
    }
}
