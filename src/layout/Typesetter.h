// Sets a document's text in lines on pages: each paragraph broken as TeX would, in its
// own font, size, spacing, indents and alignment, with each character's own font where
// it has one; then the lines put on pages and in columns by TeX's page builder, with
// its rules for widows, orphans and hyphens at the foot of a page. (The part of
// PageCanvasView.layOutLines in the Swift TX that doesn't depend on the screen.)
//
// Footnotes go at the foot of the column their marks fall in, and marginal notes in
// the margin beside their lines. A table of contents and an index are made from the
// headings and the index markers, with the pages they fall on.

#pragma once

#include "layout/LineBuilder.h"
#include "model/TXFile.h"

#include <QHash>
#include <QSet>

class Typesetter
{
public:
    // Some lines of one footnote, at the foot of a column: lines `from` to
    // from + count - 1 of footnote `note` (in the order of the marks), set `width` wide.
    struct FootPiece {
        int note = 0;
        int from = 0;
        int count = 0;
        Scaled width = 0;
    };

    // A line as it sits on its page.
    struct PlacedLine {
        BuiltLine line;
        LineBuilderPtr builder;         // its paragraph's font (a word in another font carries its own)
        int paragraph = 0;              // which paragraph (0 = the first)
        int paragraphStart = 0;         // where that paragraph starts in the text
        int lineInParagraph = 0;        // which line of its paragraph (0 = the first)
        int paragraphLineCount = 1;
        int page = 0;                   // which page (0 = the first)
        int column = 0;                 // which column of the page (0 = the left one)
        Scaled left = 0;                // where its column starts, from the page's left edge
        Scaled measure = 0;             // how wide its column is
        Scaled depthOnPage = 0;         // its baseline, below the top of the page's text area
        Scaled top = 0;                 // the page's top margin: the baseline is top + depthOnPage
        Scaled lineSpacing = 0;
        Scaled spaceAbove = 0;          // the space above its paragraph
        Scaled boxAbove = 0;            // a \vbox above its paragraph (first line only)
        bool keepsSpaceAbove = false;   // a heading's first line: its space above stays at a page's top
        bool isFirstOfParagraph = false;
        bool startsFullColumn = false;  // it starts a column because the one before was full
        QList<FootPiece> footnotes;     // footnote lines it puts at the foot of its column

        Scaled baseline() const { return top + depthOnPage; }    // below the page's top edge
    };

    // Lays out the document: the lines, on as many pages as they need.
    void setFile(const TXFile &file);

    // Set before setFile. A chapter file of a book opened on its own: how many chapters
    // come before it in the book, so its chapters are numbered as in the book (see
    // Book::chaptersBefore). A title set above the table of contents ("Contents" in
    // a book), or none.
    void setChaptersBefore(int count) { m_chaptersBefore = count; }
    void setContentsTitle(const QString &title) { m_contentsTitle = title; }

    const QList<PlacedLine> &lines() const { return m_lines; }
    int pageCount() const { return m_pageCount; }

    // A line of a footnote or marginal note as it sits on its page: the line (its
    // `paragraph` is -1), the text position of its mark, and on a footnote's first
    // line the footnote's number, drawn before it (0 for none).
    struct NoteLine {
        PlacedLine line;
        int character = 0;
        int number = 0;
    };
    const QList<NoteLine> &footnoteLines() const { return m_footnoteLines; }
    const QList<NoteLine> &marginLines() const { return m_marginLines; }
    // The short rule above a column's footnotes (LaTeX's \footnoterule): from the
    // page's top-left corner.
    struct Rule {
        int page = 0;
        Scaled left = 0, y = 0, width = 0;
    };
    const QList<Rule> &footnoteRules() const { return m_footnoteRules; }
    // Each footnote mark's number, by its place in the text.
    const QHash<int, int> &footnoteNumbers() const { return m_footnoteNumbers; }
    // The type of a footnote mark's number: the paragraph's type at seven
    // tenths of `size` (LaTeX's \textsuperscript{\normalfont 1}).
    LineBuilderPtr footnoteMarkBuilder(const LineBuilder &paragraph, Scaled size);
    // A formula set in the math font that goes with `family`, at `size` (remembered).
    MathBoxPtr mathBox(const MathFormula &formula, const QString &family, Scaled size);
    // Whether a paragraph is a displayed formula ($$...$$): its one character a formula
    // in display style.
    static bool isDisplayMath(const QString &paragraph, int start, const CharStyles &styles);
    // Footnotes are set in the footnote size: four fifths of the document's type and
    // of its line spacing (LaTeX's \footnotesize, 8pt on 9.5pt in a 10pt document).
    Scaled footnoteSize() const { return m_settings.fontSize * 4 / 5; }
    Scaled footnoteSpacing() const { return std::max(Scaled(65536), m_settings.lineSpacing * 4 / 5); }

    // A header's or footer's part on a page: its text (page number and marks put in),
    // where it starts and its baseline (from the page's top-left corner), and its font.
    // When a mark holds letters set apart (a logo's, raised, lowered and kerned), the
    // text comes as a line's items too, each word in its own font, x from the start.
    struct RunningPart {
        QString text;
        Scaled x = 0;
        Scaled baseline = 0;
        LineBuilderPtr builder;
        QList<LineItem> items;          // empty: `text`, all in `builder`
    };
    QList<RunningPart> headersAndFooters(int page);

    // Each paragraph's section number ("2.1"), or an empty string for none, as LaTeX
    // counts chapters, sections, subsections and subsubsections.
    QStringList headingNumbers(const QStringList &paragraphs) const;

    // The fonts the document names that this computer doesn't have, and the built-in
    // look-alikes standing in for them ("Palatino-Roman → TeX Gyre Pagella").
    const QStringList &substitutions() const { return m_substitutions; }

    // Page n's geometry (n = 0 for the first page), in sp: its margins (its own, or
    // the document's, mirrored on left pages of a book), the size of its text area,
    // and its columns.
    Margins margins(int page) const;
    Scaled textWidth(int page) const;
    Scaled textHeight(int page) const;
    Columns columns(int page) const;
    Scaled columnWidth(int page) const;
    Scaled columnOffset(int column, int page) const;

    // The paragraphs' builders, by settings. Every paragraph with the same font,
    // size and look shares one, as does every character.
    LineBuilderPtr builder(const QString &fontName, Scaled size, bool frenchSpacing,
                           bool hangingPunctuation, const CharacterOverrides *style = nullptr);

    LineBuilderPtr builder(const FontSpec &spec);

    // TeX's badness (tex.web section 108): about 100 times the cube of how far glue
    // must stretch, as a share of what it can. 10000 means "infinitely bad".
    static int badness(Scaled t, Scaled s);

private:
    // One layout of the text; setFile repeats it until the pages the table of contents
    // and the index show agree with where things fell.
    void layOut(const TXFile &file);
    // The table of contents and the index: lines TX makes, not text.
    // `keep` gets the lines a page may not break after (see m_contentsKeep).
    QList<BuiltLine> contentsLines(const QStringList &paragraphs, const CharStyles &styles,
                                   const QStringList &numbers, Scaled width, const LineBuilderPtr &builder,
                                   QSet<int> &keep);
    QList<BuiltLine> indexLines(Scaled width, const LineBuilderPtr &builder, Scaled spacing, int startPage,
                                const CharStyles &styles);
    QList<BuiltLine> titleLines(const QString &title, Scaled width, const LineBuilderPtr &builder);
    LineBuilderPtr boldOf(const LineBuilder &builder);
    // Where the next line goes: TeX's page builder, as it stands after the lines so far.
    struct PagePlace {
        int page = 0;
        int column = 0;
        Scaled depth = 0;               // the last baseline, below the top of the text area
        Scaled previousDepth = 0;       // how far that line's letters reach below it
        int linesOnPage = 0;            // lines so far in this column
        bool overflowed = false;        // this line began a column because the last was full
        int footLines = 0;              // lines of footnotes at the foot of this column so far
        QList<FootPiece> held;          // footnotes (or their ends) waiting for the next column
        QList<FootPiece> added;         // the footnote lines this line added
    };

    // A footnote's (or marginal note's) lines at the measure `width`, in the footnote
    // size: its first paragraph indented `firstIndent`, later ones `laterIndent`.
    QList<BuiltLine> noteLines(const Footnote &note, Scaled width, Scaled firstIndent, Scaled laterIndent,
                               Alignment alignment);
    LineBuilderPtr footnoteBuilder();
    // How much of a column `lines` lines of footnotes take, with the 12pt skip above
    // them (\skip\footins, the rule is in it).
    Scaled footnoteHeight(int lines) const { return lines > 0 ? 12 * 65536 + lines * footnoteSpacing() : 0; }
    Scaled footnoteRoom(int page, int column) const { return m_footnoteRoom.value(page * 1000 + column, 0); }
    void placeMarginNotes(const QList<PlacedLine> &all, const CharStyles &styles);

    QList<LineBuilderPtr> fonts(const DocumentSettings &paragraph, const CharStyles &styles, qsizetype start,
                                qsizetype length);
    // A title's letters in `b`'s type, those with shifts of their own (see shapedTitle
    // in the .cpp) raised, kerned and sized as they are in the heading; as fonts() makes
    // the list for breakLines.
    QList<LineBuilderPtr> shiftedFonts(const LineBuilderPtr &b, const CharStyles &shifts);
    ParagraphStyle own(int paragraph) const;
    std::optional<PageBreak> pageBreakBefore(int paragraph) const;   // its own, or one it implies
    bool opensOnRight(int paragraph) const;
    bool isHeading(int paragraph) const;
    bool hasVerticalFill(const PlacedLine &line) const;

    PagePlace place(const BuiltLine &line, const PagePlace &previous, bool startsParagraph, Scaled spacing,
                    Scaled spaceAbove, Scaled boxAbove, bool startColumn, Scaled room = -1,
                    bool keepAbove = false) const;
    int penalty(const PlacedLine &before, const PlacedLine &after) const;
    int bestBreak(const QList<PlacedLine> &column, const PlacedLine &next) const;   // -1: none better
    void verticalFills(QList<PlacedLine> &all) const;
    void fill(int page, int column, QList<PlacedLine> &all, bool betweenParagraphsOnly = false) const;
    void balance(int page, QList<PlacedLine> &all) const;

    void findMarks(const QStringList &paragraphs, const CharStyles &styles);

    DocumentSettings m_settings;
    HeadersFooters m_numbering;             // the document's, with the main matter's start
    // Each page's \leftmark and \rightmark; the pages that open a chapter (the page
    // number alone, at the foot, as LaTeX's plain style), and pages left blank.
    QList<std::pair<QString, QString>> m_marks;
    QList<std::pair<CharStyles, CharStyles>> m_markShifts;   // their letters' shifts (a logo's), as in titles
    QSet<int> m_chapterPages, m_blankPages;
    QSet<int> m_plainParagraphPages;          // pages a paragraph leaves bare (plainPage)
    QList<ParagraphStyle> m_paragraphs;
    QList<PlacedLine> m_lines;
    int m_pageCount = 1;
    int m_chaptersBefore = 0;
    QString m_contentsTitle;
    QStringList m_substitutions;
    QList<NoteLine> m_footnoteLines, m_marginLines;
    QList<Rule> m_footnoteRules;
    QHash<int, int> m_footnoteNumbers;
    QHash<int, Scaled> m_footnoteRoom;
    // As of the last layout: the page each heading (by paragraph) and each index marker
    // (by text position) fell on, and the page the index starts on (its pages are set
    // in one column: the index makes its own two).
    QHash<int, int> m_contentsPages, m_indexPages;
    // For each table of contents (by paragraph): the lines a page may not break after,
    // so that a chapter's entry stays with the first entry under it (LaTeX's \nobreak
    // after \l@chapter) and a title or an entry of two lines stays whole.
    QHash<int, QSet<int>> m_contentsKeep;
    std::optional<int> m_indexStartPage;              // page * 1000 + column: its footnotes' height
    QHash<QString, LineBuilderPtr> m_builders;     // as an NSDictionary of builders by a key string
    QHash<QString, MathBoxPtr> m_mathBoxes;
    QSet<int> m_displays;                          // the paragraphs that are displayed formulas        // formulas set, by their LaTeX, font and size
};
