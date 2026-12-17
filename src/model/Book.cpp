#include "model/Book.h"

#include "model/TeXQuotes.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace Book {

bool isBookFile(const QString &path)
{
    return !path.isEmpty() && QFileInfo(path).completeBaseName().compare("book", Qt::CaseInsensitive) == 0;
}

std::optional<QString> fileName(const QString &line, const QString &folder)
{
    for (const QString &name : {line, line + ".tx"}) {
        if (QFileInfo(QDir(folder).filePath(name)).isFile())
            return name;
    }
    return std::nullopt;
}

QString pathFor(const QString &file, const QString &bookFile)
{
    const QString full = QDir::cleanPath(QFileInfo(file).absoluteFilePath());
    if (bookFile.isEmpty())
        return full;
    const QString folder = QDir::cleanPath(QFileInfo(bookFile).absolutePath());
    const QString prefix = folder.endsWith('/') ? folder : folder + '/';
    return full.startsWith(prefix) ? full.mid(prefix.size()) : full;
}

std::optional<Chapter> load(const QString &path)
{
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly))
        return std::nullopt;
    std::optional<TXFile> file = TXFile::fromBytes(in.readAll());
    if (!file)
        return std::nullopt;
    TeXQuotes::convert(*file);
    return Chapter{file->text, file->paragraphs, file->styles};
}

namespace {

// One paragraph's text and its characters' styles (one per UTF-16 unit).
struct Piece {
    QString text;
    CharStyles styles;
};

// A text's paragraphs, each with its characters' styles (the "\n" between them left out).
QList<Piece> split(const QString &text, const CharStyles &styles)
{
    QList<Piece> pieces{Piece()};
    for (int i = 0; i < text.size(); ++i) {
        if (text[i] == '\n') {
            pieces.append(Piece());
        } else {
            pieces.last().text += text[i];
            pieces.last().styles.append(styles.value(i));     // value(): nothing past the end
        }
    }
    return pieces;
}

}  // namespace

Assembled assemble(const QString &list, const DocumentSettings &settings,
                   const std::function<std::optional<Chapter>(const QString &line)> &load)
{
    Assembled result;
    TXFile &book = result.file;
    book.settings = settings;
    QList<Piece> pieces;
    int firstChapter = -1;                 // the paragraph the first chapter file starts with
    for (const QString &raw : list.split('\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        if (line == contentsLine || line == indexLine) {
            ParagraphOverrides o;
            if (line == contentsLine) {
                o.contents = true;
                o.pageBreakBefore = PageBreak::LeaveSpace;     // the contents start a page
            } else {
                o.printIndex = true;
            }
            pieces.append(Piece());
            book.paragraphs.append(o);
            continue;
        }
        const std::optional<Chapter> chapter = load(line);
        if (!chapter) {
            result.missing.append(line);
            continue;
        }
        const int start = int(book.paragraphs.size());
        const QList<Piece> parts = split(chapter->text, chapter->styles);
        bool hasChapter = false;
        for (int q = 0; q < parts.size(); ++q) {
            ParagraphStyle o = chapter->paragraphs.value(q);
            if (q == 0) {
                if (!o)
                    o = ParagraphOverrides();
                o->include = line;                          // a new page, as \include clears it
            }
            // A numbered chapter: an unnumbered one (a preface) is still front matter.
            hasChapter = hasChapter || (o && o->heading == HeadingStyle::firstSection && o->unnumbered != true);
            pieces.append(parts[q]);
            book.paragraphs.append(o);
        }
        if (firstChapter < 0 && hasChapter)
            firstChapter = start;
    }
    // The paragraphs joined, with a "\n" (with no style) between each two.
    for (int i = 0; i < pieces.size(); ++i) {
        if (i > 0) {
            book.text += '\n';
            book.styles.append(CharStyle());
        }
        book.text += pieces[i].text;
        book.styles += pieces[i].styles;
    }
    bool hasMainMatter = false;
    for (const ParagraphStyle &o : book.paragraphs)
        hasMainMatter = hasMainMatter || (o && o->mainMatter == true);
    if (firstChapter >= 0 && !hasMainMatter)
        book.paragraphs[firstChapter]->mainMatter = true;
    return result;
}

DocumentSettings bookSettings(DocumentSettings settings, bool hasMainMatter)
{
    settings.mirrorMargins = true;
    HeadersFooters &headers = settings.headers;
    if (!headers.twoSided) {
        // Left pages: the right pages' parts, mirrored (as the Headers and Footers
        // dialog starts them).
        const QStringList r = headers.parts;
        const CharStyles st = headers.styles;
        if (r.size() >= 6)
            headers.leftParts = {r[2], r[1], r[0], r[5], r[4], r[3]};
        if (st.size() >= 6)
            headers.leftStyles = {st[2], st[1], st[0], st[5], st[4], st[3]};
        headers.twoSided = true;
    }
    if (hasMainMatter)
        headers.roman = true;
    return settings;
}

std::optional<int> chaptersBefore(const QString &file)
{
    const QFileInfo me(file);
    const QDir folder = me.absoluteDir();
    const QString mine = me.canonicalFilePath();
    QStringList names = folder.entryList(QDir::Files, QDir::Name);
    for (const QString &name : names) {
        const QString bookPath = folder.filePath(name);
        if (!isBookFile(bookPath) || QFileInfo(bookPath).suffix().toLower() != "tx"
            || QFileInfo(bookPath).canonicalFilePath() == mine)
            continue;
        const std::optional<Chapter> list = load(bookPath);
        if (!list)
            continue;
        int count = 0;
        for (const QString &raw : list->text.split('\n')) {
            const QString line = raw.trimmed();
            if (line.isEmpty() || line == contentsLine || line == indexLine)
                continue;
            const std::optional<QString> found = fileName(line, folder.path());
            if (!found)
                continue;
            if (QFileInfo(folder.filePath(*found)).canonicalFilePath() == mine)
                return count;
            if (const std::optional<Chapter> chapter = load(folder.filePath(*found)); chapter) {
                for (const ParagraphStyle &o : chapter->paragraphs)
                    if (o && o->heading == HeadingStyle::firstSection && o->unnumbered != true && o->book != true)
                        ++count;
            }
        }
    }
    return std::nullopt;
}

}  // namespace Book
