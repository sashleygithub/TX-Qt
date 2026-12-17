#include "layout/Typesetter.h"

#include "layout/FontCatalog.h"

#include <algorithm>
#include <limits>

LineBuilderPtr Typesetter::builder(const QString &fontName, Scaled size, bool frenchSpacing,
                                   bool hangingPunctuation, const CharacterOverrides *style)
{
    FontSpec spec;
    const FontFace face = FontCatalog::resolve(fontName);
    spec.family = face.family;
    spec.size = size;
    spec.bold = face.bold;
    spec.italic = face.italic;
    spec.frenchSpacing = frenchSpacing;
    spec.hangingPunctuation = hangingPunctuation;
    if (style) {
        // A character's own bold or italic: the same family, bold or not.
        spec.bold = style->bold.value_or(spec.bold);
        spec.italic = style->italic.value_or(spec.italic);
        spec.caps = style->caps.value_or(Caps::Normal);
        spec.underline = style->underline.value_or(false);
        spec.strikethrough = style->strikethrough.value_or(false);
        spec.boxWidth = style->boxWidth.value_or(0);
        // \raise and \kern are kept in ems of the type: 65536 is one em.
        spec.raise = Scaled(qint64(style->raise.value_or(0)) * size / 65536);
        spec.kern = Scaled(qint64(style->kern.value_or(0)) * size / 65536);
        spec.kerning = style->kerning.value_or(-1);
    }
    if (face.substituted) {
        const QString note = fontName + " → " + face.family;
        if (!m_substitutions.contains(note))
            m_substitutions.append(note);
    }

    return builder(spec);
}

LineBuilderPtr Typesetter::builder(const FontSpec &spec)
{
    // QString::arg fills in %1, %2... as printf fills in %d.
    const QString key = QString("%1 %2 %3 %4 %5 %6 %7 %8 %9")
                            .arg(spec.family).arg(spec.size).arg(spec.bold).arg(spec.italic)
                            .arg(spec.frenchSpacing).arg(spec.hangingPunctuation).arg(int(spec.caps))
                            .arg(spec.underline).arg(spec.strikethrough)
                        + QString(" %1 %2 %3 %4").arg(spec.boxWidth).arg(spec.raise).arg(spec.kern).arg(spec.kerning);
    LineBuilderPtr &found = m_builders[key];      // a reference into the table: setting it sets the entry
    if (!found)
        found = std::make_shared<const LineBuilder>(spec);
    return found;
}

QList<LineBuilderPtr> Typesetter::fonts(const DocumentSettings &paragraph, const CharStyles &styles,
                                        qsizetype start, qsizetype length)
{
    // The builder for each character with settings of its own, nullptr for the
    // others; or an empty list when none has, which is most paragraphs.
    QList<LineBuilderPtr> result;
    bool any = false;
    for (qsizetype i = start; i < start + length && i < styles.size(); ++i) {
        const CharStyle &style = styles[i];
        if (!style || style->isEmpty()) {
            result.append(nullptr);
            continue;
        }
        any = true;
        result.append(builder(style->fontName.value_or(paragraph.fontName), style->sizeIn(paragraph.fontSize),
                              paragraph.frenchSpacing, paragraph.hangingPunctuation, &*style));
    }
    if (!any)
        result.clear();
    return result;
}

MathBoxPtr Typesetter::mathBox(const MathFormula &formula, const QString &family, Scaled size)
{
    const std::shared_ptr<const MathFont> font = MathFont::forTextFamily(family);
    const QString key = QString("%1 %2 %3 ").arg(font->familyName()).arg(size).arg(formula.display) + formula.toTeX();
    MathBoxPtr &found = m_mathBoxes[key];
    if (!found)
        found = std::make_shared<const MathBox>(MathLayout::layOut(formula, font, size));
    return found;
}

bool Typesetter::isDisplayMath(const QString &paragraph, int start, const CharStyles &styles)
{
    return paragraph.size() == 1 && paragraph[0] == QChar(LineBuilder::mathMark) && start < styles.size()
           && styles[start] && styles[start]->math && styles[start]->math->display;
}

// MARK: - Pages

Margins Typesetter::margins(int page) const
{
    // The document counts pages from 1, as the user does; the layout from 0.
    for (const PageMargins &own : m_settings.pageMargins)
        if (own.page == page + 1)
            return own.margins;
    // Mirrored margins, for a book: on left pages (the 2nd, 4th...) the left and right
    // margins change places, so the left margin is always the inner one.
    if (m_settings.mirrorMargins && page % 2 == 1)
        return m_settings.margins().mirrored();
    return m_settings.margins();
}

Scaled Typesetter::textWidth(int page) const
{
    const Margins m = margins(page);
    return m_settings.pageWidth - m.left - m.right;
}

Scaled Typesetter::textHeight(int page) const
{
    const Margins m = margins(page);
    return std::max(0, m_settings.pageHeight - m.top - m.bottom);
}

Columns Typesetter::columns(int page) const
{
    if (m_indexStartPage && page >= *m_indexStartPage)
        return Columns();                       // the index sets its own two columns
    const Columns c = m_settings.columnsOnPage(page + 1);
    return c.count >= 1 ? c : Columns();
}

Scaled Typesetter::columnWidth(int page) const
{
    const Columns c = columns(page);
    return std::max(65536, (textWidth(page) - (c.count - 1) * c.gap) / c.count);
}

Scaled Typesetter::columnOffset(int column, int page) const
{
    return column * (columnWidth(page) + columns(page).gap);
}

// MARK: - Paragraphs

ParagraphStyle Typesetter::own(int paragraph) const
{
    return paragraph < m_paragraphs.size() ? m_paragraphs[paragraph] : std::nullopt;
}

std::optional<PageBreak> Typesetter::pageBreakBefore(int paragraph) const
{
    const ParagraphStyle o = own(paragraph);
    if (!o)
        return std::nullopt;
    if (o->pageBreakBefore)
        return o->pageBreakBefore;
    // The main matter, the index and each chapter file of a book start a new page
    // (LaTeX's \mainmatter, \printindex and \include clear the page); so does a chapter.
    if (o->mainMatter == true || o->printIndex == true || o->include || o->heading == HeadingStyle::firstSection)
        return PageBreak::LeaveSpace;
    return std::nullopt;
}

bool Typesetter::opensOnRight(int paragraph) const
{
    // A chapter, the contents, the index or the main matter opens on a right page in a
    // two-sided document, with a blank left page before it if need be (LaTeX's book
    // class, openright). A book's file only starts a new page, as \include clears the
    // page and no more: a file that opens with a chapter opens on the right for its
    // chapter, and one that doesn't (the back of a title page) may fall on the left.
    const ParagraphStyle o = own(paragraph);
    if (!o || m_settings.openAnyPage || !(m_settings.mirrorMargins || m_settings.headers.twoSided))
        return false;
    return o->heading == HeadingStyle::firstSection || o->contents == true || o->printIndex == true
           || o->mainMatter == true;
}

bool Typesetter::isHeading(int paragraph) const
{
    const ParagraphStyle o = own(paragraph);
    return o && o->heading && *o->heading >= 1 && *o->heading <= HeadingStyle::levels;
}

bool Typesetter::hasVerticalFill(const PlacedLine &line) const
{
    const ParagraphStyle o = own(line.paragraph);
    return line.isFirstOfParagraph && o && o->vfillBefore == true;
}

// MARK: - The page builder

int Typesetter::badness(Scaled t, Scaled s)
{
    if (t <= 0)
        return 0;
    if (s <= 0)
        return 10000;
    qint64 r;
    if (t <= 7230584)
        r = qint64(t) * 297 / s;
    else if (s >= 1663497)
        r = t / (s / 297);
    else
        r = t;
    if (r > 1290)
        return 10000;
    return int((r * r * r + 0400000) / 01000000);     // C's octal, as tex.web writes it
}

// Put one line below the lines so far, or at the top of the next column or page if it
// doesn't fit (or `startColumn` says it must). `room` is how tall a column may be, if
// not the page's text area (for balancing columns); -1 for the text area.
Typesetter::PagePlace Typesetter::place(const BuiltLine &line, const PagePlace &previous, bool startsParagraph,
                                        Scaled spacing, Scaled spaceAbove, Scaled boxAbove, bool startColumn,
                                        Scaled room, bool keepAbove) const
{
    PagePlace next = previous;
    next.overflowed = false;
    next.added.clear();
    if (previous.linesOnPage == 0) {
        // The first line of a column: one line spacing below the top, or lower if its
        // letters are taller (TeX's \topskip). The space above a paragraph is dropped
        // at the top of a page, as TeX drops glue at a page break; a \vbox stays, and
        // so does the space above a heading (`keepAbove`), as LaTeX's \vspace* keeps
        // the space above a chapter's title.
        next.depth = std::max(spacing, line.height) + boxAbove + (keepAbove ? spaceAbove : 0);
    } else {
        Scaled depth = previous.depth;
        // \parskip above every paragraph but the first on the page, then \baselineskip.
        if (startsParagraph)
            depth += spaceAbove;
        depth += boxAbove;
        // TeX's rule for the space between lines (tex.web section 679): baselines are
        // \baselineskip apart, unless that leaves less than \lineskiplimit (0pt)
        // between the letters; then they are \lineskip (1pt) apart instead.
        if (spacing - previous.previousDepth - line.height < 0)
            depth += previous.previousDepth + 65536 + line.height;
        else
            depth += spacing;
        // A line whose baseline would fall below the text area starts the next column
        // or page. (Its descenders may hang below, as TeX's \maxdepth allows.)
        const Scaled height = room >= 0 ? room : textHeight(previous.page);
        // The column's footnotes, if it has any, take the room at its foot.
        const bool full = height > 0 && depth > height - footnoteHeight(previous.footLines);
        if (full || startColumn) {
            if (previous.column + 1 < columns(previous.page).count) {
                next.column += 1;
            } else {
                next.page += 1;
                next.column = 0;
            }
            next.linesOnPage = 0;
            next.footLines = 0;
            next.depth = std::max(spacing, line.height) + (keepAbove ? spaceAbove : 0);
            next.overflowed = full && !startColumn;
        } else {
            next.depth = depth;
        }
    }
    next.linesOnPage += 1;
    next.previousDepth = line.depth;
    return next;
}

// The penalty for breaking the page between two lines, as TeX puts it between the
// lines of a paragraph (tex.web section 890): nothing between paragraphs; after a
// paragraph's first line, \clubpenalty; before its last, \widowpenalty; after a line
// ending with a hyphen, \brokenpenalty.
int Typesetter::penalty(const PlacedLine &before, const PlacedLine &after) const
{
    // Never a break after a heading; a break just before one is welcome (LaTeX's
    // \@secpenalty, -300).
    if (isHeading(before.paragraph))
        return 10000;
    const ParagraphStyle o = own(before.paragraph);
    if (before.paragraph == after.paragraph && o && o->printIndex == true)
        return 0;
    // In the table of contents: never after a line it keeps with the next (a chapter's
    // entry, a title, a line of an entry that goes on); elsewhere freely.
    if (before.paragraph == after.paragraph && o && o->contents == true)
        return m_contentsKeep.value(before.paragraph).contains(before.lineInParagraph) ? 10000 : 0;
    // Never just before a displayed formula (plain TeX's \predisplaypenalty=10000):
    // it stays on the page with the words that lead into it.
    if (after.lineInParagraph == 0 && m_displays.contains(after.paragraph))
        return 10000;
    if (after.lineInParagraph == 0)
        return isHeading(after.paragraph) ? -300 : 0;
    int p = 0;
    if (after.lineInParagraph == 1)
        p += m_settings.clubPenalty;
    if (after.lineInParagraph == after.paragraphLineCount - 1)
        p += m_settings.widowPenalty;
    if (before.line.endsWithHyphen)
        p += m_settings.brokenPenalty;
    return p;
}

// A column has just filled: `column` holds its lines, `next` is the line that didn't
// fit. TeX chooses, of all the places the column could break, the one that costs
// least (tex.web section 1005): cost = badness + penalty, where the badness says how
// far the spaces between paragraphs must stretch to bring the last line down to where
// the column would otherwise end. Of breaks that cost the same, the later wins. The
// result is the index in `column` of the line that should begin the next column
// instead, or -1 to break just before `next`.
int Typesetter::bestBreak(const QList<PlacedLine> &column, const PlacedLine &next) const
{
    if (column.size() <= 1)
        return -1;
    const Scaled paragraphStretch = 65536;          // plain TeX's \parskip: 0pt plus 1pt
    const PlacedLine &last = column.last();
    int leastCost = std::numeric_limits<int>::max();
    int best = -1;
    Scaled stretch = 0;
    for (int i = 1; i <= column.size(); ++i) {
        if (i >= 2 && column[i - 1].lineInParagraph == 0)
            stretch += paragraphStretch;
        const PlacedLine &after = i < column.size() ? column[i] : next;
        const int p = penalty(column[i - 1], after);
        if (p >= 10000)
            continue;
        const int b = badness(last.depthOnPage - column[i - 1].depthOnPage, stretch);
        const int cost = b < 10000 ? b + p : 100000;
        if (cost <= leastCost) {
            leastCost = cost;
            best = i;
        }
    }
    if (best < 0 || best == column.size())
        return -1;
    return best;
}

// TeX's \vfill: in each column with vertical fills, the room below its last line is
// shared out evenly among them. A fill at the top of a column stays (LaTeX's
// \vspace*), so that a title can be pushed down the page.
void Typesetter::verticalFills(QList<PlacedLine> &all) const
{
    QSet<int> done;                                     // page * 1000 + column
    for (const PlacedLine &line : std::as_const(all)) {
        if (!hasVerticalFill(line))
            continue;
        const int key = line.page * 1000 + line.column;
        if (done.contains(key))
            continue;
        done.insert(key);
        QList<int> onPage, fills;
        for (int i = 0; i < all.size(); ++i) {
            if (all[i].page == line.page && all[i].column == line.column) {
                onPage.append(i);
                if (hasVerticalFill(all[i]))
                    fills.append(i);
            }
        }
        const Scaled extra = textHeight(line.page) - footnoteRoom(line.page, line.column) - all[onPage.last()].depthOnPage;
        if (extra <= 0)
            continue;
        Scaled shift = 0;
        int fillNumber = 0;
        for (int i : onPage) {
            if (fillNumber < fills.size() && fills[fillNumber] == i) {
                shift = Scaled(qint64(extra) * (fillNumber + 1) / fills.size());
                fillNumber += 1;
            }
            all[i].depthOnPage += shift;
        }
    }
}

// Space out a column's lines so that its last baseline is at the bottom of the text
// area: the room left goes into the spaces between paragraphs (where TeX's \parskip
// would stretch), or, with only one paragraph, between its lines (unless
// `betweenParagraphsOnly`).
void Typesetter::fill(int page, int column, QList<PlacedLine> &all, bool betweenParagraphsOnly) const
{
    QList<int> onPage;
    for (int i = 0; i < all.size(); ++i)
        if (all[i].page == page && all[i].column == column)
            onPage.append(i);
    if (onPage.size() <= 1)
        return;
    // Down to the column's footnotes, if it has any.
    const Scaled extra = textHeight(page) - footnoteRoom(page, column) - all[onPage.last()].depthOnPage;
    if (extra <= 0)
        return;
    QList<int> gaps;
    for (int i : onPage)
        if (i != onPage.first() && all[i].isFirstOfParagraph)
            gaps.append(i);
    if (gaps.isEmpty()) {
        if (betweenParagraphsOnly)
            return;
        gaps = onPage.mid(1);
    }
    Scaled shift = 0;
    int gapNumber = 0;
    for (int i : onPage) {
        if (gapNumber < gaps.size() && gaps[gapNumber] == i) {
            // An even share, rounded so that the shares add up to exactly `extra`.
            shift = Scaled(qint64(extra) * (gapNumber + 1) / gaps.size());
            gapNumber += 1;
        }
        all[i].depthOnPage += shift;
    }
}

// Balance the columns of a page: as nearly the same height as they can be, the last
// no taller than the others, as the multicol package does at the end of a document.
// TX tries shorter and shorter columns (halving the difference each time) to find the
// shortest that still holds the page's lines, then lets them grow a line at a time if
// a widow or orphan would be left at the foot of one.
void Typesetter::balance(int page, QList<PlacedLine> &all) const
{
    const int count = columns(page).count;
    QList<int> indices;
    for (int i = 0; i < all.size(); ++i)
        if (all[i].page == page)
            indices.append(i);
    if (count <= 1 || indices.size() <= 1 || textHeight(page) <= 0)
        return;
    // Not a page with a break of the user's, or a vertical fill.
    for (int k = 0; k < indices.size(); ++k) {
        const PlacedLine &line = all[indices[k]];
        if (k > 0 && line.isFirstOfParagraph && own(line.paragraph) && own(line.paragraph)->pageBreakBefore)
            return;
        if (hasVerticalFill(line))
            return;
    }
    // Nor one with footnotes (they were put under the lines that refer to them).
    for (int c = 0; c < count; ++c)
        if (footnoteRoom(page, c) > 0)
            return;
    // Where the lines would go in columns `room` tall; empty if they need more columns
    // than the page has. C++ idiom: a lambda that captures by reference ([&]) can read
    // and change the variables around it, like a block with __block variables.
    auto lay = [&](Scaled room) {
        QList<PagePlace> result;
        PagePlace spot;
        spot.page = page;
        for (int i : indices) {
            const PlacedLine &l = all[i];
            spot = place(l.line, spot, l.isFirstOfParagraph && !result.isEmpty(), l.lineSpacing, l.spaceAbove,
                         l.boxAbove, false, room, l.keepsSpaceAbove);
            if (spot.page != page)
                return QList<PagePlace>();
            result.append(spot);
        }
        return result;
    };
    const Scaled full = textHeight(page);
    QList<PagePlace> best = lay(full);
    if (best.isEmpty())
        return;
    Scaled low = 0, high = full;                // `high` fits; `low` doesn't (or is 0)
    while (high - low > 1) {
        const Scaled middle = (low + high) / 2;
        QList<PagePlace> laid = lay(middle);
        if (!laid.isEmpty()) {
            best = laid;
            high = middle;
        } else {
            low = middle;
        }
    }
    // Let the columns grow until no column ends with a forbidden break.
    Scaled room = high;
    for (int tries = 0; tries < indices.size(); ++tries) {
        QList<PagePlace> laid = lay(room);
        if (laid.isEmpty())
            break;
        int bad = -1;
        for (int k = 1; k < laid.size(); ++k) {
            if (laid[k].column != laid[k - 1].column && penalty(all[indices[k - 1]], all[indices[k]]) >= 10000) {
                bad = k;
                break;
            }
        }
        if (bad < 0) {
            best = laid;
            break;
        }
        const PlacedLine &l = all[indices[bad]];
        const PagePlace longer = place(l.line, laid[bad - 1], l.isFirstOfParagraph, l.lineSpacing, l.spaceAbove,
                                       l.boxAbove, false, std::numeric_limits<Scaled>::max() / 4,
                                       l.keepsSpaceAbove);
        room = std::max(room + 1, longer.depth);
        if (room > full)
            break;
    }
    const Margins m = margins(page);
    for (int k = 0; k < indices.size(); ++k) {
        PlacedLine &l = all[indices[k]];
        l.column = best[k].column;
        l.left = m.left + columnOffset(l.column, page);
        l.depthOnPage = best[k].depth;
    }
}

// MARK: - Laying out the document

void Typesetter::setFile(const TXFile &file)
{
    layOut(file);
    bool any = false;
    bool index = false;
    for (const ParagraphStyle &o : file.paragraphs) {
        any = any || (o && (o->contents == true || o->printIndex == true));
        index = index || (o && o->printIndex == true);
    }
    // An index taken out: its pages have their columns back.
    if (m_indexStartPage && !index) {
        m_indexStartPage.reset();
        layOut(file);
    }
    // A table of contents shows the pages its sections fall on, which it can move (it
    // takes room itself). LaTeX needs a second run for that; TX looks at where they
    // fell and lays the pages out again until the numbers agree (once, as a rule). An
    // index likewise shows the pages its markers fall on.
    if (!any) {
        m_contentsPages.clear();
        m_indexPages.clear();
        return;
    }
    for (int run = 0; run < 3; ++run) {
        QHash<int, int> pages, markers;
        std::optional<int> start;
        for (const PlacedLine &line : std::as_const(m_lines)) {
            if (line.isFirstOfParagraph && isHeading(line.paragraph))
                pages.insert(line.paragraph, line.page);
            if (line.isFirstOfParagraph && !start && own(line.paragraph) && own(line.paragraph)->printIndex == true)
                start = line.page;
            for (const LineItem &item : line.line.items) {
                const int c = line.paragraphStart + item.start;
                if (item.kind == LineItem::Kind::HBox && c >= 0 && c < file.styles.size() && file.styles[c]
                    && file.styles[c]->indexEntry)
                    markers.insert(c, line.page);
            }
        }
        if (pages == m_contentsPages && markers == m_indexPages && start == m_indexStartPage)
            break;
        m_contentsPages = pages;
        m_indexPages = markers;
        m_indexStartPage = start;
        layOut(file);
    }
}

void Typesetter::layOut(const TXFile &file)
{
    m_settings = file.settings;
    // m_numbering (with the main matter's start) is kept from the last layout until
    // findMarks: the table of contents and the index number their pages with it.
    m_paragraphs = file.paragraphs;
    m_substitutions.clear();
    const DocumentSettings &document = file.settings;

    const QStringList paragraphs = file.text.split('\n');
    m_displays.clear();
    m_contentsKeep.clear();
    for (int p = 0, start = 0; p < paragraphs.size(); start += int(paragraphs[p].size()) + 1, ++p)
        if (isDisplayMath(paragraphs[p], start, file.styles))
            m_displays.insert(p);
    const QStringList numbers = headingNumbers(paragraphs);
    QList<PlacedLine> all;
    PagePlace spot;                             // where the next line goes
    QList<std::pair<int, int>> pagesToFill;     // columns ended by a break that fills them
    // Lines moved to the next column to keep a widow or orphan off a page.
    QSet<std::pair<int, int>> earlyBreaks;      // (paragraph, line)
    // How things stood at the start of each paragraph, for going back to it.
    struct Start {
        PagePlace spot;
        qsizetype lines = 0, fills = 0;
        int start = 0;
    };
    QList<Start> starts;
    int goingBack = 0;                          // a guard against going back forever
    int paragraphStart = 0;
    int index = 0;

    // Footnotes: each mark's footnote, in the order of the marks, with its number (from
    // 1 again at each chapter in a document with chapters, as in LaTeX's book class;
    // straight through otherwise, as in its article class).
    struct Note {
        int character;
        int number;
        std::shared_ptr<const Footnote> footnote;
    };
    QList<Note> notes;
    QHash<int, int> noteAt;                     // a mark's place in the text: its footnote
    m_footnoteNumbers.clear();
    {
        bool chapters = false;
        for (int p = 0; p < m_paragraphs.size(); ++p)
            chapters = chapters || (own(p) && own(p)->heading == HeadingStyle::firstSection);
        int p = 0, number = 0;
        for (int c = 0; c < file.text.size() && c < file.styles.size(); ++c) {
            const QChar ch = file.text[c];
            if (ch == '\n') {
                p += 1;
                if (chapters && own(p) && own(p)->heading == HeadingStyle::firstSection)
                    number = 0;
                continue;
            }
            if (ch == QChar(LineBuilder::footnoteMark) && file.styles[c] && file.styles[c]->footnote) {
                number += 1;
                noteAt.insert(c, int(notes.size()));
                notes.append({c, number, file.styles[c]->footnote});
                m_footnoteNumbers.insert(c, number);
            }
        }
    }
    // The characters' settings, with each footnote mark a box as wide as its number.
    CharStyles styles = file.styles;
    const LineBuilderPtr footBuilder = footnoteBuilder();
    // A footnote's lines at the measure `width`, as LaTeX's \@makefntext sets them: the
    // first line indented 1.8em (the number goes at the end of the indent), later
    // paragraphs 1em.
    auto body = [&](int note, Scaled width) {
        return noteLines(*notes[note].footnote, width, footBuilder->quad() * 18 / 10, footBuilder->quad(),
                         document.alignment);
    };
    // After a line is placed: its footnotes go at the foot of its column, as many
    // lines of them as fit there (TeX's insertions, with \vsplit for one too long).
    // The rest of a split footnote, and any after it, wait for the next column or
    // page, and go at its foot before anything else.
    auto placeFootnotes = [&](const BuiltLine &line, int start, const PagePlace &here) {
        PagePlace s = here;
        QList<int> marks;
        if (!noteAt.isEmpty()) {
            for (const LineItem &item : line.items)
                if (item.kind == LineItem::Kind::HBox && item.length == 1 && noteAt.contains(start + item.start))
                    marks.append(noteAt.value(start + item.start));
        }
        const Scaled height = textHeight(s.page);
        if (height <= 0 || (marks.isEmpty() && (s.held.isEmpty() || s.linesOnPage != 1)))
            return s;
        const Scaled width = columnWidth(s.page);
        const Scaled limit = Scaled(8 * 72.27 * 65536);       // \dimen\footins: at most 8 inches
        auto add = [&](const FootPiece &piece) {
            // Once one footnote waits, those after it wait too, so that they keep
            // their order (TeX holds over every later insertion once one is split).
            if (!s.held.isEmpty()) {
                s.held.append(piece);
                return;
            }
            const Scaled room = std::min(height - s.depth, limit) - 12 * 65536;
            const int fit = std::max(0, room / footnoteSpacing() - s.footLines);
            const int n = std::min(fit, piece.count);
            if (n > 0) {
                s.added.append({piece.note, piece.from, n, piece.width});
                s.footLines += n;
            }
            if (n < piece.count)
                s.held.append({piece.note, piece.from + n, piece.count - n, piece.width});
        };
        // At the top of a column: first what waits from the column before.
        if (s.linesOnPage == 1 && !s.held.isEmpty()) {
            const QList<FootPiece> waiting = s.held;
            s.held.clear();
            for (const FootPiece &piece : waiting)
                add(piece);
        }
        for (int n : marks)
            add({n, 0, int(body(n, width).size()), width});
        return s;
    };

    while (index < paragraphs.size()) {
        const QString &text = paragraphs[index];
        starts.resize(index);                   // forget what came after, when going back
        starts.append({spot, all.size(), pagesToFill.size(), paragraphStart});

        // A page break before the paragraph starts the next page (unless the page is
        // still empty, as TeX's \eject does nothing on an empty page).
        if (const std::optional<PageBreak> pageBreak = pageBreakBefore(index); pageBreak && spot.linesOnPage > 0) {
            const QList<FootPiece> waiting = spot.held;     // footnotes waiting go on to the next page
            if (*pageBreak == PageBreak::FillPage)
                pagesToFill.append({spot.page, spot.column});
            if (*pageBreak == PageBreak::Column && spot.column + 1 < columns(spot.page).count) {
                const int page = spot.page, column = spot.column + 1;
                spot = PagePlace();
                spot.page = page;
                spot.column = column;
            } else {
                const int page = spot.page + 1;
                spot = PagePlace();
                spot.page = page;
                // An opening on a left page: leave it blank, and open on the next.
                if (opensOnRight(index) && spot.page % 2 == 1)
                    spot.page += 1;
            }
            spot.held = waiting;
        }

        const ParagraphStyle ownStyle = own(index);
        DocumentSettings settings = document.applying(ownStyle);
        // A heading or section takes its look from its level's style (Format > Style >
        // Edit Style…), and where that says nothing, from TX's defaults, as LaTeX's
        // classes set them: bold, larger, with space above and below.
        CharacterOverrides look;
        const bool heading = isHeading(index);
        const bool isChapter = heading && ownStyle->heading == HeadingStyle::firstSection;
        // The space below a heading of a level: its style's own, or TX's (HeadingStyle).
        auto spaceBelow = [&document](int level) {
            return document.headings.value(level - 1).spaceBelow.value_or(
                HeadingStyle::autoSpaceBelow(level, document.lineSpacing));
        };
        // A heading's space above, when neither it nor its style has one of its own, is
        // chosen once its lines are known (HeadingStyle::autoSpaceAbove).
        bool autoAbove = false;
        if (heading) {
            const int level = *ownStyle->heading;
            const ParagraphOverrides &o = *ownStyle;
            const HeadingStyle style = document.headings.value(level - 1);
            const Scaled size = o.fontSize.value_or(
                style.font && style.font->fontSize ? *style.font->fontSize
                                                   : HeadingStyle::defaultSize(level, document.fontSize));
            settings.fontSize = size;
            if (!o.fontName && style.font && style.font->fontName)
                settings.fontName = *style.font->fontName;
            look.bold = o.fontName ? true : (style.font ? style.font->bold.value_or(true) : true);
            if (style.font) {
                look.italic = style.font->italic;
                look.caps = style.font->caps;
                look.underline = style.font->underline;
                look.strikethrough = style.font->strikethrough;
            }
            settings.alignment = o.alignment.value_or(style.alignment.value_or(HeadingStyle::defaultAlignment(level)));
            const Scaled spacing = o.lineSpacing.value_or(
                HeadingStyle::lineSpacing(size, document.fontSize, document.lineSpacing));
            settings.lineSpacing = spacing;
            const std::optional<Scaled> ownAbove = o.paragraphSpacing ? o.paragraphSpacing : style.spaceAbove;
            settings.paragraphSpacing = ownAbove.value_or(0);
            autoAbove = !ownAbove;
            settings.firstLineIndent = o.firstLineIndent.value_or(0);
            settings.hangingIndent = o.hangingIndent.value_or(0);
        }
        LineBuilderPtr paragraphBuilder = builder(settings.fontName, settings.fontSize, settings.frenchSpacing,
                                                  settings.hangingPunctuation, heading ? &look : nullptr);
        // A displayed formula ($$...$$): centered, with TeX's \abovedisplayskip above
        // it and \belowdisplayskip below (12pt in a 10pt document).
        const bool display = isDisplayMath(text, paragraphStart, file.styles);
        const bool afterDisplay = index > 0 && isDisplayMath(paragraphs[index - 1],
                                                              paragraphStart - int(paragraphs[index - 1].size()) - 1,
                                                              file.styles);
        if (display) {
            settings.alignment = Alignment::Centered;
            settings.firstLineIndent = 0;
            settings.hangingIndent = 0;
        }
        const Scaled spacing = settings.lineSpacing;
        Scaled spaceAbove = settings.paragraphSpacing;
        if (display || afterDisplay)
            spaceAbove += settings.fontSize * 12 / 10;
        // After a heading, the space below it (a heading right after another too),
        // unless the paragraph has a space above of its own (Paragraph Settings).
        if (index > 0 && isHeading(index - 1)) {
            if (!(ownStyle && ownStyle->paragraphSpacing))
                spaceAbove = spaceBelow(*own(index - 1)->heading);
            autoAbove = false;
        }
        const Scaled boxAbove = ownStyle ? ownStyle->vboxBefore.value_or(0) : 0;
        LineBuilder::BreakOptions options;
        options.indents.left = settings.leftIndent;
        options.indents.right = settings.rightIndent;
        options.indents.firstLine = settings.firstLineIndent;
        options.indents.hanging = settings.hangingIndent;
        options.alignment = settings.alignment;
        // Footnote marks: boxes as wide as their numbers.
        if (!noteAt.isEmpty()) {
            for (int c = paragraphStart; c < paragraphStart + text.size(); ++c) {
                if (!noteAt.contains(c))
                    continue;
                const Scaled size = styles[c]->sizeIn(settings.fontSize);
                styles[c]->boxWidth = footnoteMarkBuilder(*paragraphBuilder, size)->width(QString::number(m_footnoteNumbers.value(c)));
            }
        }
        // A drop cap (LaTeX's lettrine): the first letter sunk so many lines, and the
        // rest of the first word in small capitals.
        CharStyles shown;
        const CharStyles *layoutStyles = &styles;
        if (ownStyle && ownStyle->dropCapLines && *ownStyle->dropCapLines >= 2 && !heading) {
            options.dropCap = DropCap{*ownStyle->dropCapLines, spacing};
            if (!text.isEmpty() && text[0].isLetterOrNumber()) {
                shown = styles;
                shown.resize(std::max(qsizetype(shown.size()), qsizetype(file.text.size())));
                for (int k = 1; k < text.size() && (text[k].isLetterOrNumber() || text[k] == '\'' || text[k] == QChar(0x2019)); ++k) {
                    CharStyle &s = shown[paragraphStart + k];
                    if (!s)
                        s = CharacterOverrides();
                    if (!s->caps)
                        s->caps = Caps::SmallCaps;
                }
                layoutStyles = &shown;
            }
        }
        options.fonts = fonts(settings, *layoutStyles, paragraphStart, text.size());
        // The formulas, each set in the math font that goes with the paragraph's.
        for (int k = 0; k < text.size(); ++k) {
            const int c = paragraphStart + k;
            if (text[k] != QChar(LineBuilder::mathMark) || c >= file.styles.size() || !file.styles[c]
                || !file.styles[c]->math)
                continue;
            const Scaled size = file.styles[c]->sizeIn(settings.fontSize);
            options.maths.insert(k, mathBox(*file.styles[c]->math, paragraphBuilder->spec().family, size));
        }
        options.hyphenate = !heading;                     // headings are never hyphenated
        // A section's number before its title; a chapter's on a line of its own above
        // it ("Chapter 1"). A numbered section's later lines line up after its number,
        // as LaTeX's \@hangfrom sets them (unless it is centered).
        if (!numbers.value(index).isEmpty()) {
            const QString word = ownStyle->book == true ? QStringLiteral("Book ") : QStringLiteral("Chapter ");
            options.label = isChapter ? word + numbers[index] : numbers[index];
            options.labelAbove = isChapter;
            const bool flushLeft = settings.alignment == Alignment::RaggedRight || settings.alignment == Alignment::Justified;
            if (!isChapter && !ownStyle->hangingIndent && flushLeft)
                options.indents.hanging = paragraphBuilder->labelItem(*options.label).width;
        }

        // Each line is as wide as the column of the page it falls on. Which page that
        // is depends on how the paragraph breaks, and the breaks on the widths: so
        // break it to this page's width, see where the lines fall, and if some fall on
        // a page with other margins, break it again with those widths (as \parshape),
        // until they agree (a few times at most; once with the same margins throughout).
        QList<Scaled> widths{columnWidth(spot.page)};
        QList<BuiltLine> lines;
        QList<PagePlace> places;
        for (int attempt = 0; attempt < 4; ++attempt) {
            options.lineHsizes = widths.size() > 1 ? widths : QList<Scaled>();
            if (ownStyle && ownStyle->contents == true) {
                QSet<int> keep;
                lines = contentsLines(paragraphs, file.styles, numbers, widths[0], paragraphBuilder, keep);
                if (!m_contentsTitle.isEmpty()) {
                    // The title stays with the first entry: the keepers move down past it.
                    const QList<BuiltLine> title = titleLines(m_contentsTitle, widths[0], paragraphBuilder);
                    QSet<int> shifted;
                    for (int k = 0; k < title.size(); ++k)
                        shifted.insert(k);
                    for (int k : std::as_const(keep))
                        shifted.insert(k + int(title.size()));
                    keep = shifted;
                    lines = title + lines;
                }
                m_contentsKeep.insert(index, keep);
            }
            else if (ownStyle && ownStyle->printIndex == true)
                lines = indexLines(widths[0], paragraphBuilder, spacing, spot.page, file.styles);
            else
                lines = paragraphBuilder->breakLines(text, widths[0], options);
            if (autoAbove) {
                const int level = *ownStyle->heading;
                spaceAbove = HeadingStyle::autoSpaceAbove(level, document.lineSpacing,
                                                          Scaled(spacing * qint64(lines.size())), spaceBelow(level));
            }
            places.clear();
            PagePlace next = spot;
            for (int k = 0; k < lines.size(); ++k) {
                next = place(lines[k], next, k == 0, spacing, spaceAbove, k == 0 ? boxAbove : 0,
                             earlyBreaks.contains({index, k}), -1, heading && k == 0);
                next = placeFootnotes(lines[k], paragraphStart, next);
                places.append(next);
            }
            QList<Scaled> needed;
            for (const PagePlace &p : places)
                needed.append(columnWidth(p.page));
            // As \parshape takes them: the last width stands for all the lines after it.
            while (needed.size() > 1 && needed[needed.size() - 1] == needed[needed.size() - 2])
                needed.removeLast();
            if (needed == widths)
                break;
            widths = needed;
        }
        if (index < paragraphs.size() - 1)
            lines.last().endsParagraph = true;          // Return was typed here

        QList<PlacedLine> placed;
        for (int k = 0; k < lines.size(); ++k) {
            const PagePlace &here = places[k];
            PlacedLine l;
            l.line = lines[k];
            l.builder = paragraphBuilder;
            l.paragraph = index;
            l.paragraphStart = paragraphStart;
            l.lineInParagraph = k;
            l.paragraphLineCount = int(lines.size());
            l.page = here.page;
            l.column = here.column;
            l.left = margins(here.page).left + columnOffset(here.column, here.page);
            l.measure = columnWidth(here.page);
            l.depthOnPage = here.depth;
            l.top = margins(here.page).top;
            l.lineSpacing = spacing;
            l.spaceAbove = spaceAbove;
            l.boxAbove = k == 0 ? boxAbove : 0;
            l.keepsSpaceAbove = heading && k == 0;
            l.isFirstOfParagraph = k == 0;
            l.startsFullColumn = here.overflowed;
            l.footnotes = here.added;
            placed.append(l);
        }

        // Did a column fill up in this paragraph? Then see whether an earlier break
        // would be better. If one is, the layout starts again from the moved line's
        // paragraph, and the columns after it are looked at in turn.
        bool wentBack = false;
        for (int k = 0; k < places.size() && goingBack < 4 * paragraphs.size() + 100; ++k) {
            if (!places[k].overflowed)
                continue;
            // The column that filled: the lines before line k in its page and column.
            const int page = k > 0 ? places[k - 1].page : spot.page;
            const int col = k > 0 ? places[k - 1].column : spot.column;
            QList<PlacedLine> column;
            for (int i = int(all.size()) - 1; i >= 0 && all[i].page == page && all[i].column == col; --i)
                column.prepend(all[i]);
            for (int j = 0; j < k; ++j)
                if (placed[j].page == page && placed[j].column == col)
                    column.append(placed[j]);
            const int b = bestBreak(column, placed[k]);
            if (b >= 0) {
                const PlacedLine &moved = column[b];
                earlyBreaks.insert({moved.paragraph, moved.lineInParagraph});
                goingBack += 1;
                const int back = moved.paragraph;
                spot = starts[back].spot;
                all.resize(starts[back].lines);
                pagesToFill.resize(starts[back].fills);
                paragraphStart = starts[back].start;
                index = back;
                wentBack = true;
                break;
            }
        }
        if (wentBack)
            continue;
        all += placed;
        if (!places.isEmpty())
            spot = places.last();
        paragraphStart += int(text.size()) + 1;           // and the "\n"
        index += 1;
    }

    // Footnotes still waiting at the end of the text go on in the columns after it, on
    // pages of their own if need be (as LaTeX's \end{document} does).
    struct Piece {
        int page, column;
        FootPiece piece;
    };
    QList<Piece> pieces;
    for (const PlacedLine &line : std::as_const(all))
        for (const FootPiece &piece : line.footnotes)
            pieces.append({line.page, line.column, piece});
    if (textHeight(0) > 0) {
        QList<FootPiece> waiting = spot.held;
        int page = spot.page, column = spot.column;
        while (!waiting.isEmpty() && page < spot.page + 10000) {
            if (column + 1 < columns(page).count) {
                column += 1;
            } else {
                page += 1;
                column = 0;
            }
            const Scaled limit = Scaled(8 * 72.27 * 65536);
            const int capacity = std::max(1, (std::min(textHeight(page), limit) - 12 * 65536) / footnoteSpacing());
            int used = 0;
            QList<FootPiece> still;
            for (const FootPiece &piece : waiting) {
                if (!still.isEmpty()) {
                    still.append(piece);
                    continue;
                }
                const int n = std::min(capacity - used, piece.count);
                if (n > 0) {
                    pieces.append({page, column, {piece.note, piece.from, n, piece.width}});
                    used += n;
                }
                if (n < piece.count)
                    still.append({piece.note, piece.from + n, piece.count - n, piece.width});
            }
            waiting = still;
        }
    }
    // Where the footnotes go. In each column, the baseline of the last footnote line is
    // at the bottom of the text area (as LaTeX's footnotes end there), the lines a
    // footnote line spacing apart; above them, a rule two fifths of the column wide.
    QHash<int, int> linesInColumn;                      // page * 1000 + column
    for (const Piece &p : std::as_const(pieces))
        linesInColumn[p.page * 1000 + p.column] += p.piece.count;
    m_footnoteRoom.clear();
    for (auto it = linesInColumn.cbegin(); it != linesInColumn.cend(); ++it)
        m_footnoteRoom.insert(it.key(), footnoteHeight(it.value()));
    m_footnoteLines.clear();
    m_footnoteRules.clear();
    QHash<int, int> linesDone;
    for (const Piece &p : std::as_const(pieces)) {
        const int key = p.page * 1000 + p.column;
        const int total = linesInColumn.value(key);
        const Scaled left = margins(p.page).left + columnOffset(p.column, p.page);
        const Scaled top = margins(p.page).top;
        const Scaled bottom = textHeight(p.page);
        int k = linesDone.value(key);
        if (k == 0) {
            // The rule: 3pt above the top of the first footnote line.
            const Scaled firstBaseline = bottom - (total - 1) * footnoteSpacing();
            m_footnoteRules.append({p.page, left, top + firstBaseline - footnoteSpacing() * 7 / 10 - 3 * 65536,
                                    columnWidth(p.page) * 2 / 5});
        }
        const QList<BuiltLine> lines = body(p.piece.note, p.piece.width);
        const Note &note = notes[p.piece.note];
        for (int i = p.piece.from; i < std::min(p.piece.from + p.piece.count, int(lines.size())); ++i) {
            NoteLine foot;
            foot.line.line = lines[i];
            foot.line.builder = footBuilder;
            foot.line.paragraph = -1;
            foot.line.paragraphStart = -1000000;
            foot.line.page = p.page;
            foot.line.column = p.column;
            foot.line.left = left;
            foot.line.measure = p.piece.width;
            foot.line.top = top;
            foot.line.depthOnPage = bottom - (total - 1 - k) * footnoteSpacing();
            foot.line.lineSpacing = footnoteSpacing();
            foot.character = note.character;
            foot.number = i == 0 ? note.number : 0;
            m_footnoteLines.append(foot);
            k += 1;
        }
        linesDone[key] = k;
    }

    // Vertical fills first: they take all the room left in their columns.
    verticalFills(all);
    for (const auto &[page, column] : pagesToFill)      // C++17: a pair taken apart, as in Swift
        fill(page, column, all);
    // Flush bottoms (TeX's \flushbottom): a column that ended because it was full, or
    // was cut short for a widow or orphan, has the spaces between its paragraphs
    // stretched so that its last line is at the foot of the column. Columns ended by
    // a break of the user's, and the last page, keep their natural spacing.
    for (int i = 1; i < all.size(); ++i) {
        if (all[i].startsFullColumn || earlyBreaks.contains({all[i].paragraph, all[i].lineInParagraph}))
            fill(all[i - 1].page, all[i - 1].column, all, true);
    }
    // Balance the columns of the last page, and of pages ended by a page break that
    // leaves the rest of the page empty.
    if (!all.isEmpty() && textHeight(0) > 0) {
        QList<int> pages{all.last().page};
        for (int i = 1; i < all.size(); ++i) {
            if (!all[i].isFirstOfParagraph || (all[i].page == all[i - 1].page && all[i].column == all[i - 1].column))
                continue;
            if (pageBreakBefore(all[i].paragraph) == PageBreak::LeaveSpace && !pages.contains(all[i - 1].page))
                pages.append(all[i - 1].page);
        }
        std::sort(pages.begin(), pages.end());
        for (int page : pages)
            balance(page, all);
    }

    m_lines = all;
    m_marginLines.clear();
    if (textHeight(0) > 0)
        placeMarginNotes(all, file.styles);
    m_pageCount = all.isEmpty() ? 1 : all.last().page + 1;
    for (const NoteLine &foot : std::as_const(m_footnoteLines))
        m_pageCount = std::max(m_pageCount, foot.line.page + 1);
    findMarks(paragraphs, file.styles);
}

// MARK: - Headers and footers

QStringList Typesetter::headingNumbers(const QStringList &paragraphs) const
{
    // Section 1, 2, 3...; under it 1.1, 1.2...; then 1.1.1. With chapters (the book
    // class), the chapter comes first: 1, 1.1, 1.1.1, 1.1.1.1. Each section starts the
    // count of the levels below it again. None for body text, headings 1 to 3, an
    // unnumbered section (\section*) or a level whose style is unnumbered.
    const int first = HeadingStyle::firstSection;
    auto level = [this](int p) { return own(p) ? own(p)->heading.value_or(0) : 0; };
    bool hasChapters = false;
    for (int p = 0; p < paragraphs.size(); ++p)
        hasChapters = hasChapters || level(p) == first;
    QList<int> counters(HeadingStyle::levels - first + 1, 0);
    counters[0] = m_chaptersBefore;          // a chapter file of a book goes on from the chapters before it
    // Books ("Book 2") are counted apart from chapters, so a novel's chapters can run
    // on through its books; the sections under either take its number.
    int books = 0;
    int lead = counters[0];                  // the number of the last book or chapter
    QStringList numbers;
    for (int p = 0; p < paragraphs.size(); ++p) {
        const int l = level(p);
        const bool numbered = l >= first && l <= HeadingStyle::levels
                              && m_settings.headings.value(l - 1).numbered != false && own(p)->unnumbered != true;
        if (!numbered) {
            numbers.append(QString());
            continue;
        }
        const int depth = l - first;                    // 0 chapter, 1 section ...
        if (depth == 0 && own(p)->book == true)
            lead = ++books;
        else if (depth == 0)
            lead = ++counters[0];
        else
            counters[depth] += 1;
        for (int deeper = depth + 1; deeper < counters.size(); ++deeper)
            counters[deeper] = 0;
        QStringList shown;
        for (int d = hasChapters ? 0 : 1; d <= depth; ++d)
            shown.append(QString::number(d == 0 ? lead : counters[d]));
        numbers.append(shown.join('.'));
    }
    return numbers;
}

// A heading's title as the contents and the running heads show it: the line breaks,
// fills, boxes and index marks made spaces, the notes' marks taken out, the ends
// trimmed. `shifts` gets, for each of its characters, the raise, kern and relative
// size it has in the heading (a logo's letters), or nothing, so the title keeps the
// logo's shape. `start` is where the heading starts in the text that `styles` covers.
static QString shapedTitle(const QString &text, const CharStyles &styles, qsizetype start, CharStyles &shifts)
{
    QString title;
    shifts.clear();
    for (qsizetype i = 0; i < text.size(); ++i) {
        QChar c = text[i];
        if (c == QChar(LineBuilder::footnoteMark) || c == QChar(LineBuilder::marginMark))
            continue;
        for (char16_t special : {LineBuilder::newline, LineBuilder::lineBreak, LineBuilder::fill, LineBuilder::hbox,
                                 LineBuilder::indexMark})
            if (c == QChar(special))
                c = ' ';
        title += c;
        CharStyle shift;
        const CharStyle &own = styles.value(start + i);      // value(): nothing past the end
        if (own && (own->raise || own->kern || own->relativeSize)) {
            CharacterOverrides o;
            o.raise = own->raise;
            o.kern = own->kern;
            o.relativeSize = own->relativeSize;
            shift = o;
        }
        shifts.append(shift);
    }
    while (!title.isEmpty() && title.front().isSpace()) {
        title.remove(0, 1);
        shifts.removeFirst();
    }
    while (!title.isEmpty() && title.back().isSpace()) {
        title.chop(1);
        shifts.removeLast();
    }
    return title;
}

QList<LineBuilderPtr> Typesetter::shiftedFonts(const LineBuilderPtr &b, const CharStyles &shifts)
{
    QList<LineBuilderPtr> result;
    bool any = false;
    for (const CharStyle &shift : shifts) {
        if (!shift) {
            result.append(nullptr);
            continue;
        }
        any = true;
        FontSpec spec = b->spec();
        spec.size = shift->sizeIn(spec.size);
        // \raise and \kern are kept in ems of the type, as in builder() above.
        spec.raise = Scaled(qint64(shift->raise.value_or(0)) * spec.size / 65536);
        spec.kern = Scaled(qint64(shift->kern.value_or(0)) * spec.size / 65536);
        result.append(builder(spec));
    }
    if (!any)
        result.clear();
    return result;
}

void Typesetter::findMarks(const QStringList &paragraphs, const CharStyles &styles)
{
    // Where the main matter starts: arabic page numbers from 1 there.
    m_numbering = m_settings.headers;
    for (const PlacedLine &line : std::as_const(m_lines)) {
        const ParagraphStyle o = own(line.paragraph);
        if (line.isFirstOfParagraph && o && o->mainMatter == true) {
            m_numbering.mainMatterPage = line.page + 1;     // HeadersFooters counts from 1
            m_numbering.mainMatterNumber = 1;
            break;
        }
    }

    // \leftmark and \rightmark, as TeX's \botmark and \firstmark give them: a
    // numbered chapter sets both (\markboth{Chapter 1. Title}{}), a numbered section
    // the right one (\markright{1.1. Title}). Without chapters, sections and
    // subsections do. An unnumbered chapter (a preface, an appendix) sets both to its
    // title, as LaTeX users do with \markboth{Preface}{} after \chapter*. \leftmark is the left mark as of the end of the page;
    // \rightmark the right mark of the first mark on the page, or the one in force at
    // its top.
    const QStringList numbers = headingNumbers(paragraphs);
    auto level = [this](int p) { return own(p) ? own(p)->heading.value_or(0) : 0; };
    const int first = HeadingStyle::firstSection;
    int top = first + 1;
    for (int p = 0; p < paragraphs.size(); ++p)
        if (level(p) == first)
            top = first;
    // Each mark with its letters' shifts (see shapedTitle): a "Chapter 1. " before
    // the title has none.
    struct Mark {
        QString text;
        CharStyles shifts;
    };
    QList<qsizetype> starts;                    // where each paragraph starts in the text
    for (qsizetype p = 0, start = 0; p < paragraphs.size(); start += paragraphs[p].size() + 1, ++p)
        starts.append(start);
    m_marks.clear();
    m_markShifts.clear();
    std::pair<Mark, Mark> current;
    int index = 0;
    for (int page = 0; page < m_pageCount; ++page) {
        std::optional<std::pair<Mark, Mark>> firstMark;
        while (index < m_lines.size() && m_lines[index].page == page) {
            const PlacedLine &line = m_lines[index++];
            const int p = line.paragraph;
            const int l = level(p);
            const bool unnumberedChapter = l == first && own(p)->unnumbered == true;
            if (!line.isFirstOfParagraph || (numbers.value(p).isEmpty() && !unnumberedChapter)
                || (l != top && l != top + 1))
                continue;
            CharStyles shifts;
            const QString title = shapedTitle(paragraphs[p], styles, starts.value(p), shifts);
            // The number before the title, if any ("Chapter 1. "), and the mark.
            auto mark = [&](const QString &before) {
                return Mark{before + title, CharStyles(before.size()) + shifts};
            };
            if (unnumberedChapter)
                current = {mark(QString()), Mark()};
            else if (l == first)
                current = {mark(QString(own(p)->book == true ? "Book %1. " : "Chapter %1. ").arg(numbers[p])), Mark()};
            else if (l == top)
                current = {mark(numbers[p] + ". "), Mark()};
            else
                current.second = mark(numbers[p] + ". ");
            if (!firstMark)
                firstMark = current;
        }
        const Mark &right = firstMark.value_or(current).second;
        m_marks.append({current.first.text, right.text});
        m_markShifts.append({current.first.shifts, right.shifts});
    }

    // Chapters, the contents and the index open on a page in the plain style. A
    // paragraph marked so (\thispagestyle{empty}) leaves its page bare.
    m_chapterPages.clear();
    m_plainParagraphPages.clear();
    QSet<int> used;
    for (const PlacedLine &line : std::as_const(m_lines)) {
        used.insert(line.page);
        const ParagraphStyle o = own(line.paragraph);
        if (line.isFirstOfParagraph && o && o->plainPage == true)
            m_plainParagraphPages.insert(line.page);
        if (line.isFirstOfParagraph && o
            && (o->heading == HeadingStyle::firstSection || o->contents == true || o->printIndex == true))
            m_chapterPages.insert(line.page);
    }
    for (const NoteLine &foot : std::as_const(m_footnoteLines))
        used.insert(foot.line.page);
    m_blankPages.clear();
    for (int page = 0; page < m_pageCount; ++page)
        if (!used.contains(page))
            m_blankPages.insert(page);
}

QList<Typesetter::RunningPart> Typesetter::headersAndFooters(int page)
{
    QList<RunningPart> result;
    if (!m_numbering.shows(page) || m_settings.plainPages.contains(page + 1) || m_blankPages.contains(page)
        || m_plainParagraphPages.contains(page))
        return result;
    const Margins m = margins(page);
    const Scaled width = textWidth(page);
    LineBuilderPtr body = builder(m_settings.fontName, m_settings.fontSize, m_settings.frenchSpacing, false);
    const Scaled capHeight = body->shaper().capHeight();
    // By default the header's capitals are centered in the top margin, and the footer's
    // in the bottom one.
    const Scaled headerBaseline = m.top - m_numbering.headerDistance.value_or(m.top / 2 - capHeight / 2);
    const Scaled footerBaseline = m.top + textHeight(page) + m_numbering.footerDistance.value_or(m.bottom / 2 + capHeight / 2);
    const std::pair<QString, QString> marks = m_marks.value(page);
    const std::pair<CharStyles, CharStyles> markShifts = m_markShifts.value(page);

    auto add = [&](const QString &part, int number, Scaled baseline) {
        // The part's text with the page number and the marks put in, as
        // HeadersFooters::text makes it, and the shift of each of its characters (a
        // logo's letters in a mark).
        QString text;
        CharStyles shifts;
        bool shifted = false;
        for (qsizetype i = 0; i < part.size();) {
            const QString *mark = nullptr;
            const CharStyles *markShift = nullptr;
            QString number;
            if (part.mid(i).startsWith(HeadersFooters::pageNumberMark)) {
                number = m_numbering.pageNumber(page);
                mark = &number;
                i += HeadersFooters::pageNumberMark.size();
            } else if (part.mid(i).startsWith(HeadersFooters::leftMark)) {
                mark = &marks.first;
                markShift = &markShifts.first;
                i += HeadersFooters::leftMark.size();
            } else if (part.mid(i).startsWith(HeadersFooters::rightMark)) {
                mark = &marks.second;
                markShift = &markShifts.second;
                i += HeadersFooters::rightMark.size();
            }
            if (!mark) {
                text += part[i++];
                shifts.append(CharStyle());
                continue;
            }
            text += *mark;
            for (qsizetype k = 0; k < mark->size(); ++k) {
                const CharStyle shift = markShift ? markShift->value(k) : CharStyle();
                shifted = shifted || shift.has_value();
                shifts.append(shift);
            }
        }
        if (text.isEmpty())
            return;
        // The part's own formatting, as a run of characters in the text would have it.
        LineBuilderPtr b = body;
        const CharStyle style = m_numbering.style(number, page);
        if (style && !style->isEmpty())
            b = builder(style->fontName.value_or(m_settings.fontName), style->sizeIn(m_settings.fontSize),
                        m_settings.frenchSpacing, false, &*style);
        Scaled w = b->width(text);
        QList<LineItem> items;
        if (shifted) {
            // Set as a line, each shifted letter in its own font, on a measure wide
            // enough that it never breaks.
            LineBuilder::BreakOptions options;
            options.hyphenate = false;
            options.fonts = shiftedFonts(b, shifts);
            const QList<BuiltLine> lines = b->breakLines(text, std::max(width, Scaled(1)) * 4, options);
            if (!lines.isEmpty()) {
                items = lines.first().items;
                w = lines.first().width;
            }
        }
        const int place = number % 3;                     // 0 left, 1 center, 2 right
        const Scaled x = place == 0 ? m.left : (place == 1 ? m.left + (width - w) / 2 : m.left + width - w);
        result.append({text, x, baseline, b, items});
    };
    if (m_chapterPages.contains(page)) {
        // A chapter's first page: the page number alone, in the footer's center.
        add(HeadersFooters::pageNumberMark, 4, footerBaseline);
        return result;
    }
    const QStringList parts = m_numbering.partsOnPage(page);
    for (int number = 0; number < 6; ++number)
        add(parts.value(number), number, number < 3 ? headerBaseline : footerBaseline);
    return result;
}

// MARK: - Footnotes and marginal notes

LineBuilderPtr Typesetter::footnoteBuilder()
{
    return builder(m_settings.fontName, footnoteSize(), m_settings.frenchSpacing, m_settings.hangingPunctuation);
}

LineBuilderPtr Typesetter::footnoteMarkBuilder(const LineBuilder &paragraph, Scaled size)
{
    FontSpec spec;
    spec.family = paragraph.spec().family;
    spec.bold = paragraph.spec().bold;
    spec.italic = paragraph.spec().italic;
    spec.size = std::max(Scaled(65536), size * 7 / 10);
    return builder(spec);
}

QList<BuiltLine> Typesetter::noteLines(const Footnote &note, Scaled width, Scaled firstIndent, Scaled laterIndent,
                                       Alignment alignment)
{
    DocumentSettings foot = m_settings;
    foot.fontSize = footnoteSize();
    const LineBuilderPtr footBuilder = footnoteBuilder();
    QList<BuiltLine> lines;
    int start = 0;
    const QStringList paragraphs = note.text.split('\n');
    for (int k = 0; k < paragraphs.size(); ++k) {
        const QString &paragraph = paragraphs[k];
        LineBuilder::BreakOptions options;
        options.indents.firstLine = k == 0 ? firstIndent : laterIndent;
        options.alignment = alignment;
        options.fonts = fonts(foot, note.styles, start, paragraph.size());
        QList<BuiltLine> broken = footBuilder->breakLines(paragraph, width, options);
        // Characters counted from the start of the note, not of its paragraph (for
        // showing what Find found).
        for (BuiltLine &line : broken) {     // C++ idiom: `&` makes `line` the list's own entry, not a copy
            line.start += start;
            line.end += start;
            for (LineItem &item : line.items)
                item.start += start;
        }
        lines += broken;
        start += int(paragraph.size()) + 1;
    }
    return lines;
}

// Marginal notes, as LaTeX's \marginpar sets them: in the footnote size, the first
// line's baseline level with the line the mark is on, 5.5pt from the text, as wide as
// the margin allows with the same 5.5pt to spare at the paper's edge. They go in the
// right margin; in a two-sided document, in the outer one (the left margin of a left
// page); with columns, beside the nearer column. A note that would overlap the one
// above it moves down (\marginparpush, 5pt).
void Typesetter::placeMarginNotes(const QList<PlacedLine> &all, const CharStyles &styles)
{
    const Scaled sep = 11 * 65536 / 2, push = 5 * 65536;
    const LineBuilderPtr footBuilder = footnoteBuilder();
    QHash<int, Scaled> lowest;                  // page * 2 + side: where the next note may start
    for (const PlacedLine &line : all) {
        for (const LineItem &item : line.line.items) {
            if (item.kind != LineItem::Kind::HBox || item.length != 1)
                continue;
            const int c = line.paragraphStart + item.start;
            if (c < 0 || c >= styles.size() || !styles[c] || !styles[c]->marginNote)
                continue;
            const int page = line.page;
            const Margins m = margins(page);
            const int count = columns(page).count;
            const bool onLeft = count > 1 ? line.column < count / 2      // the left column(s): the left margin
                                          : (m_settings.mirrorMargins || m_numbering.twoSided) && page % 2 == 1;
            const Scaled room = onLeft ? m.left : m.right;
            const Scaled width = std::max(Scaled(30 * 65536), room - 2 * sep);
            const Scaled x = onLeft ? m.left - sep - width : m.left + textWidth(page) + sep;
            // In the left margin, flush right, so the note's lines meet the text.
            const QList<BuiltLine> lines = noteLines(*styles[c]->marginNote, width, 0, 0,
                                                     onLeft ? Alignment::RaggedLeft : m_settings.alignment);
            const int key = page * 2 + (onLeft ? 0 : 1);
            Scaled depth = line.depthOnPage;
            if (lowest.contains(key) && depth < lowest.value(key))
                depth = lowest.value(key);
            for (const BuiltLine &noteLine : lines) {
                NoteLine note;
                note.line.line = noteLine;
                note.line.builder = footBuilder;
                note.line.paragraph = -1;
                note.line.paragraphStart = -1000000;
                note.line.page = page;
                note.line.column = line.column;
                note.line.left = x;
                note.line.measure = width;
                note.line.top = line.top;
                note.line.depthOnPage = depth;
                note.line.lineSpacing = footnoteSpacing();
                note.character = c;
                m_marginLines.append(note);
                depth += footnoteSpacing();
            }
            lowest[key] = depth + push;
        }
    }
}

// MARK: - The table of contents and the index

// Lines whose words are pieces TX draws, not text: each word becomes a label in its
// font, standing for no characters (the insertion point can't go into them).
static void makeLabels(QList<BuiltLine> &lines, const LineBuilderPtr &b, const LineBuilderPtr &paragraph)
{
    for (BuiltLine &line : lines) {
        for (LineItem &item : line.items) {
            if (item.kind == LineItem::Kind::Word || item.isSpace()) {
                if (item.isSpace())
                    item.text.clear();
                item.kind = LineItem::Kind::Label;
            }
            if (!item.builder && b != paragraph)
                item.builder = b;
            item.start = 0;
            item.length = 0;
        }
        line.start = 0;
        line.end = 0;
        line.endsWithHyphen = false;
    }
}

LineBuilderPtr Typesetter::boldOf(const LineBuilder &builder)
{
    FontSpec spec = builder.spec();
    spec.bold = true;
    return this->builder(spec);
}

// The title TX sets above a list it makes (the index): bold, centered across the
// page, a chapter's size when there are chapters and a section's otherwise, with a
// blank line under it.
QList<BuiltLine> Typesetter::titleLines(const QString &title, Scaled width, const LineBuilderPtr &builder)
{
    bool chapters = false;
    for (int p = 0; p < m_paragraphs.size(); ++p)
        chapters = chapters || (own(p) && own(p)->heading == HeadingStyle::firstSection);
    const int level = chapters ? HeadingStyle::firstSection : HeadingStyle::firstSection + 1;
    const HeadingStyle style = m_settings.headings.value(level - 1);
    FontSpec spec = this->builder(style.font && style.font->fontName ? *style.font->fontName : m_settings.fontName,
                                  style.font && style.font->fontSize ? *style.font->fontSize
                                                                     : HeadingStyle::defaultSize(level, m_settings.fontSize),
                                  m_settings.frenchSpacing, m_settings.hangingPunctuation)->spec();
    spec.bold = style.font ? style.font->bold.value_or(true) : true;
    const LineBuilderPtr b = this->builder(spec);
    LineBuilder::BreakOptions options;
    options.hyphenate = false;
    QList<BuiltLine> lines = b->breakLines(title, width, options);
    makeLabels(lines, b, builder);
    for (BuiltLine &line : lines) {
        const Scaled shift = std::max(0, (width - line.width) / 2);
        for (LineItem &item : line.items)
            item.x += shift;
    }
    return lines + builder->breakLines(QString(), width);
}

// The table of contents, as LaTeX's book and article classes set it: an entry for
// each numbered chapter, section and subsection (sections, subsections and
// subsubsections when there are no chapters; LaTeX's \tocdepth). The top level is
// bold, with its page number and no dots; the others indented by 1.5em and 3.8em,
// with dots to the page number. A title too long for a line goes on under itself,
// clear of its number. Headings, and sections made unnumbered (\section*), are left
// out, as in LaTeX; an unnumbered chapter (a preface, an appendix) is listed without a
// number, as LaTeX lists one given \addcontentsline. A chapter's entry stays on the
// page with the first entry under it.
QList<BuiltLine> Typesetter::contentsLines(const QStringList &paragraphs, const CharStyles &styles,
                                           const QStringList &numbers, Scaled width, const LineBuilderPtr &builder,
                                           QSet<int> &keep)
{
    QList<qsizetype> starts;                    // where each paragraph starts in the text
    for (qsizetype p = 0, start = 0; p < paragraphs.size(); start += paragraphs[p].size() + 1, ++p)
        starts.append(start);
    keep.clear();
    int chapterLast = -1;          // the last line of the chapter entry just made, if the last entry was one
    auto level = [&](int p) { return own(p) && own(p)->heading ? *own(p)->heading : 0; };
    const int first = HeadingStyle::firstSection;
    int top = first + 1;
    for (int p = 0; p < paragraphs.size(); ++p)
        if (level(p) == first)
            top = first;
    const Scaled em = builder->quad();
    auto ems = [&](double x) { return Scaled(std::llround(double(em) * x)); };
    const double indents[] = {0, 1.5, 3.8}, numberWidths[] = {1.5, 2.3, 3.2};
    const LineBuilderPtr bold = boldOf(*builder);
    QList<BuiltLine> result;
    for (int p = 0; p < paragraphs.size(); ++p) {
        const int l = level(p);
        // The index is listed too, at the top level, as the Chicago Manual of Style
        // lists it (the contents never list themselves).
        const bool index = own(p) && own(p)->printIndex == true;
        if (!index && (l < top || l > top + 2 || (own(p)->unnumbered == true && l != first)))
            continue;
        const int d = index ? 0 : l - top;
        const LineBuilderPtr b = d == 0 ? bold : builder;
        const QString number = index ? QString() : numbers.value(p);
        LineBuilder::BreakOptions options;
        options.indents.left = ems(indents[d]);
        options.indents.right = ems(2.55);                          // \@tocrmarg
        options.hyphenate = false;
        if (!number.isEmpty()) {
            options.label = number;
            options.indents.hanging = std::max(ems(numberWidths[d]), b->labelItem(number).width);
        }
        // The title with a logo's letters raised, lowered and kerned as in the heading.
        CharStyles shifts;
        const QString title = index ? QObject::tr("Index") : shapedTitle(paragraphs[p], styles, starts.value(p), shifts);
        options.fonts = shiftedFonts(b, shifts);
        QList<BuiltLine> lines = b->breakLines(title, width, options);
        // The number takes its whole width (LaTeX's \numberline), so the titles line up.
        if (!number.isEmpty() && !lines.isEmpty() && !lines[0].items.isEmpty()) {
            LineItem &label = lines[0].items[0];
            const Scaled extra = options.indents.hanging - (label.x - options.indents.left) - label.width;
            if (label.kind == LineItem::Kind::Label && extra > 0) {
                label.width += extra;
                for (int j = 1; j < lines[0].items.size(); ++j)
                    lines[0].items[j].x += extra;
                lines[0].width += extra;
            }
        }
        makeLabels(lines, b, builder);
        // The page number, flush with the right margin, and dots up to it.
        QString page = m_contentsPages.contains(p) ? m_numbering.pageNumber(m_contentsPages.value(p)) : "?";
        if (index)
            page = m_indexStartPage ? m_numbering.pageNumber(*m_indexStartPage) : "?";
        const Scaled pageWidth = b->width(page);
        BuiltLine &last = lines.last();
        const Scaled textEnd = last.width;
        if (d > 0) {
            const Scaled dotsEnd = width - ems(1.55);                // \@pnumwidth
            if (dotsEnd > textEnd + ems(0.3)) {
                LineItem dots;
                dots.kind = LineItem::Kind::Leaders;
                dots.x = textEnd + ems(0.3);
                dots.width = dotsEnd - dots.x;
                dots.builder = b == builder ? nullptr : b;
                last.items.append(dots);
            }
        }
        LineItem pageItem;
        pageItem.kind = LineItem::Kind::Label;
        pageItem.text = page;
        pageItem.x = width - pageWidth;
        pageItem.width = pageWidth;
        pageItem.builder = b == builder ? nullptr : b;
        last.items.append(pageItem);
        last.width = width;
        // No page break inside an entry, nor between a chapter's entry and its first section's.
        if (d > 0 && chapterLast >= 0)
            keep.insert(chapterLast);
        for (int k = 0; k + 1 < lines.size(); ++k)
            keep.insert(int(result.size()) + k);
        chapterLast = d == 0 ? int(result.size() + lines.size()) - 1 : -1;
        result += lines;
    }
    if (result.isEmpty())
        result = builder->breakLines(QString(), width);    // no sections yet: an empty line keeps its place
    return result;
}

// The index, as LaTeX's theindex environment sets what makeindex sorted: each entry
// with its pages ("apple, 3, 7–9"), its subentries under it indented 20pt (\subitem)
// and theirs 30pt (\subsubitem); a line that runs over goes on 40pt in. Entries are in
// alphabetical order, ignoring case, symbols and numbers first, with a blank line
// between letters (\indexspace). An entry given a sort key ("Doe" for "John Doe",
// makeindex's \index{Doe@John Doe}) is placed by the key, not by its name. Three or
// more pages in a row become a range.
QList<BuiltLine> Typesetter::indexLines(Scaled width, const LineBuilderPtr &builder, Scaled spacing, int startPage,
                                        const CharStyles &styles)
{
    // The entries as a tree: each name with its pages and the names under it.
    struct Node {
        QSet<int> pages;
        std::map<QString, Node> children;       // std::map: a dictionary kept in key order
        QString sortAs;                         // where it goes in alphabetical order, if not by name
    };
    Node root;
    for (auto it = m_indexPages.cbegin(); it != m_indexPages.cend(); ++it) {
        const int c = it.key();
        if (c >= styles.size() || !styles[c] || !styles[c]->indexEntry)
            continue;
        QStringList entry;
        for (const QString &name : *styles[c]->indexEntry)
            if (!name.trimmed().isEmpty())
                entry.append(name.trimmed());
        Node *node = &root;
        for (int k = 0; k < entry.size() && k < 3; ++k)
            node = &node->children[entry[k]];   // [] makes the entry if it isn't there
        // The sort key is the top entry's ("John Doe" listed as "Doe"); any marker of
        // the entry may give it.
        const QString sortAs = styles[c]->indexSortAs.value_or(QString()).trimmed();
        if (!entry.isEmpty() && !sortAs.isEmpty())
            root.children[entry[0]].sortAs = sortAs;
        if (node != &root)
            node->pages.insert(it.value());
    }
    // Alphabetical, ignoring case; symbols and numbers before letters.
    auto isLetter = [](const QString &name) { return !name.isEmpty() && name[0].isLetter(); };
    auto keyOf = [](const QString &name, const Node &node) { return node.sortAs.isEmpty() ? name : node.sortAs; };
    auto sorted = [&](const Node &node) {
        QStringList names;
        for (const auto &[name, child] : node.children)
            names.append(name);
        std::sort(names.begin(), names.end(), [&](const QString &a, const QString &b) {
            const QString ka = keyOf(a, node.children.at(a)), kb = keyOf(b, node.children.at(b));
            if (isLetter(ka) != isLetter(kb))
                return !isLetter(ka);
            int order = QString::compare(ka, kb, Qt::CaseInsensitive);
            if (order == 0)
                order = QString::compare(a, b, Qt::CaseInsensitive);
            return order == 0 ? a < b : order < 0;
        });
        return names;
    };
    // The pages, with runs of three or more as ranges (not across the start of the
    // main matter, where the numbering starts again).
    const std::optional<int> main = m_numbering.mainMatterPage ? std::optional<int>(*m_numbering.mainMatterPage - 1)
                                                               : std::nullopt;
    auto sameNumbering = [&](int a, int b) { return !main || ((a >= *main) == (b >= *main)); };
    auto pageList = [&](const QSet<int> &pages) {
        QList<int> list(pages.begin(), pages.end());
        std::sort(list.begin(), list.end());
        QStringList parts;
        int i = 0;
        while (i < list.size()) {
            int j = i;
            while (j + 1 < list.size() && list[j + 1] == list[j] + 1 && sameNumbering(list[i], list[j + 1]))
                ++j;
            if (j - i >= 2) {
                parts.append(m_numbering.pageNumber(list[i]) + QChar(0x2013) + m_numbering.pageNumber(list[j]));
                i = j + 1;
            } else {
                parts.append(m_numbering.pageNumber(list[i]));
                ++i;
            }
        }
        return parts.join(", ");
    };
    const Scaled pt = 65536;
    // Two columns 35pt apart, as LaTeX's theindex sets them (\columnsep 35pt).
    const Scaled gap = 35 * pt;
    const Scaled columnWidth = std::max(pt, (width - gap) / 2);
    const LineBuilderPtr bold = boldOf(*builder);

    // The entries, one column wide. Each letter starts with its letter in bold,
    // centered in the column, after a blank line (\indexspace).
    enum class Kind { Entry, Blank, Letter };
    struct Entry {
        BuiltLine line;
        Kind kind;
    };
    QList<Entry> entries;
    // C++ idiom: a std::function can call itself (a lambda can't name itself).
    std::function<void(const QString &, const Node &, int)> add = [&](const QString &name, const Node &node, int depth) {
        const QString pages = pageList(node.pages);
        LineBuilder::BreakOptions options;
        options.indents.firstLine = QList<Scaled>{0, 20 * pt, 30 * pt}.value(depth);
        options.indents.hanging = 40 * pt;
        options.hyphenate = false;
        QList<BuiltLine> lines = builder->breakLines(pages.isEmpty() ? name : name + ", " + pages, columnWidth, options);
        makeLabels(lines, builder, builder);
        for (const BuiltLine &line : std::as_const(lines))
            entries.append({line, Kind::Entry});
        for (const QString &child : sorted(node))
            add(child, node.children.at(child), depth + 1);
    };
    QString lastGroup;
    for (const QString &name : sorted(root)) {
        const QString key = keyOf(name, root.children.at(name));
        const QString group = isLetter(key) ? key.left(1).toUpper() : QStringLiteral("Symbols");
        if (group != lastGroup) {
            if (!lastGroup.isEmpty())
                for (const BuiltLine &line : builder->breakLines(QString(), columnWidth))
                    entries.append({line, Kind::Blank});
            LineBuilder::BreakOptions options;
            options.hyphenate = false;
            QList<BuiltLine> lines = bold->breakLines(group, columnWidth, options);
            makeLabels(lines, bold, builder);
            for (BuiltLine &line : lines) {
                const Scaled shift = std::max(0, (columnWidth - line.width) / 2);
                for (LineItem &item : line.items)
                    item.x += shift;
                entries.append({line, Kind::Letter});
            }
        }
        lastGroup = group;
        add(name, root.children.at(name), 0);
    }

    // The title across the page, as LaTeX's \printindex heads it (\indexname).
    QList<BuiltLine> result = titleLines(QObject::tr("Index"), width, builder);

    // How many lines of entries fit in a column of page `page` (below the title, on
    // the first page), found by placing them as the page builder will.
    const QList<BuiltLine> samples = builder->breakLines("Ag", columnWidth);
    const BuiltLine sample = samples.isEmpty() ? BuiltLine() : samples.first();
    auto room = [&](int page, const QList<BuiltLine> &title) {
        PagePlace spot;
        spot.page = page;
        for (const BuiltLine &line : title)
            spot = place(line, spot, false, spacing, 0, 0, false);
        int count = 0;
        while (count < 2000) {
            const PagePlace next = place(sample, spot, false, spacing, 0, 0, false);
            if (next.page != page || next.column != spot.column)
                break;
            spot = next;
            ++count;
        }
        return std::max(count, 1);
    };
    // Fill the columns page by page, left then right, the last page's two columns
    // balanced. A column doesn't start with a blank line, nor end with a letter or a
    // blank line (those go on to the next column).
    QList<Entry> rest = entries;
    auto takeColumn = [&](int n) {
        while (!rest.isEmpty() && rest.first().kind == Kind::Blank)
            rest.removeFirst();
        QList<Entry> column = rest.mid(0, n);
        rest.remove(0, column.size());
        while (column.size() > 1 && column.last().kind != Kind::Entry && !rest.isEmpty())
            rest.prepend(column.takeLast());
        return column;
    };
    // Two columns side by side, a row at a time.
    auto merge = [&](const QList<Entry> &left, const QList<Entry> &right) {
        QList<BuiltLine> rows;
        for (int r = 0; r < std::max(left.size(), right.size()); ++r) {
            BuiltLine row;
            if (r < left.size()) {
                row.items = left[r].line.items;
                row.height = left[r].line.height;
                row.depth = left[r].line.depth;
            }
            if (r < right.size()) {
                const BuiltLine &line = right[r].line;
                for (LineItem item : line.items) {   // a copy of each, moved over
                    item.x += columnWidth + gap;
                    row.items.append(item);
                }
                row.height = std::max(row.height, line.height);
                row.depth = std::max(row.depth, line.depth);
            }
            row.width = width;
            rows.append(row);
        }
        return rows;
    };
    int page = startPage;
    bool firstPage = true;
    while (!rest.isEmpty()) {
        const int n = room(page, firstPage ? result : QList<BuiltLine>());
        int remaining = 0;
        for (const Entry &e : std::as_const(rest))
            remaining += e.kind != Kind::Blank ? 1 : 0;
        if (remaining <= 2 * n) {
            const QList<Entry> left = takeColumn((remaining + 1) / 2);
            const QList<Entry> right = takeColumn(int(rest.size()));
            result += merge(left, right);
        } else {
            const QList<Entry> left = takeColumn(n);
            const QList<Entry> right = takeColumn(n);
            result += merge(left, right);
        }
        ++page;
        firstPage = false;
    }
    return result;
}
