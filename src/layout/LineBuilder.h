// Builds a paragraph the way TeX builds its horizontal list, breaks it into lines with
// TeX's line_break (engine/tx_linebreak.c), and places each word and space, in scaled
// points. A port of LineBuilder.swift; see the long comment at the top of that file
// for what TeX does and where tex.web says so. In brief:
//
// 1. Letters: each word is shaped as a whole by the font (FontShaper), as XeTeX does
//    with OpenType fonts, its width rounded to whole sp.
// 2. Spaces become glue: \raggedright's \spaceskip=.3333em and \xspaceskip=.5em, or,
//    when justified, the font's interword glue (Computer Modern's proportions).
// 3. The space factor (\sfcode) decides when a space follows a sentence.
// 4. An explicit hyphen or dash is followed by an empty discretionary.
// 5. Hyphenation (Hyphenator) adds discretionaries with hyphens, as TeX's second pass does.
//
// Positions in the paragraph (`start`, `length`) count UTF-16 units, as QString does.

#pragma once

#include "engine/Units.h"
#include "layout/FontShaper.h"
#include "layout/MathLayout.h"
#include "model/Types.h"

#include <QList>
#include <QString>

#include <memory>
#include <optional>

class LineBuilder;

// C++11 idiom: std::shared_ptr is a pointer that counts its owners and deletes the
// object when the last one lets go: Objective-C's retain and release, done for you
// (Swift's class references work the same way).
using LineBuilderPtr = std::shared_ptr<const LineBuilder>;

// One word or one space, placed on the line.
struct LineItem
{
    enum class Kind {
        Word,           // `text` is the word
        Space,
        Tie,            // a space where the line may not break (TeX's ~)
        ControlSpace,   // an ordinary space even after a period (TeX's "\ ")
        Discretionary,  // the empty place after a hyphen where the line may break
        Indent,         // the empty box at the start of a paragraph (\parindent)
        Tab,            // a tab at the start of a paragraph: space out to the next tab stop
        Fill,           // TeX's \hfill: takes all the room left on the line
        Newline,        // LaTeX's \\: the line ends here, short
        LineBreak,      // LaTeX's \linebreak: the line ends here, set as any other line
        DropCap,        // the paragraph's first letter, large (`text`), its baseline `drop` lower
        Label,          // a heading's number and the \quad after it (`text`)
        HBox,           // TeX's \hbox to 1in{}: an empty box of a set width
        Leaders,        // dots to the page number in a table of contents
        Math,           // a formula, set as one box (`math`)
    };

    // A possible hyphen in a word: after `offset` units of it, whose first `offset`
    // units are `before` wide; `hyphen` is how much wider that part is with a hyphen.
    struct Hyphen {
        int offset = 0;
        Scaled before = 0;
        Scaled hyphen = 0;
    };

    Kind kind = Kind::Word;
    QString text;              // a word's, drop cap's or label's text
    Scaled drop = 0;           // a drop cap's: how far below the first line its baseline is
    Scaled x = 0;              // from the left edge of the text area
    Scaled width = 0;          // the natural width (a justified space may be set wider or narrower)
    int start = 0;             // which characters of the paragraph it stands for
    int length = 0;
    Scaled stretch = 0;        // a space's stretch and shrink (only justified text has any)
    Scaled shrink = 0;
    // The builder (font) that sets this item when it isn't the paragraph's own:
    // characters with their own font or size. nullptr means the paragraph's.
    LineBuilderPtr builder;
    QList<Hyphen> hyphens;
    MathBoxPtr math;           // a formula's box

    bool isSpace() const
    {
        return kind == Kind::Space || kind == Kind::Tie || kind == Kind::ControlSpace || kind == Kind::Tab;
    }
};

// A drop cap, as LaTeX's lettrine package makes: the first letter sunk `lines` lines.
struct DropCap
{
    int lines = 2;
    Scaled lineSpacing = 0;
};

// A paragraph's indents, in sp.
struct Indents
{
    Scaled left = 0;           // every line (\leftskip)
    Scaled right = 0;          // every line (the width of \rightskip)
    Scaled firstLine = 0;      // \parindent
    Scaled hanging = 0;        // lines after the first (\hangindent, \hangafter=1)
    // A drop cap: lines 2 to `dropCapLines` move right by `dropCapWidth`.
    int dropCapLines = 0;
    Scaled dropCapWidth = 0;

    Scaled dropCapShift(int line) const
    {
        return line >= 1 && line < dropCapLines ? dropCapWidth : 0;
    }

    // Which indents leave a line too narrow for words that must go on it (`widest` and
    // `widestFirst` from LineBuilder::widestUnbreakable): the settings show them in red.
    struct TooNarrow {
        bool sides = false, firstLine = false, hanging = false;
    };
    TooNarrow tooNarrow(Scaled hsize, Scaled widest, Scaled widestFirst) const
    {
        const Scaled room = hsize - left - right;
        TooNarrow result;
        result.sides = (left != 0 || right != 0) && room < widest;
        result.firstLine = firstLine != 0 && room - firstLine < widestFirst;
        result.hanging = hanging != 0 && room - (hanging < 0 ? -hanging : hanging) < widest;
        return result;
    }

    // C++20 idiom: `= default` asks the compiler to write == field by field (as Swift's
    // Equatable does).
    bool operator==(const Indents &) const = default;
};

struct BuiltLine
{
    QList<LineItem> items;
    Scaled width = 0;          // natural width: where the insertion point goes
    bool endsParagraph = false;
    // How far the line sticks out past its room after all of its shrink (0 if it fits).
    Scaled overfullBy = 0;
    int start = 0;             // the paragraph's characters on this line: [start, end)
    int end = 0;
    Scaled height = 0;         // how far its letters reach above and below the baseline
    Scaled depth = 0;
    bool endsWithHyphen = false;

    bool isOverfull() const;   // by more than plain TeX's \hfuzz
};

// What a LineBuilder is made from: a font and how to set it.
struct FontSpec
{
    QString family = "TeX Gyre Termes";
    Scaled size = 10 * kSpPerPoint;
    bool bold = false;
    bool italic = false;
    bool frenchSpacing = false;
    bool hangingPunctuation = false;
    Caps caps = Caps::Normal;
    bool underline = false;
    bool strikethrough = false;
    Scaled boxWidth = 0;       // the width of an \hbox set in this font
    Scaled raise = 0;          // \raise of its letters
    Scaled kern = 0;           // \kern after each of its letters
    int kerning = -1;          // TX's kerning, 0 to 100 (see FontShaper); -1: the font's own
};

class LineBuilder
{
public:
    explicit LineBuilder(const FontSpec &spec);

    // The special characters TX keeps in its text (all but the tie and control space
    // are in Unicode's Private Use Area, which no font draws). See LineBuilder.swift.
    static constexpr char16_t tie = u' ';          // TeX's ~ (Option-Space)
    static constexpr char16_t controlSpace = u' '; // TeX's "\ "
    static constexpr char16_t fill = u'';         // \hfill
    static constexpr char16_t newline = u'';      // \\ (Shift-Return)
    static constexpr char16_t lineBreak = u'';    // \linebreak
    static constexpr char16_t hbox = u'';         // \hbox to <width>{}
    static constexpr char16_t indexMark = u'';    // \index{...}
    static constexpr char16_t footnoteMark = u''; // \footnote{...}
    static constexpr char16_t marginMark = u'';   // \marginpar{...}
    static constexpr char16_t mathMark = u'';     // a formula, $...$ or $$...$$

    static constexpr Scaled plainHfuzz = 6554;          // plain TeX's \hfuzz, 0.1pt

    const FontSpec &spec() const { return m_spec; }
    const FontShaper &shaper() const { return m_shaper; }
    Scaled quad() const { return m_quad; }
    bool isMonospaced() const { return m_monospaced; }
    bool imitatesSmallCaps() const { return m_spec.caps != Caps::Normal; }
    // Imitation small capitals: the word split into runs of normal and smaller
    // capitals, and the font of the smaller ones (for drawing them).
    struct CapsRun {
        QString text;
        bool small;
    };
    QList<CapsRun> capsRuns(const QString &word) const;
    const FontShaper *smallCapsShaper() const { return m_smallCaps.get(); }
    Scaled spaceSkip() const { return m_spaceSkip; }
    Scaled xspaceSkip() const { return m_xspaceSkip; }
    Scaled interwordSpace() const { return m_interwordSpace; }
    Scaled interwordStretch() const { return m_interwordStretch; }
    Scaled interwordShrink() const { return m_interwordShrink; }
    Scaled extraSpace() const { return m_extraSpace; }

    // A word's width, ink above and below the baseline, and the insertion point's
    // place after `count` units of it, all in this font (with its small capitals).
    Scaled width(const QString &word) const;
    FontShaper::HeightDepth heightDepth(const QString &word) const;
    Scaled offset(const QString &word, int count) const;
    // The number of units of a word before the letter boundary nearest to `x`.
    int characters(const QString &word, Scaled nearestTo) const;

    // The words and spaces of one paragraph (no "\n" in it), each at its natural width.
    // `fonts`: the builder for each character with its own font (nullptr where it uses
    // this one); empty when none has.
    // `maths`: each formula's box, by its character's place in the paragraph.
    QList<LineItem> items(const QString &text, bool justified = false,
                          const QList<LineBuilderPtr> &fonts = {}, bool hyphenate = true,
                          const QHash<int, MathBoxPtr> &maths = {}) const;

    // A whole paragraph on one line, however long.
    BuiltLine build(const QString &text) const;

    // The widest stretch of text that can't be broken across lines (a word, or words
    // joined by ties), anywhere and at the start of a paragraph: to warn when indents
    // leave too little room.
    struct Widest {
        Scaled any = 0;
        Scaled first = 0;
    };
    Widest widestUnbreakable(const QString &text) const;

    // Everything breakLines can be told besides the text and the measure.
    struct BreakOptions {
        Indents indents;
        Alignment alignment = Alignment::RaggedRight;
        QList<LineBuilderPtr> fonts;
        QHash<int, MathBoxPtr> maths;       // the formulas' boxes (see items)
        QList<Scaled> lineHsizes;           // each line's measure, when they differ (\parshape)
        std::optional<DropCap> dropCap;
        bool hyphenate = true;
        bool filStretch = false;            // LaTeX's \centering: \rightskip=0pt plus 1fil
        Scaled evenStretch = 0;             // lines made even (see breakEqual)
        std::optional<QString> label;       // a heading's number, before its first word
        bool labelAbove = false;            // ... or on a line of its own above it
    };

    // Break one paragraph into lines `hsize` wide, as TeX would, and place the words on
    // each line. An empty paragraph gives one empty line.
    QList<BuiltLine> breakLines(const QString &text, Scaled hsize, const BreakOptions &options) const;
    QList<BuiltLine> breakLines(const QString &text, Scaled hsize) const
    {
        return breakLines(text, hsize, BreakOptions());
    }

    // A heading's number as a box: the number, then a \quad.
    LineItem labelItem(const QString &label) const;

    // Hanging punctuation: how far a mark may hang past the right or left margin, in sp.
    Scaled hangRight(char32_t c) const;
    Scaled hangLeft(char32_t c) const;

private:
    void findHyphens(QList<LineItem> &items) const;
    // The collision guard where the font changes inside a word (see FontShaper).
    void guardFontChanges(QList<LineItem> &items) const;
    // A word's first or last letter as the guard sees it: the font it is in (with
    // imitation small capitals, the smaller font or not), that run of the word, and
    // how far into the word the run starts.
    struct Edge {
        const FontShaper *shaper;
        QString text;
        Scaled offset;
    };
    Edge edge(const QString &word, bool last) const;
    BuiltLine placed(const QList<LineItem> &items, Scaled left = 0) const;
    LineItem piece(const LineItem &item, int first, int last, bool hyphen) const;
    BuiltLine pack(const QList<LineItem> &items, int line, bool isLast, Scaled hsize,
                   const Indents &indents, Alignment alignment) const;
    BuiltLine setLine(const QList<LineItem> &items, int line, bool isLast, Scaled hsize,
                      const Indents &indents, Alignment alignment, Scaled hangLeft, Scaled hangRight) const;
    std::optional<Scaled> makeDropCap(const DropCap &dropCap, QList<LineItem> &items) const;
    void hangs(const QList<LineItem> &items, Scaled &left, Scaled &right) const;
    QList<BuiltLine> breakEqual(const QString &text, Scaled hsize, const BreakOptions &options) const;
    QList<BuiltLine> evenLastTwo(const QList<BuiltLine> &lines, const QString &text, Scaled hsize,
                                 const BreakOptions &options) const;
    FontSpec m_spec;
    FontShaper m_shaper;
    std::unique_ptr<FontShaper> m_smallCaps;   // the font for imitation small capitals
    Scaled m_quad;
    Scaled m_spaceSkip, m_xspaceSkip;
    Scaled m_interwordSpace, m_interwordStretch, m_interwordShrink, m_extraSpace;
    bool m_monospaced;
    Scaled m_tabStop;
};
