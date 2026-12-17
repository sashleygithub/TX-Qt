// The settings that characters and paragraphs may have of their own, where they
// differ from the document's: CharacterSettings.swift, ParagraphSettings.swift,
// Footnotes.swift and Headings.swift in the Swift TX (their data, not their panels).
//
// Every field is a std::optional: nothing (std::nullopt) where the character or
// paragraph follows the document, as nil does in Swift.

#pragma once

#include "engine/Units.h"
#include "model/Types.h"

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include <memory>
#include <optional>

struct Footnote;
struct MathFormula;

// Settings that a run of characters may have differently from its paragraph.
// Bold and italic are kept as LaTeX keeps them (\textit asks for the italic of
// whatever family is in use), so italic words follow the text into another font.
struct CharacterOverrides
{
    std::optional<QString> fontName;          // a PostScript name, as in the Swift TX
    std::optional<Scaled> fontSize;
    std::optional<bool> bold;
    std::optional<bool> italic;
    std::optional<Caps> caps;
    std::optional<bool> underline;
    std::optional<bool> strikethrough;
    std::optional<Scaled> boxWidth;           // an \hbox's width
    std::optional<Scaled> raise;              // \raise, in ems of the type (65536 = 1em)
    std::optional<Scaled> kern;               // \kern after the character, in ems
    // The type's size as a share of the size it would have otherwise (65536 = the
    // same): the LaTeX logo's small A, at 70%, which so grows and shrinks with the
    // letters around it, as LaTeX's \sf@size does.
    std::optional<Scaled> relativeSize;
    // TX's kerning, 0 to 100: how far each pair of letters closes toward the collision
    // guard's minimum gap (FontShaper). None: the font's own kerning.
    std::optional<int> kerning;
    std::optional<QStringList> indexEntry;    // \index{apple!red!ripe}
    // Where the entry goes in alphabetical order, if not by its own name: "Doe" for
    // "John Doe" (makeindex's \index{Doe@John Doe}).
    std::optional<QString> indexSortAs;
    // A footnote and a marginal note hold more character settings inside them, so
    // they are kept behind a pointer: a struct can't contain itself, in C as in C++.
    // shared_ptr<const ...>: shared, never changed, freed with its last owner.
    std::shared_ptr<const Footnote> footnote;
    std::shared_ptr<const Footnote> marginNote;
    // A formula (TeX's $...$ or $$...$$), on the character that stands for it.
    std::shared_ptr<const MathFormula> math;

    bool isEmpty() const;
    bool operator==(const CharacterOverrides &other) const;

    // The size of the type, where the text around it is `surrounding`: its own size
    // or that one, times its relative size.
    Scaled sizeIn(Scaled surrounding) const;

    // What a single character holds rather than its look (a box's width, an index
    // entry, a note), and the look without those.
    std::optional<CharacterOverrides> contentOnly() const;
    std::optional<CharacterOverrides> withoutContent() const;

    QJsonObject toJson() const;
    static CharacterOverrides fromJson(const QJsonObject &o);
};

// A character's own settings, or none.
using CharStyle = std::optional<CharacterOverrides>;

// A letter of the TeX, LaTeX or TX logo, with the raise, kern and size Edit > Insert
// Logo gives it (PageCanvas::logoLetters).
struct LogoLetter
{
    QChar letter;
    CharacterOverrides style;
};
using CharStyles = QList<CharStyle>;         // one per character (UTF-16 unit) of a text

// A footnote's or marginal note's text (LaTeX's \footnote{...}): the words, with "\n"
// between paragraphs, and each character's bold and italic (empty for plain type).
struct Footnote
{
    QString text;
    CharStyles styles;

    bool operator==(const Footnote &other) const;
};

// The file keeps character settings as runs: so many characters alike, then the next.
// `length` counts characters as the Swift TX did (whole letters: an accented letter
// typed as two Unicode characters counts once).
struct StyleRun
{
    int length = 0;
    CharStyle style;
};

namespace StyleRuns {

// One setting per UTF-16 unit of `text` <-> runs, counting as the Swift TX counted.
QList<StyleRun> fromStyles(const CharStyles &styles, const QString &text);
CharStyles toStyles(const QList<StyleRun> &runs, const QString &text);

QJsonValue styleToJson(const CharStyle &style);       // null for none
CharStyle styleFromJson(const QJsonValue &value);

}  // namespace StyleRuns

// A page break before a paragraph (TeX's \eject).
enum class PageBreak {
    LeaveSpace,       // the page keeps its lines at the top (\vfill\eject)
    FillPage,         // its paragraphs spread to fill the page
    Column,           // a column break
};

// Settings one paragraph may have differently from the document.
struct ParagraphOverrides
{
    std::optional<QString> fontName;
    std::optional<Scaled> fontSize;
    std::optional<Scaled> lineSpacing;        // \baselineskip
    std::optional<Scaled> paragraphSpacing;   // \parskip above this paragraph
    std::optional<bool> frenchSpacing;
    std::optional<Scaled> leftIndent;
    std::optional<Scaled> rightIndent;
    std::optional<Scaled> firstLineIndent;
    std::optional<Scaled> hangingIndent;
    std::optional<Alignment> alignment;
    std::optional<Scaled> hfuzz;
    // Not settings of the document, but things the paragraph is or has:
    std::optional<PageBreak> pageBreakBefore;
    std::optional<int> dropCapLines;
    std::optional<bool> vfillBefore;          // \vfill before it
    std::optional<Scaled> vboxBefore;         // \vbox to <height>{} before it
    std::optional<bool> contents;             // it is the table of contents
    std::optional<bool> printIndex;           // it is the index
    std::optional<QString> include;           // a book's chapter file
    std::optional<QString> included;          // in a book's window: from that chapter (never saved)
    std::optional<bool> mainMatter;           // \mainmatter starts here
    // No header or footer on the page this paragraph starts on (LaTeX's
    // \thispagestyle{empty}): a colophon's page, say. Unlike Page Settings' box, it
    // stays with the paragraph when the pages before it grow or shrink.
    std::optional<bool> plainPage;
    std::optional<int> heading;               // 1-3 headings, 4-7 chapter to subsubsection
    std::optional<bool> unnumbered;
    // A chapter-level heading that reads "Book 2" rather than "Chapter 2", numbered
    // among the books (saved as "book"; the Swift TX shows it as a chapter).
    std::optional<bool> book;

    bool isEmpty() const;
    bool operator==(const ParagraphOverrides &) const = default;

    // What a paragraph split from this one, or pasted after it, gets: none of the
    // things above that belong to this paragraph alone.
    std::optional<ParagraphOverrides> withoutPageBreak() const;
    std::optional<ParagraphOverrides> withoutInclusion() const;

    QJsonObject toJson() const;
    static ParagraphOverrides fromJson(const QJsonObject &o);
};

using ParagraphStyle = std::optional<ParagraphOverrides>;

// How headings 1 to 3 and sections (chapter to subsubsection) look, for the whole
// document (memoir's \setsecheadstyle and friends). Nothing: TX's default.
struct HeadingStyle
{
    CharStyle font;
    std::optional<Alignment> alignment;
    std::optional<Scaled> spaceAbove;
    std::optional<Scaled> spaceBelow;
    std::optional<bool> numbered;             // sections only; nothing = numbered

    bool operator==(const HeadingStyle &) const = default;

    static const QStringList &names();        // "Heading 1" ... "Subsubsection"
    static constexpr int levels = 7;
    static constexpr int firstSection = 4;    // the level of a chapter
    static bool isSection(int level) { return level >= firstSection; }
    // Format > Style's Book: not a level of its own but a chapter (firstSection) with
    // `book` set. This number names it in setHeading and the Style menus.
    static constexpr int bookLevel = 8;

    static Scaled defaultSize(int level, Scaled documentSize);
    static Alignment defaultAlignment(int level);

    // The spaces TX chooses when the style and the paragraph say nothing, by the rule
    // typographers use: a heading sits nearer the text it introduces than the text
    // before it (the space above at least half as much again as the space below), and
    // the heading with its spaces takes a whole number of the body's lines, so the
    // text after it stays on the same baselines as text without headings (on the
    // facing page, in the next column). `bodyLeading` is the document's line spacing.
    //
    // The space below is fixed for each level, in body lines. The space above makes
    // up the rest: from `ideal` (also in body lines) it is moved to the nearest whole
    // number of lines, `headingHeight` being the heading's own lines (its line
    // spacing times how many lines it takes) and `below` the space below it, the
    // automatic one or the style's own.
    static Scaled autoSpaceBelow(int level, Scaled bodyLeading);
    static Scaled autoSpaceAbove(int level, Scaled bodyLeading, Scaled headingHeight, Scaled below);
    // A heading's line spacing: the body's, in proportion to its size.
    static Scaled lineSpacing(Scaled size, Scaled documentSize, Scaled bodyLeading);

    // A document's styles, with any missing (an older file had headings 1 to 3 only).
    static QList<HeadingStyle> complete(const QList<HeadingStyle> &styles);

    QJsonObject toJson() const;
    static HeadingStyle fromJson(const QJsonObject &o);
};

// The names .tx files use for these enums.
QString capsName(Caps caps);
std::optional<Caps> capsFromName(const QString &name);
std::optional<Alignment> alignmentFromName(const QString &name);
QString pageBreakName(PageBreak b);
std::optional<PageBreak> pageBreakFromName(const QString &name);
