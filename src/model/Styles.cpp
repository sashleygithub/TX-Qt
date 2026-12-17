#include "model/Styles.h"

#include "model/Json.h"
#include "model/Math.h"

#include <QJsonArray>
#include <QTextBoundaryFinder>

#include <algorithm>

#include <cmath>

// MARK: - Names in the file

QString capsName(Caps caps)
{
    switch (caps) {
    case Caps::Normal:       return "normal";
    case Caps::SmallCaps:    return "smallCaps";
    case Caps::AllSmallCaps: return "allSmallCaps";
    }
    return "normal";
}

std::optional<Caps> capsFromName(const QString &name)
{
    if (name == "normal") return Caps::Normal;
    if (name == "smallCaps") return Caps::SmallCaps;
    if (name == "allSmallCaps") return Caps::AllSmallCaps;
    return std::nullopt;
}

std::optional<Alignment> alignmentFromName(const QString &name)
{
    for (Alignment a : allAlignments())
        if (alignmentName(a) == name)
            return a;
    return std::nullopt;
}

QString pageBreakName(PageBreak b)
{
    switch (b) {
    case PageBreak::LeaveSpace: return "leaveSpace";
    case PageBreak::FillPage:   return "fillPage";
    case PageBreak::Column:     return "column";
    }
    return "leaveSpace";
}

std::optional<PageBreak> pageBreakFromName(const QString &name)
{
    if (name == "leaveSpace") return PageBreak::LeaveSpace;
    if (name == "fillPage") return PageBreak::FillPage;
    if (name == "column") return PageBreak::Column;
    return std::nullopt;
}

// MARK: - Footnotes

bool Footnote::operator==(const Footnote &other) const
{
    return text == other.text && styles == other.styles;
}

namespace {

// Two pointers to notes are equal when the notes are (or both are absent).
bool sameNote(const std::shared_ptr<const Footnote> &a, const std::shared_ptr<const Footnote> &b)
{
    if (!a || !b)
        return !a && !b;
    return *a == *b;
}

QJsonValue noteToJson(const std::shared_ptr<const Footnote> &note)
{
    QJsonObject o;
    o.insert("text", note->text);
    bool any = false;
    for (const CharStyle &style : note->styles)
        any = any || style.has_value();
    if (any) {
        // In the file, one entry per character as the Swift TX counted them.
        QJsonArray styles;
        QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, note->text);
        qsizetype start = 0;
        while (start < note->text.size()) {
            qsizetype next = finder.toNextBoundary();
            if (next < 0)
                next = note->text.size();
            styles.append(StyleRuns::styleToJson(start < note->styles.size() ? note->styles[start] : std::nullopt));
            start = next;
        }
        o.insert("styles", styles);
    }
    return o;
}

std::shared_ptr<const Footnote> noteFromJson(const QJsonValue &value)
{
    if (!value.isObject())
        return nullptr;
    const QJsonObject o = value.toObject();
    auto note = std::make_shared<Footnote>();
    note->text = o.value("text").toString();
    if (o.value("styles").isArray()) {
        // One per whole character in the file; one per UTF-16 unit here.
        const QJsonArray styles = o.value("styles").toArray();
        QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, note->text);
        qsizetype start = 0, k = 0;
        while (start < note->text.size()) {
            qsizetype next = finder.toNextBoundary();
            if (next < 0)
                next = note->text.size();
            const CharStyle style = k < styles.size() ? StyleRuns::styleFromJson(styles[k]) : std::nullopt;
            for (qsizetype i = start; i < next; ++i)
                note->styles.append(style);
            start = next;
            ++k;
        }
    }
    return note;
}

}  // namespace

// MARK: - Character settings

bool CharacterOverrides::isEmpty() const
{
    return !fontName && !fontSize && !bold && !italic && (!caps || *caps == Caps::Normal)
           && underline != true && strikethrough != true && !boxWidth
           && raise.value_or(0) == 0 && kern.value_or(0) == 0 && !kerning && !relativeSize
           && !indexEntry && !indexSortAs && !footnote && !marginNote && !math;
}

bool CharacterOverrides::operator==(const CharacterOverrides &o) const
{
    return fontName == o.fontName && fontSize == o.fontSize && bold == o.bold && italic == o.italic
           && caps == o.caps && underline == o.underline && strikethrough == o.strikethrough
           && boxWidth == o.boxWidth && raise == o.raise && kern == o.kern && kerning == o.kerning
           && relativeSize == o.relativeSize
           && indexEntry == o.indexEntry && indexSortAs == o.indexSortAs
           && sameNote(footnote, o.footnote) && sameNote(marginNote, o.marginNote)
           && (math == o.math || (math && o.math && *math == *o.math));
}

Scaled CharacterOverrides::sizeIn(Scaled surrounding) const
{
    const Scaled size = fontSize.value_or(surrounding);
    if (!relativeSize)
        return size;
    return Scaled(std::max<qint64>(1, (qint64(size) * *relativeSize + 32768) / 65536));
}

std::optional<CharacterOverrides> CharacterOverrides::contentOnly() const
{
    if (!boxWidth && !indexEntry && !indexSortAs && !footnote && !marginNote && !math)
        return std::nullopt;
    CharacterOverrides o;
    o.boxWidth = boxWidth;
    o.indexEntry = indexEntry;
    o.indexSortAs = indexSortAs;
    o.footnote = footnote;
    o.marginNote = marginNote;
    o.math = math;
    return o;
}

std::optional<CharacterOverrides> CharacterOverrides::withoutContent() const
{
    CharacterOverrides o = *this;
    o.boxWidth.reset();
    o.indexEntry.reset();
    o.indexSortAs.reset();
    o.footnote.reset();
    o.marginNote.reset();
    o.math.reset();
    if (o.isEmpty())
        return std::nullopt;
    return o;
}

QJsonObject CharacterOverrides::toJson() const
{
    QJsonObject o;
    Json::put(o, "fontName", fontName);
    Json::put(o, "fontSize", fontSize);
    Json::put(o, "bold", bold);
    Json::put(o, "italic", italic);
    if (caps)
        o.insert("caps", capsName(*caps));
    Json::put(o, "underline", underline);
    Json::put(o, "strikethrough", strikethrough);
    Json::put(o, "boxWidth", boxWidth);
    Json::put(o, "raise", raise);
    Json::put(o, "kern", kern);
    Json::put(o, "kerning", kerning);
    Json::put(o, "relativeSize", relativeSize);
    Json::put(o, "indexEntry", indexEntry);
    Json::put(o, "indexSortAs", indexSortAs);
    if (footnote)
        o.insert("footnote", noteToJson(footnote));
    if (marginNote)
        o.insert("marginNote", noteToJson(marginNote));
    // A formula as LaTeX: {"tex": "\\sqrt[3]{x}", "display": true}. (The Swift TX
    // doesn't know it, and shows nothing for the formula's character.)
    if (math) {
        QJsonObject m;
        m.insert("tex", math->toTeX());
        if (math->display)
            m.insert("display", true);
        o.insert("math", m);
    }
    return o;
}

CharacterOverrides CharacterOverrides::fromJson(const QJsonObject &o)
{
    CharacterOverrides c;
    c.fontName = Json::string(o, "fontName");
    c.fontSize = Json::integer(o, "fontSize");
    c.bold = Json::boolean(o, "bold");
    c.italic = Json::boolean(o, "italic");
    if (auto name = Json::string(o, "caps"))
        c.caps = capsFromName(*name);
    c.underline = Json::boolean(o, "underline");
    c.strikethrough = Json::boolean(o, "strikethrough");
    c.boxWidth = Json::integer(o, "boxWidth");
    c.raise = Json::integer(o, "raise");
    c.kern = Json::integer(o, "kern");
    c.kerning = Json::integer(o, "kerning");
    c.relativeSize = Json::integer(o, "relativeSize");
    c.indexEntry = Json::strings(o, "indexEntry");
    c.indexSortAs = Json::string(o, "indexSortAs");
    c.footnote = noteFromJson(o.value("footnote"));
    c.marginNote = noteFromJson(o.value("marginNote"));
    if (o.value("math").isObject()) {
        const QJsonObject m = o.value("math").toObject();
        c.math = std::make_shared<const MathFormula>(
            MathFormula::fromTeX(m.value("tex").toString(), m.value("display").toBool()));
    }
    return c;
}

// MARK: - Style runs

QJsonValue StyleRuns::styleToJson(const CharStyle &style)
{
    if (!style)
        return QJsonValue(QJsonValue::Null);
    return style->toJson();
}

CharStyle StyleRuns::styleFromJson(const QJsonValue &value)
{
    if (!value.isObject())
        return std::nullopt;
    return CharacterOverrides::fromJson(value.toObject());
}

QList<StyleRun> StyleRuns::fromStyles(const CharStyles &styles, const QString &text)
{
    // Walk the text a whole character (grapheme) at a time: the Swift TX counted those.
    QList<StyleRun> runs;
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    qsizetype start = 0;
    while (start < text.size()) {
        qsizetype next = finder.toNextBoundary();
        if (next < 0)
            next = text.size();
        const CharStyle style = start < styles.size() ? styles[start] : std::nullopt;
        if (!runs.isEmpty() && runs.last().style == style)
            runs.last().length += 1;
        else
            runs.append({1, style});
        start = next;
    }
    return runs;
}

CharStyles StyleRuns::toStyles(const QList<StyleRun> &runs, const QString &text)
{
    // Each run's characters, one at a time; every UTF-16 unit of a character gets its
    // style. A damaged file whose runs are too long or short is cut or padded.
    CharStyles styles;
    styles.reserve(text.size());
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    qsizetype start = 0;
    qsizetype run = 0;
    int usedInRun = 0;
    while (start < text.size()) {
        qsizetype next = finder.toNextBoundary();
        if (next < 0)
            next = text.size();
        while (run < runs.size() && usedInRun >= runs[run].length) {
            ++run;
            usedInRun = 0;
        }
        const CharStyle style = run < runs.size() ? runs[run].style : std::nullopt;
        ++usedInRun;
        for (qsizetype i = start; i < next; ++i)
            styles.append(style);
        start = next;
    }
    return styles;
}

// MARK: - Paragraph settings

bool ParagraphOverrides::isEmpty() const
{
    return *this == ParagraphOverrides();
}

std::optional<ParagraphOverrides> ParagraphOverrides::withoutPageBreak() const
{
    ParagraphOverrides o = *this;
    o.pageBreakBefore.reset();
    o.dropCapLines.reset();
    o.vfillBefore.reset();
    o.vboxBefore.reset();
    o.contents.reset();
    o.printIndex.reset();
    o.include.reset();
    o.included.reset();
    o.mainMatter.reset();
    o.plainPage.reset();
    o.heading.reset();
    o.unnumbered.reset();
    o.book.reset();
    if (o.isEmpty())
        return std::nullopt;
    return o;
}

std::optional<ParagraphOverrides> ParagraphOverrides::withoutInclusion() const
{
    ParagraphOverrides o = *this;
    o.include.reset();
    o.included.reset();
    if (o.isEmpty())
        return std::nullopt;
    return o;
}

QJsonObject ParagraphOverrides::toJson() const
{
    QJsonObject o;
    Json::put(o, "fontName", fontName);
    Json::put(o, "fontSize", fontSize);
    Json::put(o, "lineSpacing", lineSpacing);
    Json::put(o, "paragraphSpacing", paragraphSpacing);
    Json::put(o, "frenchSpacing", frenchSpacing);
    Json::put(o, "leftIndent", leftIndent);
    Json::put(o, "rightIndent", rightIndent);
    Json::put(o, "firstLineIndent", firstLineIndent);
    Json::put(o, "hangingIndent", hangingIndent);
    if (alignment)
        o.insert("alignment", alignmentName(*alignment));
    Json::put(o, "hfuzz", hfuzz);
    if (pageBreakBefore)
        o.insert("pageBreakBefore", pageBreakName(*pageBreakBefore));
    Json::put(o, "dropCapLines", dropCapLines);
    Json::put(o, "vfillBefore", vfillBefore);
    Json::put(o, "vboxBefore", vboxBefore);
    Json::put(o, "contents", contents);
    Json::put(o, "printIndex", printIndex);
    Json::put(o, "include", include);
    // `included` is never saved: it describes a book's window, not the file.
    Json::put(o, "mainMatter", mainMatter);
    Json::put(o, "plainPage", plainPage);
    Json::put(o, "heading", heading);
    Json::put(o, "unnumbered", unnumbered);
    Json::put(o, "book", book);
    return o;
}

ParagraphOverrides ParagraphOverrides::fromJson(const QJsonObject &o)
{
    ParagraphOverrides p;
    p.fontName = Json::string(o, "fontName");
    p.fontSize = Json::integer(o, "fontSize");
    p.lineSpacing = Json::integer(o, "lineSpacing");
    p.paragraphSpacing = Json::integer(o, "paragraphSpacing");
    p.frenchSpacing = Json::boolean(o, "frenchSpacing");
    p.leftIndent = Json::integer(o, "leftIndent");
    p.rightIndent = Json::integer(o, "rightIndent");
    p.firstLineIndent = Json::integer(o, "firstLineIndent");
    p.hangingIndent = Json::integer(o, "hangingIndent");
    if (auto name = Json::string(o, "alignment"))
        p.alignment = alignmentFromName(*name);
    p.hfuzz = Json::integer(o, "hfuzz");
    if (auto name = Json::string(o, "pageBreakBefore"))
        p.pageBreakBefore = pageBreakFromName(*name);
    p.dropCapLines = Json::integer(o, "dropCapLines");
    p.vfillBefore = Json::boolean(o, "vfillBefore");
    p.vboxBefore = Json::integer(o, "vboxBefore");
    p.contents = Json::boolean(o, "contents");
    p.printIndex = Json::boolean(o, "printIndex");
    p.include = Json::string(o, "include");
    p.mainMatter = Json::boolean(o, "mainMatter");
    p.plainPage = Json::boolean(o, "plainPage");
    p.heading = Json::integer(o, "heading");
    p.unnumbered = Json::boolean(o, "unnumbered");
    p.book = Json::boolean(o, "book");
    return p;
}

// MARK: - Heading styles

const QStringList &HeadingStyle::names()
{
    static const QStringList list{"Heading 1", "Heading 2", "Heading 3",
                                  "Chapter", "Section", "Subsection", "Subsubsection"};
    return list;
}

namespace {
// TX's default sizes, as multiples of the document's type size (see Headings.swift).
const double sizeFactors[] = {2.0, 1.4142135623730951, 1, 2.0, 1.44, 1.2, 1};
// The spaces, in lines of body text: below, the space itself; above, the ideal from
// which it moves to the nearest whole line. The proportions are LaTeX's (its
// \section has 3.5ex above and 2.3ex below; a \chapter, 50pt and 40pt).
const double belowLines[] = {0.75, 0.5, 0.5, 3, 0.75, 0.5, 0.5};
const double aboveLines[] = {1, 1, 1, 4, 1.25, 1.1, 1.1};
// At least this times the space below goes above (a chapter's title, with the
// page's top above it, needs less).
const double leastRatio[] = {1.5, 1.5, 1.5, 1, 1.5, 1.5, 1.5};
}  // namespace

Scaled HeadingStyle::defaultSize(int level, Scaled documentSize)
{
    return Scaled(std::llround(documentSize * sizeFactors[level - 1]));
}

Alignment HeadingStyle::defaultAlignment(int level)
{
    return isSection(level) && level != firstSection ? Alignment::RaggedRight : Alignment::CenteredEqual;
}

Scaled HeadingStyle::lineSpacing(Scaled size, Scaled documentSize, Scaled bodyLeading)
{
    if (documentSize <= 0)
        return bodyLeading;
    return Scaled(std::llround(double(bodyLeading) * size / documentSize));
}

Scaled HeadingStyle::autoSpaceBelow(int level, Scaled bodyLeading)
{
    const int i = std::clamp(level, 1, levels) - 1;
    return Scaled(std::llround(bodyLeading * belowLines[i]));
}

Scaled HeadingStyle::autoSpaceAbove(int level, Scaled bodyLeading, Scaled headingHeight, Scaled below)
{
    const int i = std::clamp(level, 1, levels) - 1;
    if (bodyLeading <= 0)
        return below;
    // In doubles, so that nothing overflows; whole lines of body text.
    const double rest = double(headingHeight) + below;
    const double ideal = std::round((aboveLines[i] * bodyLeading + rest) / bodyLeading);
    const double least = std::ceil((leastRatio[i] * below + rest) / bodyLeading - 1e-9);
    const double lines = std::max(ideal, least);
    return Scaled(std::llround(lines * bodyLeading - rest));
}

QList<HeadingStyle> HeadingStyle::complete(const QList<HeadingStyle> &styles)
{
    QList<HeadingStyle> all = styles.mid(0, levels);
    while (all.size() < levels)
        all.append(HeadingStyle());
    return all;
}

QJsonObject HeadingStyle::toJson() const
{
    QJsonObject o;
    if (font)
        o.insert("font", font->toJson());
    if (alignment)
        o.insert("alignment", alignmentName(*alignment));
    Json::put(o, "spaceAbove", spaceAbove);
    Json::put(o, "spaceBelow", spaceBelow);
    Json::put(o, "numbered", numbered);
    return o;
}

HeadingStyle HeadingStyle::fromJson(const QJsonObject &o)
{
    HeadingStyle h;
    if (o.value("font").isObject())
        h.font = CharacterOverrides::fromJson(o.value("font").toObject());
    if (auto name = Json::string(o, "alignment"))
        h.alignment = alignmentFromName(*name);
    h.spaceAbove = Json::integer(o, "spaceAbove");
    h.spaceBelow = Json::integer(o, "spaceBelow");
    h.numbered = Json::boolean(o, "numbered");
    return h;
}
