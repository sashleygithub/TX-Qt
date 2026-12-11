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
    }
    if (face.substituted) {
        const QString note = fontName + " → " + face.family;
        if (!m_substitutions.contains(note))
            m_substitutions.append(note);
    }

    // QString::arg fills in %1, %2... as printf fills in %d.
    const QString key = QString("%1 %2 %3 %4 %5 %6 %7 %8 %9")
                            .arg(spec.family).arg(spec.size).arg(spec.bold).arg(spec.italic)
                            .arg(spec.frenchSpacing).arg(spec.hangingPunctuation).arg(int(spec.caps))
                            .arg(spec.underline).arg(spec.strikethrough)
                        + QString(" %1 %2 %3").arg(spec.boxWidth).arg(spec.raise).arg(spec.kern);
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
        result.append(builder(style->fontName.value_or(paragraph.fontName), style->fontSize.value_or(paragraph.fontSize),
                              paragraph.frenchSpacing, paragraph.hangingPunctuation, &*style));
    }
    if (!any)
        result.clear();
    return result;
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
    // A chapter, the contents, the index, a chapter file or the main matter opens on a
    // right page in a two-sided document, with a blank left page before it if need be
    // (LaTeX's book class, openright).
    const ParagraphStyle o = own(paragraph);
    if (!o || m_settings.openAnyPage || !(m_settings.mirrorMargins || m_settings.headers.twoSided))
        return false;
    return o->heading == HeadingStyle::firstSection || o->contents == true || o->printIndex == true || o->include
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
                                        Scaled room) const
{
    PagePlace next = previous;
    next.overflowed = false;
    if (previous.linesOnPage == 0) {
        // The first line of a column: one line spacing below the top, or lower if its
        // letters are taller (TeX's \topskip). The space above a paragraph is dropped
        // at the top of a page, as TeX drops glue at a page break; a \vbox stays.
        next.depth = std::max(spacing, line.height) + boxAbove;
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
        const bool full = height > 0 && depth > height;
        if (full || startColumn) {
            if (previous.column + 1 < columns(previous.page).count) {
                next.column += 1;
            } else {
                next.page += 1;
                next.column = 0;
            }
            next.linesOnPage = 0;
            next.depth = std::max(spacing, line.height);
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
        const Scaled extra = textHeight(line.page) - all[onPage.last()].depthOnPage;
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
    const Scaled extra = textHeight(page) - all[onPage.last()].depthOnPage;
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
                         l.boxAbove, false, room);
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
                                       l.boxAbove, false, std::numeric_limits<Scaled>::max() / 4);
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
    m_settings = file.settings;
    m_numbering = file.settings.headers;
    m_paragraphs = file.paragraphs;
    m_substitutions.clear();
    const DocumentSettings &document = file.settings;

    const QStringList paragraphs = file.text.split('\n');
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

    while (index < paragraphs.size()) {
        const QString &text = paragraphs[index];
        starts.resize(index);                   // forget what came after, when going back
        starts.append({spot, all.size(), pagesToFill.size(), paragraphStart});

        // A page break before the paragraph starts the next page (unless the page is
        // still empty, as TeX's \eject does nothing on an empty page).
        if (const std::optional<PageBreak> pageBreak = pageBreakBefore(index); pageBreak && spot.linesOnPage > 0) {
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
        }

        const ParagraphStyle ownStyle = own(index);
        DocumentSettings settings = document.applying(ownStyle);
        // A heading or section takes its look from its level's style (Format > Style >
        // Edit Style…), and where that says nothing, from TX's defaults, as LaTeX's
        // classes set them: bold, larger, with space above and below.
        CharacterOverrides look;
        const bool heading = isHeading(index);
        const bool isChapter = heading && ownStyle->heading == HeadingStyle::firstSection;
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
                Scaled(std::llround(double(document.lineSpacing) * size / document.fontSize)));
            settings.lineSpacing = spacing;
            settings.paragraphSpacing = o.paragraphSpacing.value_or(
                style.spaceAbove.value_or(HeadingStyle::defaultSpaceAbove(level, document.fontSize).value_or(spacing)));
            settings.firstLineIndent = o.firstLineIndent.value_or(0);
            settings.hangingIndent = o.hangingIndent.value_or(0);
        }
        LineBuilderPtr paragraphBuilder = builder(settings.fontName, settings.fontSize, settings.frenchSpacing,
                                                  settings.hangingPunctuation, heading ? &look : nullptr);
        const Scaled spacing = settings.lineSpacing;
        Scaled spaceAbove = settings.paragraphSpacing;
        // After a heading, the space its level's style puts below it, if any.
        if (index > 0 && isHeading(index - 1)) {
            const int level = *own(index - 1)->heading;
            const std::optional<Scaled> below = document.headings.value(level - 1).spaceBelow
                                                    ? document.headings.value(level - 1).spaceBelow
                                                    : HeadingStyle::defaultSpaceBelow(level, document.fontSize);
            if (below)
                spaceAbove = *below;
        }
        const Scaled boxAbove = ownStyle ? ownStyle->vboxBefore.value_or(0) : 0;
        LineBuilder::BreakOptions options;
        options.indents.left = settings.leftIndent;
        options.indents.right = settings.rightIndent;
        options.indents.firstLine = settings.firstLineIndent;
        options.indents.hanging = settings.hangingIndent;
        options.alignment = settings.alignment;
        options.fonts = fonts(settings, file.styles, paragraphStart, text.size());
        options.hyphenate = !heading;                     // headings are never hyphenated
        // A section's number before its title; a chapter's on a line of its own above
        // it ("Chapter 1"). A numbered section's later lines line up after its number,
        // as LaTeX's \@hangfrom sets them (unless it is centered).
        if (!numbers.value(index).isEmpty()) {
            options.label = isChapter ? "Chapter " + numbers[index] : numbers[index];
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
            lines = paragraphBuilder->breakLines(text, widths[0], options);
            places.clear();
            PagePlace next = spot;
            for (int k = 0; k < lines.size(); ++k) {
                next = place(lines[k], next, k == 0, spacing, spaceAbove, k == 0 ? boxAbove : 0,
                             earlyBreaks.contains({index, k}));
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
            l.isFirstOfParagraph = k == 0;
            l.startsFullColumn = here.overflowed;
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
    m_pageCount = all.isEmpty() ? 1 : all.last().page + 1;
    findMarks(paragraphs);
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
        counters[depth] += 1;
        for (int deeper = depth + 1; deeper < counters.size(); ++deeper)
            counters[deeper] = 0;
        QStringList shown;
        for (int d = hasChapters ? 0 : 1; d <= depth; ++d)
            shown.append(QString::number(counters[d]));
        numbers.append(shown.join('.'));
    }
    return numbers;
}

void Typesetter::findMarks(const QStringList &paragraphs)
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
    // subsections do. \leftmark is the left mark as of the end of the page;
    // \rightmark the right mark of the first mark on the page, or the one in force at
    // its top.
    const QStringList numbers = headingNumbers(paragraphs);
    auto level = [this](int p) { return own(p) ? own(p)->heading.value_or(0) : 0; };
    const int first = HeadingStyle::firstSection;
    int top = first + 1;
    for (int p = 0; p < paragraphs.size(); ++p)
        if (level(p) == first)
            top = first;
    m_marks.clear();
    std::pair<QString, QString> current;
    int index = 0;
    for (int page = 0; page < m_pageCount; ++page) {
        std::optional<std::pair<QString, QString>> firstMark;
        while (index < m_lines.size() && m_lines[index].page == page) {
            const PlacedLine &line = m_lines[index++];
            const int p = line.paragraph;
            const int l = level(p);
            if (!line.isFirstOfParagraph || numbers.value(p).isEmpty() || (l != top && l != top + 1))
                continue;
            QString title = paragraphs[p];
            for (char16_t special : {LineBuilder::newline, LineBuilder::lineBreak, LineBuilder::fill,
                                     LineBuilder::hbox, LineBuilder::indexMark})
                title.replace(QChar(special), ' ');
            title.remove(QChar(LineBuilder::footnoteMark));
            title.remove(QChar(LineBuilder::marginMark));
            title = title.trimmed();
            if (l == first)
                current = {QString("Chapter %1. %2").arg(numbers[p], title), QString()};
            else if (l == top)
                current = {QString("%1. %2").arg(numbers[p], title), QString()};
            else
                current.second = QString("%1. %2").arg(numbers[p], title);
            if (!firstMark)
                firstMark = current;
        }
        m_marks.append({current.first, firstMark.value_or(current).second});
    }

    // Chapters, the contents and the index open on a page in the plain style.
    m_chapterPages.clear();
    QSet<int> used;
    for (const PlacedLine &line : std::as_const(m_lines)) {
        used.insert(line.page);
        const ParagraphStyle o = own(line.paragraph);
        if (line.isFirstOfParagraph && o
            && (o->heading == HeadingStyle::firstSection || o->contents == true || o->printIndex == true))
            m_chapterPages.insert(line.page);
    }
    m_blankPages.clear();
    for (int page = 0; page < m_pageCount; ++page)
        if (!used.contains(page))
            m_blankPages.insert(page);
}

QList<Typesetter::RunningPart> Typesetter::headersAndFooters(int page)
{
    QList<RunningPart> result;
    if (!m_numbering.shows(page) || m_settings.plainPages.contains(page + 1) || m_blankPages.contains(page))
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

    auto add = [&](const QString &part, int number, Scaled baseline) {
        const QString text = m_numbering.text(part, page, marks.first, marks.second);
        if (text.isEmpty())
            return;
        // The part's own formatting, as a run of characters in the text would have it.
        LineBuilderPtr b = body;
        const CharStyle style = m_numbering.style(number, page);
        if (style && !style->isEmpty())
            b = builder(style->fontName.value_or(m_settings.fontName), style->fontSize.value_or(m_settings.fontSize),
                        m_settings.frenchSpacing, false, &*style);
        const Scaled w = b->width(text);
        const int place = number % 3;                     // 0 left, 1 center, 2 right
        const Scaled x = place == 0 ? m.left : (place == 1 ? m.left + (width - w) / 2 : m.left + width - w);
        result.append({text, x, baseline, b});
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
