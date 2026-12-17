#include "layout/LaTeXExport.h"

#include "layout/FontCatalog.h"
#include "model/Math.h"

#include <QHash>
#include <QStringList>

#include <cmath>
#include <initializer_list>

namespace LaTeXExport {

namespace {

// TX's own characters in the text (TextEditor.cpp names them the same way).
constexpr char16_t fill = 0xE000, newline = 0xE001, lineBreak = 0xE002, hbox = 0xE003, indexMark = 0xE004,
                   footnoteMark = 0xE005, marginMark = 0xE006, mathMark = 0xE007, tie = 0x00A0,
                   controlSpace = 0x2004;

// A number as LaTeX wants it: no more decimals than needed (1.5, 12, -0.1667).
QString number(double value)
{
    QString s = QString::number(value, 'f', 4);
    while (s.contains('.') && s.endsWith('0'))
        s.chop(1);
    if (s.endsWith('.'))
        s.chop(1);
    return s == "-0" ? QString("0") : s;
}

// TX keeps raises and kerns in ems of the type, 65536 to the em.
QString ems(Scaled e)
{
    return number(e / 65536.0) + "em";
}

// A font LaTeX can always find (TeX Live and MiKTeX have the TeX Gyre fonts), to stand
// in for one that may be missing: a Mac font at overleaf.com, say. Chosen by look.
QString standIn(const QString &family)
{
    const QString f = family.toLower();
    auto has = [&f](std::initializer_list<const char *> names) {   // C++: a list in braces, as in C's arrays
        for (const char *n : names)
            if (f.contains(QLatin1String(n)))
                return true;
        return false;
    };
    if (has({"courier", "menlo", "monaco", "consolas", "mono", "cursor"}))
        return "TeX Gyre Cursor";
    if (has({"palatino", "pagella", "antiqua"}))
        return "TeX Gyre Pagella";
    if (has({"helvetica", "arial", "optima", "gill", "avenir", "futura", "verdana", "tahoma", "sans",
             "heros", "myriad", "lucida grande", "segoe"}))
        return "TeX Gyre Heros";
    if (has({"bookman", "bonum"}))
        return "TeX Gyre Bonum";
    if (has({"century", "schoolbook", "schola"}))
        return "TeX Gyre Schola";
    return "TeX Gyre Termes";
}

// A font every TeX distribution has (TeX Gyre, Latin Modern), as fontspec loads it by
// its files: XeLaTeX finds these only by file name, LuaLaTeX either way. Empty for
// any other font.
QString fontFiles(const QString &family)
{
    static const QHash<QString, QString> stems = {
        {"TeX Gyre Termes", "texgyretermes"}, {"TeX Gyre Pagella", "texgyrepagella"},
        {"TeX Gyre Heros", "texgyreheros"},   {"TeX Gyre Cursor", "texgyrecursor"},
        {"TeX Gyre Bonum", "texgyrebonum"},   {"TeX Gyre Schola", "texgyreschola"},
        {"TeX Gyre Adventor", "texgyreadventor"},
        {"Latin Modern Roman", "lmroman10"},  {"Latin Modern Sans", "lmsans10"},
    };
    const QString stem = stems.value(family);
    if (stem.isEmpty())
        return {};
    return "{" + stem + "}[Extension=.otf, UprightFont=*-regular, BoldFont=*-bold, ItalicFont=*-italic, "
           "BoldItalicFont=*-bolditalic]";
}

// TX's math fonts (MathFont::forTextFamily): Termes Math with Termes and Times,
// Pagella Math with Pagella and Palatino, Latin Modern Math with the rest. By file
// name, as above.
QString mathFontFor(const QString &family)
{
    if (family.contains("Termes", Qt::CaseInsensitive) || family.contains("Times", Qt::CaseInsensitive))
        return "texgyretermes-math.otf";
    if (family.contains("Pagella", Qt::CaseInsensitive) || family.contains("Palatino", Qt::CaseInsensitive))
        return "texgyrepagella-math.otf";
    return "latinmodern-math.otf";
}

// The standard classes' sizes and their line spacing (size10.clo, size11.clo, size12.clo).
struct ClassSize { int points; double baseline; };
const ClassSize classSizes[] = {{10, 12}, {11, 13.6}, {12, 14.5}};

// makeindex's own special characters in an entry, quoted with ".
QString indexQuoted(const QString &s)
{
    QString out;
    for (QChar c : s) {
        if (c == '"' || c == '@' || c == '!' || c == '|')
            out += '"';
        out += c;
    }
    return out;
}

// The n-th font family's command: \TXfontA ... \TXfontZ, then \TXfontAA, \TXfontAB...
// (a TeX command's name is all letters).
QString fontMacro(int n)
{
    QString letters;
    for (int k = n;; k = k / 26 - 1) {
        letters.prepend(QChar('A' + k % 26));
        if (k < 26)
            break;
    }
    return "\\TXfont" + letters;
}

class Writer
{
public:
    Writer(const TXFile &file, const Options &options)
        : m_file(file), m_options(options), m_settings(file.settings) {}

    QString write();

private:
    // What inlineText leaves out: notes and index entries, which can't go everywhere
    // a heading's title goes (the contents, the running heads).
    enum Skip { None = 0, Notes = 1, IndexEntries = 2 };

    enum class Kind { Ordinary, Display, Other };   // how a paragraph joins its neighbors

    QString body();
    QString paragraph(int p, int start, int end, Kind &kind);
    QString heading(int level, const ParagraphOverrides &o, int start, int end);
    QString paragraphSettings(const ParagraphOverrides &o);
    QString inlineText(const QString &text, const CharStyles &styles, int from, int to, int skip = None);
    QString characters(const QString &text, const CharStyles &styles, int from, int to, int skip);
    QString logoAt(const QString &text, const CharStyles &styles, int i, int to, int &length);
    QString styled(const CharStyle &style, const QString &inner);
    QString indexCommand(const CharacterOverrides &o);
    QString noteText(const Footnote &note);
    QString fontCommand(const QString &postScriptName);
    QString alignment(Alignment a);
    QString part(const QString &text, const CharStyle &style);
    QString preamble();
    QString headersAndFooters();

    Scaled lineSpacing(const DocumentSettings &s) const
    {
        return s.lineSpacing > 0 ? s.lineSpacing : DocumentSettings::defaultLineSpacing(s.fontSize);
    }
    QString fontSize(Scaled size, Scaled spacing) const
    {
        return "\\fontsize{" + points(size) + "}{" + points(spacing) + "}\\selectfont ";
    }

    const TXFile &m_file;
    const Options m_options;
    const DocumentSettings &m_settings;
    bool m_hasChapters = false;
    bool m_hasMainMatter = false;
    // What the body uses, so the preamble loads only the packages it needs.
    bool m_ulem = false, m_lettrine = false, m_index = false, m_printIndex = false, m_scaled = false,
         m_txLogo = false, m_marginNotes = false;
    QStringList m_alignments;            // the \TX... alignment commands used
    QStringList m_fontFamilies;          // \TXfontA is the first, \TXfontB the second...
};

QString Writer::write()
{
    for (const ParagraphStyle &o : m_file.paragraphs) {
        m_hasChapters = m_hasChapters || (o && o->heading == HeadingStyle::firstSection);
        m_hasMainMatter = m_hasMainMatter || (o && o->mainMatter == true);
    }
    const QString text = body();         // first, to learn what the preamble needs
    return preamble() + "\\begin{document}\n" + text + "\n\\end{document}\n";
}

// MARK: - The body

QString Writer::body()
{
    QString out;
    const HeadersFooters &h = m_settings.headers;
    if (m_options.book && m_hasMainMatter)
        out += "\\frontmatter\n";
    if (!m_options.book) {               // a book's \frontmatter numbers its pages in roman
        if (h.roman)
            out += "\\pagenumbering{roman}\n";
        const int first = h.firstNumber - (h.firstPage - 1);      // the first page's number
        if (first != 1)
            out += "\\setcounter{page}{" + QString::number(first) + "}\n";
    }
    if (h.firstPage > 1)
        out += "\\thispagestyle{empty}\n";
    const int columns = m_settings.columns.count;
    if (columns > 1)
        out += "\\begin{multicols}{" + QString::number(columns) + "}\n";
    out += "\n";

    const QString &text = m_file.text;
    Kind previous = Kind::Other;
    int start = 0;
    for (int p = 0;; ++p) {
        int end = int(text.indexOf('\n', start));
        if (end < 0)
            end = int(text.size());
        Kind kind = Kind::Other;
        const QString chunk = paragraph(p, start, end, kind);
        if (!chunk.isEmpty()) {
            // A displayed formula belongs to the paragraph around it, as TeX sets it:
            // no blank line before it or after it, so the text after it isn't indented.
            const bool join = (kind == Kind::Display && previous == Kind::Ordinary)
                              || (previous == Kind::Display && kind == Kind::Ordinary);
            if (p > 0)
                out += join ? "\n" : "\n\n";
            out += chunk;
            previous = kind;
        }
        if (end >= text.size())
            break;
        start = end + 1;
    }
    out += "\n";
    if (columns > 1)
        out += "\\end{multicols}\n";
    return out;
}

QString Writer::paragraph(int p, int start, int end, Kind &kind)
{
    const ParagraphStyle &o = m_file.paragraphs.value(p);   // value(): nothing past the end
    kind = Kind::Other;
    if (o && o->contents == true)
        return "\\tableofcontents";
    if (o && o->printIndex == true) {
        m_index = m_printIndex = true;
        return "\\printindex";
    }

    QString before;
    const bool chapter = o && o->heading == HeadingStyle::firstSection;
    if (o) {
        // A book's file starts a new page, as \include does; a chapter starts one itself.
        // (Its running heads start empty: a colophon isn't part of the index before it.)
        if (o->include && p > 0 && !chapter)
            before += m_options.book ? "\\clearpage\n\\markboth{}{}\n" : "\\clearpage\n";
        if (o->mainMatter == true && m_options.book)
            before += "\\mainmatter\n";
        if (o->pageBreakBefore) {
            switch (*o->pageBreakBefore) {
            case PageBreak::LeaveSpace: before += "\\newpage\n"; break;
            case PageBreak::FillPage:   before += "\\pagebreak\n"; break;
            case PageBreak::Column:     before += m_settings.columns.count > 1 ? "\\columnbreak\n" : "\\newpage\n"; break;
            }
        }
        // \vspace*: kept at the top of a page, where TeX would drop a plain \vfill.
        if (o->vfillBefore == true)
            before += "\\vspace*{\\fill}\n";
        if (o->vboxBefore)
            before += "\\vspace*{" + points(*o->vboxBefore) + "}\n";
    }

    // \thispagestyle after a heading: \chapter sets its page's style itself.
    const QString bare = o && o->plainPage == true ? "\n\\thispagestyle{empty}" : "";
    if (o && o->heading)
        return before + heading(*o->heading, *o, start, end) + bare;
    if (!bare.isEmpty())
        before += bare.mid(1) + "\n";

    const QString &text = m_file.text;
    const CharStyles &styles = m_file.styles;

    // A displayed formula, alone in its paragraph.
    if (end - start == 1 && text[start] == QChar(mathMark)) {
        const CharStyle &st = styles.value(start);
        if (st && st->math && st->math->display) {
            kind = before.isEmpty() ? Kind::Display : Kind::Other;
            return before + "\\[ " + st->math->toTeX() + " \\]";
        }
    }

    QString words;
    int from = start;
    if (o && o->dropCapLines && *o->dropCapLines > 1 && end > start && text[start].isLetter()) {
        m_lettrine = true;
        words += "\\lettrine[lines=" + QString::number(*o->dropCapLines) + "]{" + escaped(QString(text[start])) + "}{}";
        ++from;
    }
    words += inlineText(text, styles, from, end);
    if (words.isEmpty())
        words = "\\mbox{}";              // an empty paragraph: an empty line, as TX shows it

    const QString settings = o ? paragraphSettings(*o) : QString();
    if (!settings.isEmpty())
        return before + "{" + settings + "\n" + words + "\\par}";
    if (before.isEmpty())
        kind = Kind::Ordinary;
    return before + words;
}

// Headings: chapter to subsubsection as LaTeX's own (a book's "Book 2" as \part), and
// headings 1 to 3 as large bold lines.
QString Writer::heading(int level, const ParagraphOverrides &o, int start, int end)
{
    const QString &text = m_file.text;
    const CharStyles &styles = m_file.styles;
    const QString full = inlineText(text, styles, start, end, IndexEntries);
    const QString title = inlineText(text, styles, start, end, IndexEntries | Notes);
    QString entries;                     // index entries in the heading go after it
    for (int i = start; i < end; ++i) {
        const CharStyle &st = styles.value(i);
        if (text[i] == QChar(indexMark) && st && st->indexEntry)
            entries += indexCommand(*st);
    }
    const HeadingStyle style = m_settings.headings.value(level - 1);

    if (!HeadingStyle::isSection(level)) {
        const Scaled size = style.font && style.font->fontSize ? *style.font->fontSize
                                                              : HeadingStyle::defaultSize(level, m_settings.fontSize);
        const Scaled spacing = HeadingStyle::lineSpacing(size, m_settings.fontSize, lineSpacing(m_settings));
        const bool bold = !(style.font && style.font->bold == false);
        return "\\par\\addvspace{\\bigskipamount}\n{" + alignment(style.alignment.value_or(HeadingStyle::defaultAlignment(level)))
               + "\\parindent=0pt " + fontSize(size, spacing) + (bold ? "\\bfseries " : "") + full
               + "\\par}\\nobreak\\smallskip" + entries;
    }

    static const char *const commands[] = {"chapter", "section", "subsection", "subsubsection"};
    const bool isPart = o.book == true;
    const QString command = isPart ? QString("part") : QString(commands[level - HeadingStyle::firstSection]);
    const bool unnumbered = o.unnumbered == true || style.numbered == false;
    QString out = "\\" + command + (unnumbered ? "*" : "");
    if (full != title)                   // a footnote in the title: not in the contents
        out += "[" + title + "]";
    out += "{" + full + "}";
    // TX lists unnumbered chapters in the contents, and they set the running heads.
    if (unnumbered && (isPart || level == HeadingStyle::firstSection)) {
        out += "\n\\addcontentsline{toc}{" + command + "}{" + title + "}";
        if (!isPart)
            out += "\n\\markboth{" + title + "}{" + title + "}";
    }
    return out + entries;
}

QString Writer::alignment(Alignment a)
{
    QString name;
    switch (a) {
    case Alignment::Justified:     name = "\\TXjustified"; break;
    case Alignment::RaggedRight:   name = "\\TXraggedright"; break;
    case Alignment::RaggedLeft:    name = "\\TXraggedleft"; break;
    case Alignment::Centered:
    case Alignment::CenteredEqual: name = "\\TXcentered"; break;
    }
    if (!m_alignments.contains(name))
        m_alignments.append(name);
    return name;
}

// A paragraph's own settings, as TeX's parameters set inside a group: { ... \par}.
QString Writer::paragraphSettings(const ParagraphOverrides &o)
{
    const DocumentSettings s = m_settings.applying(o);
    QString out;
    // The alignment sets \leftskip and \rightskip, so the indents are added after it,
    // and \parindent is set again (LaTeX's \centering clears it; TX's commands don't,
    // but the paragraph's own setting wins either way).
    if (o.alignment || o.leftIndent || o.rightIndent) {
        out += alignment(s.alignment);
        if (s.leftIndent)
            out += "\\advance\\leftskip " + points(s.leftIndent) + " ";
        if (s.rightIndent)
            out += "\\advance\\rightskip " + points(s.rightIndent) + " ";
    }
    if (o.alignment || o.leftIndent || o.rightIndent || o.firstLineIndent)
        out += "\\parindent=" + points(s.firstLineIndent) + " ";
    if (o.hangingIndent)
        out += "\\hangindent=" + points(*o.hangingIndent) + " \\hangafter=1 ";
    if (o.fontName && *o.fontName != m_settings.fontName)
        out += fontCommand(*o.fontName);
    if (o.fontName || o.fontSize || o.lineSpacing)
        out += fontSize(s.fontSize, lineSpacing(s));
    if (o.paragraphSpacing)
        out += "\\parskip=" + points(*o.paragraphSpacing) + " ";
    if (o.frenchSpacing)
        out += *o.frenchSpacing ? "\\frenchspacing " : "\\nonfrenchspacing ";
    if (o.hfuzz)
        out += "\\hfuzz=" + points(*o.hfuzz) + " ";
    return out.trimmed();
}

// MARK: - Characters

// Runs of characters that look alike (font, size, bold, italic, caps, lines), each
// wrapped in LaTeX's commands for that look.
QString Writer::inlineText(const QString &text, const CharStyles &styles, int from, int to, int skip)
{
    // Raises, kerns and marks don't count: a logo's letters stay in one run.
    auto look = [](const CharStyle &style) -> QString {
        const CharacterOverrides none;
        const CharacterOverrides *st = style ? &*style : &none;   // C idiom: a pointer to one or the other
        QStringList k;
        k << st->fontName.value_or("") << QString::number(st->fontSize.value_or(0))
          << QString::number(st->bold ? int(*st->bold) : -1) << QString::number(st->italic ? int(*st->italic) : -1)
          << QString::number(st->caps ? int(*st->caps) : -1) << QString::number(st->underline.value_or(false))
          << QString::number(st->strikethrough.value_or(false));
        return k.join('|');
    };
    QString out;
    int i = from;
    while (i < to) {
        const QString key = look(styles.value(i));
        int j = i + 1;
        while (j < to && look(styles.value(j)) == key)
            ++j;
        const QString inner = characters(text, styles, i, j, skip);
        out += inner.isEmpty() ? inner : styled(styles.value(i), inner);
        i = j;
    }
    return out;
}

QString Writer::characters(const QString &text, const CharStyles &styles, int from, int to, int skip)
{
    QString out;
    for (int i = from; i < to; ++i) {
        int length = 0;
        const QString logo = logoAt(text, styles, i, to, length);
        if (!logo.isEmpty()) {
            out += logo;
            i += length - 1;
            continue;
        }
        const char16_t c = text[i].unicode();
        const CharStyle &st = styles.value(i);
        QString s;
        switch (c) {
        case fill:         s = "\\hfill{}"; break;
        case newline:      s = "\\newline{}"; break;
        case lineBreak:    s = "\\linebreak{}"; break;
        case tie:          s = "~"; break;
        case controlSpace: s = "\\ "; break;
        case hbox:
            if (st && st->boxWidth)
                s = "\\hbox to " + points(*st->boxWidth) + "{\\hfil}";
            break;
        case indexMark:
            if (st && st->indexEntry && !(skip & IndexEntries))
                s = indexCommand(*st);
            break;
        case footnoteMark:
            if (st && st->footnote && !(skip & Notes))
                s = "\\footnote{" + noteText(*st->footnote) + "}";
            break;
        case marginMark:
            if (st && st->marginNote && !(skip & Notes)) {
                m_marginNotes = true;
                s = "\\marginpar{" + noteText(*st->marginNote) + "}";
            }
            break;
        case mathMark:
            if (st && st->math)
                s = st->math->display ? "\\[ " + st->math->toTeX() + " \\]" : "$" + st->math->toTeX() + "$";
            break;
        default:
            if (c >= 0xE000 && c <= 0xF8FF)          // another of TX's marks: nothing to print
                break;
            s = escaped(QString(text[i]));
        }
        if (st && !s.isEmpty()) {
            if (st->relativeSize && *st->relativeSize != 65536) {
                m_scaled = true;
                s = "\\TXscaled{" + number(*st->relativeSize / 65536.0) + "}{" + s + "}";
            }
            if (st->raise && *st->raise)
                s = "\\raisebox{" + ems(*st->raise) + "}{" + s + "}";
            if (st->kern && *st->kern)
                s += "\\kern" + ems(*st->kern) + " ";
        }
        out += s;
    }
    return out;
}

// The logos as TX's Insert Logo makes them (letters lowered, raised and moved
// closer): LaTeX's own \TeX and \LaTeX, and \TX, defined in the preamble.
QString Writer::logoAt(const QString &text, const CharStyles &styles, int i, int to, int &length)
{
    auto is = [&](int k, char letter) { return k < to && text[k] == QChar(letter); };
    auto kern = [&](int k) { const CharStyle &st = styles.value(k); return st && st->kern ? *st->kern : 0; };
    auto raise = [&](int k) { const CharStyle &st = styles.value(k); return st && st->raise ? *st->raise : 0; };
    if (is(i, 'L') && kern(i) < 0 && is(i + 1, 'A') && raise(i + 1) > 0 && is(i + 2, 'T') && kern(i + 2) < 0
        && is(i + 3, 'E') && raise(i + 3) < 0 && is(i + 4, 'X')) {
        length = 5;
        return "\\LaTeX{}";
    }
    if (is(i, 'T') && kern(i) < 0 && is(i + 1, 'E') && raise(i + 1) < 0 && is(i + 2, 'X')) {
        length = 3;
        return "\\TeX{}";
    }
    if (is(i, 'T') && kern(i) < 0 && is(i + 1, 'X') && raise(i + 1) < 0) {
        length = 2;
        m_txLogo = true;
        return "\\TX{}";
    }
    return {};
}

QString Writer::styled(const CharStyle &st, const QString &inner)
{
    if (!st)
        return inner;
    QString s = inner;
    if (st->caps) {
        switch (*st->caps) {
        case Caps::SmallCaps:    s = "\\textsc{" + s + "}"; break;
        case Caps::AllSmallCaps: s = "\\textsc{\\MakeLowercase{" + s + "}}"; break;
        case Caps::Normal:       s = "\\textulc{" + s + "}"; break;
        }
    }
    if (st->italic)
        s = (*st->italic ? "\\textit{" : "\\textup{") + s + "}";
    if (st->bold)
        s = (*st->bold ? "\\textbf{" : "\\textmd{") + s + "}";
    if (st->fontName || st->fontSize) {
        QString font;
        if (st->fontName)
            font += fontCommand(*st->fontName);
        if (st->fontSize)
            font += fontSize(*st->fontSize, Scaled(std::llround(*st->fontSize * 1.2)));
        s = "{" + font + s + "}";
    }
    if (st->underline == true) {
        m_ulem = true;
        s = "\\uline{" + s + "}";
    }
    if (st->strikethrough == true) {
        m_ulem = true;
        s = "\\sout{" + s + "}";
    }
    return s;
}

// \index{entry!subentry}, with the place in alphabetical order (Sort as) before an @.
QString Writer::indexCommand(const CharacterOverrides &o)
{
    m_index = true;
    QStringList levels;
    const QStringList &entry = *o.indexEntry;
    for (int k = 0; k < entry.size(); ++k) {
        const QString shown = indexQuoted(escaped(entry[k]));
        QString key;
        if (k == 0 && o.indexSortAs && !o.indexSortAs->trimmed().isEmpty())
            key = o.indexSortAs->trimmed();
        else if (escaped(entry[k]) != entry[k])
            key = entry[k];              // sorted by its letters, not by LaTeX's \_ and the like
        levels << (key.isEmpty() ? shown : indexQuoted(key) + "@" + shown);
    }
    return "\\index{" + levels.join('!') + "}";
}

QString Writer::noteText(const Footnote &note)
{
    QStringList paragraphs;
    int start = 0;
    for (const QString &piece : note.text.split('\n')) {
        paragraphs << inlineText(note.text, note.styles, start, start + int(piece.size()), Notes);
        start += int(piece.size()) + 1;
    }
    return paragraphs.join("\\par ");
}

// A font family, loaded once in the preamble as \TXfontA, \TXfontB...; a bold or
// italic face (Optima-Bold) adds \bfseries or \itshape.
QString Writer::fontCommand(const QString &postScriptName)
{
    const FontFace face = FontCatalog::resolve(postScriptName);
    int n = int(m_fontFamilies.indexOf(face.family));
    if (n < 0) {
        n = int(m_fontFamilies.size());
        m_fontFamilies.append(face.family);
    }
    return fontMacro(n) + (face.bold ? "\\bfseries" : "") + (face.italic ? "\\itshape" : "") + " ";
}

// MARK: - The preamble

QString Writer::part(const QString &text, const CharStyle &style)
{
    // \thepage, \leftmark and \rightmark stay commands; the rest is text.
    static const QStringList marks = {HeadersFooters::pageNumberMark, HeadersFooters::leftMark,
                                      HeadersFooters::rightMark};
    QString out;
    int i = 0;
    while (i < text.size()) {
        bool found = false;
        for (const QString &m : marks) {
            if (text.mid(i, m.size()) == m) {
                out += m + "{}";
                i += int(m.size());
                found = true;
                break;
            }
        }
        if (!found)
            out += escaped(QString(text[i++]));
    }
    return out.isEmpty() ? out : styled(style, out);
}

QString Writer::headersAndFooters()
{
    const HeadersFooters &h = m_settings.headers;
    if (h.isEmpty())
        return "\\pagestyle{empty}\n";
    QString out = "\\usepackage{fancyhdr}\n\\pagestyle{fancy}\n\\fancyhf{}\n"
                  "\\renewcommand{\\headrulewidth}{0pt}\n";
    // TX's \leftmark is the chapter's title and \rightmark the section's, as they are typed.
    if (m_hasChapters)
        out += "\\renewcommand{\\chaptermark}[1]{\\markboth{#1}{}}\n";
    out += "\\renewcommand{\\sectionmark}[1]{\\markright{#1}}\n";
    static const char *const places[] = {"L", "C", "R"};
    QString plain;                       // a chapter's first page: the footers only
    auto add = [&](const QStringList &parts, const CharStyles &styles, const QString &pages) {
        for (int k = 0; k < 6 && k < parts.size(); ++k) {
            const QString t = part(parts[k], styles.value(k));
            if (t.isEmpty())
                continue;
            const QString line = QString(k < 3 ? "\\fancyhead" : "\\fancyfoot") + "[" + places[k % 3] + pages + "]{" + t + "}\n";
            out += line;
            if (k >= 3)
                plain += line;
        }
    };
    if (h.twoSided) {
        add(h.parts, h.styles, "O");     // right pages are the odd ones
        add(h.leftParts, h.leftStyles, "E");
    } else {
        add(h.parts, h.styles, "");
    }
    out += "\\fancypagestyle{plain}{\\fancyhf{}" + QString(plain).replace('\n', "") + "}\n";
    return out;
}

QString Writer::preamble()
{
    const DocumentSettings &s = m_settings;
    QString out;
    // The engine, for TeXShop (TS-program) and TeXworks and others (program).
    out += "% !TEX TS-program = lualatex\n% !TEX program = lualatex\n";
    if (!m_options.title.isEmpty())
        out += "% " + m_options.title + ", exported from TX.\n";
    out += "% Typeset it with LuaLaTeX (or XeLaTeX): on your computer with a TeX distribution\n"
           "% (MacTeX, TeX Live or MiKTeX), or at overleaf.com, choosing LuaLaTeX as the compiler\n"
           "% in the project's menu. LaTeX makes its own line and page breaks, so the pages\n"
           "% won't match TX's exactly.\n";
    if (!s.pageMargins.isEmpty() || !s.pageColumns.isEmpty() || !s.plainPages.isEmpty())
        out += "% Not carried over: the margins, columns and plain pages of single pages.\n";
    out += "\n";

    // The class: a book, a report (with chapters) or an article.
    const double size = s.fontSize / 65536.0;
    const ClassSize *nearest = &classSizes[0];
    for (const ClassSize &c : classSizes)
        if (std::abs(c.points - size) < std::abs(nearest->points - size))
            nearest = &c;
    QStringList options;
    options << QString::number(nearest->points) + "pt";
    const bool twoSided = s.headers.twoSided || s.mirrorMargins;
    if (twoSided)
        options << "twoside";
    if (m_hasChapters)
        options << (s.openAnyPage || !twoSided ? "openany" : "openright");
    const QString cls = m_options.book ? "book" : m_hasChapters ? "report" : "article";
    out += "\\documentclass[" + options.join(',') + "]{" + cls + "}\n";

    // The page.
    QStringList g;
    g << "paperwidth=" + points(s.pageWidth) << "paperheight=" + points(s.pageHeight)
      << "top=" + points(s.marginTop) << "bottom=" + points(s.marginBottom)
      << QString(twoSided ? "inner=" : "left=") + points(s.marginLeft)
      << QString(twoSided ? "outer=" : "right=") + points(s.marginRight);
    if (s.headers.headerDistance)
        g << "headsep=" + points(*s.headers.headerDistance);
    if (s.headers.footerDistance)
        g << "footskip=" + points(*s.headers.footerDistance);
    if (m_marginNotes)
        g << "marginparwidth=" + points(Scaled(s.marginRight * 0.7)) << "marginparsep=" + points(Scaled(s.marginRight * 0.1));
    out += "\\usepackage[" + g.join(",\n  ") + "]{geometry}\n";

    // The fonts.
    const FontFace main = FontCatalog::resolve(s.fontName);
    out += "\\usepackage{amsmath}\n\\usepackage{fontspec}\n\\usepackage{unicode-math}\n";
    // A font the computer may not have (Optima at overleaf.com) is loaded if it's
    // there, else a TeX Gyre font that looks like it.
    auto load = [](const QString &command, const QString &family) {
        const QString files = fontFiles(family);
        if (!files.isEmpty())
            return command + files + "\n";
        return "\\IfFontExistsTF{" + family + "}{" + command + "{" + family + "}}{" + command
               + fontFiles(standIn(family)) + "}\n";
    };
    out += load("\\setmainfont", main.family);
    out += "\\setmathfont{" + mathFontFor(main.family) + "}\n";
    for (int n = 0; n < m_fontFamilies.size(); ++n) {
        out += load("\\newfontfamily" + fontMacro(n), m_fontFamilies[n]);
    }
    const double baseline = lineSpacing(s) / 65536.0;
    if (std::abs(nearest->points - size) > 0.01)
        out += "\\AtBeginDocument{" + fontSize(s.fontSize, lineSpacing(s)).trimmed() + "}\n";
    else if (std::abs(baseline - nearest->baseline) > 0.01)
        out += "\\linespread{" + number(baseline / nearest->baseline) + "}\n";

    // The packages the text needs.
    if (m_ulem)
        out += "\\usepackage[normalem]{ulem}\n";
    if (s.columns.count > 1)
        out += "\\usepackage{multicol}\n\\setlength{\\columnsep}{" + points(s.columns.gap) + "}\n";
    if (m_lettrine)
        out += "\\usepackage{lettrine}\n";
    if (s.hangingPunctuation)
        out += "\\usepackage[protrusion=true,expansion=false]{microtype}\n";
    if (m_index)
        out += QString("\\usepackage{imakeidx}\n\\makeindex") + (m_printIndex ? "[intoc]" : "") + "\n";
    out += headersAndFooters();

    // The paragraphs, as Document Settings sets them.
    out += "\\setlength{\\parindent}{" + points(s.firstLineIndent) + "}\n";
    out += "\\setlength{\\parskip}{" + points(s.paragraphSpacing) + "}\n";
    out += "\\hfuzz=" + points(s.hfuzz) + "\n";
    out += "\\widowpenalty=" + QString::number(s.widowPenalty) + " \\clubpenalty=" + QString::number(s.clubPenalty)
           + " \\brokenpenalty=" + QString::number(s.brokenPenalty) + "\n";
    QString atStart;
    if (s.frenchSpacing)
        atStart += "\\frenchspacing";
    if (s.alignment != Alignment::Justified || s.leftIndent || s.rightIndent) {
        atStart += alignment(s.alignment);
        if (s.leftIndent)
            atStart += "\\advance\\leftskip " + points(s.leftIndent) + " ";
        if (s.rightIndent)
            atStart += "\\advance\\rightskip " + points(s.rightIndent) + " ";
        atStart += "\\parindent=" + points(s.firstLineIndent);
    }
    if (s.hangingIndent)
        atStart += "\\everypar{\\hangindent=" + points(s.hangingIndent) + " \\hangafter=1 }";
    if (!atStart.isEmpty())
        out += "\\AtBeginDocument{" + atStart + "}\n";

    // TX's commands.
    QString commands;
    // Plain TeX's \raggedright (ragged, but hyphenating), rather than LaTeX's.
    if (m_alignments.contains("\\TXjustified"))
        commands += "\\newcommand{\\TXjustified}{\\leftskip=0pt \\rightskip=0pt \\parfillskip=0pt plus 1fil\\relax}\n";
    if (m_alignments.contains("\\TXraggedright"))
        commands += "\\newcommand{\\TXraggedright}{\\leftskip=0pt \\rightskip=0pt plus 2em \\parfillskip=0pt plus 1fil\\relax}\n";
    if (m_alignments.contains("\\TXraggedleft"))
        commands += "\\newcommand{\\TXraggedleft}{\\leftskip=0pt plus 2em \\rightskip=0pt \\parfillskip=0pt\\relax}\n";
    if (m_alignments.contains("\\TXcentered"))
        commands += "\\newcommand{\\TXcentered}{\\leftskip=0pt plus 1fil \\rightskip=0pt plus 1fil \\parfillskip=0pt\\relax}\n";
    if (m_txLogo)
        commands += "\\newcommand{\\TX}{T\\kern-0.1667em\\raisebox{-0.239em}{X}}\n";
    if (m_scaled)
        commands += "\\makeatletter\n\\newcommand{\\TXscaled}[2]{{\\fontsize{\\fpeval{#1*\\f@size}}{\\baselineskip}\\selectfont#2}}\n"
                    "\\makeatother\n";
    if (!commands.isEmpty())
        out += commands;
    return out + "\n";
}

}  // namespace

QString escaped(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (QChar c : text) {
        switch (c.unicode()) {
        case '\\': out += "\\textbackslash{}"; break;
        case '{': case '}': case '#': case '$': case '%': case '&': case '_':
            out += '\\';
            out += c;
            break;
        case '~': out += "\\textasciitilde{}"; break;
        case '^': out += "\\textasciicircum{}"; break;
        default:  out += c;
        }
    }
    return out;
}

QString points(Scaled sp)
{
    return number(sp / 65536.0) + "pt";
}

QString write(const TXFile &file, const Options &options)
{
    Writer writer(file, options);
    return writer.write();
}

}  // namespace LaTeXExport
