// Sets a document's text in lines on pages: each paragraph broken as TeX would, in its
// own font, size, spacing, indents and alignment, with each character's own font where
// it has one; then the lines put on pages and in columns by TeX's page builder, with
// its rules for widows, orphans and hyphens at the foot of a page. (The part of
// PageCanvasView.layOutLines in the Swift TX that doesn't depend on the screen.)
//
// Not yet: headings' styles and numbers, footnotes, marginal notes, the table of
// contents and the index (Phase 7).

#pragma once

#include "layout/LineBuilder.h"
#include "model/TXFile.h"

#include <QHash>
#include <QSet>

class Typesetter
{
public:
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
        bool isFirstOfParagraph = false;
        bool startsFullColumn = false;  // it starts a column because the one before was full

        Scaled baseline() const { return top + depthOnPage; }    // below the page's top edge
    };

    // Lays out the document: the lines, on as many pages as they need.
    void setFile(const TXFile &file);

    const QList<PlacedLine> &lines() const { return m_lines; }
    int pageCount() const { return m_pageCount; }

    // A header's or footer's part on a page: its text (page number and marks put in),
    // where it starts and its baseline (from the page's top-left corner), and its font.
    struct RunningPart {
        QString text;
        Scaled x = 0;
        Scaled baseline = 0;
        LineBuilderPtr builder;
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

    // TeX's badness (tex.web section 108): about 100 times the cube of how far glue
    // must stretch, as a share of what it can. 10000 means "infinitely bad".
    static int badness(Scaled t, Scaled s);

private:
    // Where the next line goes: TeX's page builder, as it stands after the lines so far.
    struct PagePlace {
        int page = 0;
        int column = 0;
        Scaled depth = 0;               // the last baseline, below the top of the text area
        Scaled previousDepth = 0;       // how far that line's letters reach below it
        int linesOnPage = 0;            // lines so far in this column
        bool overflowed = false;        // this line began a column because the last was full
    };

    QList<LineBuilderPtr> fonts(const DocumentSettings &paragraph, const CharStyles &styles, qsizetype start,
                                qsizetype length);
    ParagraphStyle own(int paragraph) const;
    std::optional<PageBreak> pageBreakBefore(int paragraph) const;   // its own, or one it implies
    bool opensOnRight(int paragraph) const;
    bool isHeading(int paragraph) const;
    bool hasVerticalFill(const PlacedLine &line) const;

    PagePlace place(const BuiltLine &line, const PagePlace &previous, bool startsParagraph, Scaled spacing,
                    Scaled spaceAbove, Scaled boxAbove, bool startColumn, Scaled room = -1) const;
    int penalty(const PlacedLine &before, const PlacedLine &after) const;
    int bestBreak(const QList<PlacedLine> &column, const PlacedLine &next) const;   // -1: none better
    void verticalFills(QList<PlacedLine> &all) const;
    void fill(int page, int column, QList<PlacedLine> &all, bool betweenParagraphsOnly = false) const;
    void balance(int page, QList<PlacedLine> &all) const;

    void findMarks(const QStringList &paragraphs);

    DocumentSettings m_settings;
    HeadersFooters m_numbering;             // the document's, with the main matter's start
    // Each page's \leftmark and \rightmark; the pages that open a chapter (the page
    // number alone, at the foot, as LaTeX's plain style), and pages left blank.
    QList<std::pair<QString, QString>> m_marks;
    QSet<int> m_chapterPages, m_blankPages;
    QList<ParagraphStyle> m_paragraphs;
    QList<PlacedLine> m_lines;
    int m_pageCount = 1;
    QStringList m_substitutions;
    QHash<QString, LineBuilderPtr> m_builders;     // as an NSDictionary of builders by a key string
};
