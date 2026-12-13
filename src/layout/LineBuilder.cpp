#include "layout/LineBuilder.h"

#include "engine/Hyphenator.h"
#include "engine/TeXArithmetic.h"
#include "engine/tx_linebreak.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace {

// The Unicode character (code point) at unit `i` of `s`, and how many UTF-16 units it
// takes: 2 for a character outside the Basic Multilingual Plane (an emoji), else 1.
char32_t codePointAt(const QString &s, int i, int &units)
{
    const QChar c = s[i];
    if (c.isHighSurrogate() && i + 1 < s.size() && s[i + 1].isLowSurrogate()) {
        units = 2;
        return QChar::surrogateToUcs4(c, s[i + 1]);
    }
    units = 1;
    return c.unicode();
}

char32_t firstCodePoint(const QString &s)
{
    int units = 0;
    return s.isEmpty() ? 0 : codePointAt(s, 0, units);
}

char32_t lastCodePoint(const QString &s)
{
    if (s.isEmpty())
        return 0;
    const int n = int(s.size());
    if (n >= 2 && s[n - 1].isLowSurrogate() && s[n - 2].isHighSurrogate())
        return QChar::surrogateToUcs4(s[n - 2], s[n - 1]);
    return s[n - 1].unicode();
}

Scaled roundToScaled(double x)
{
    return Scaled(std::llround(x));      // halves away from zero, as Swift's rounded()
}

}  // namespace

bool BuiltLine::isOverfull() const
{
    return overfullBy > LineBuilder::plainHfuzz;
}

// MARK: - Making a builder

LineBuilder::LineBuilder(const FontSpec &spec)
    : m_spec(spec),
      m_shaper(spec.family, spec.size, spec.bold, spec.italic, spec.kerning),
      m_quad(spec.size)        // 1em: for an OpenType font, the font size (as in XeTeX)
{
    if (spec.caps != Caps::Normal) {
        // Imitation small capitals: capitals a little taller than the lowercase letters.
        // (Real ones, from the font's "smcp" feature, need Qt 6.7's QFont::setFeature;
        // TeX Gyre has them. To come.)
        const double ratio = std::min(0.85, std::max(0.7, double(m_shaper.xHeight())
                                                     / std::max(1, m_shaper.capHeight()) + 0.1));
        m_smallCaps = std::make_unique<FontShaper>(spec.family, roundToScaled(spec.size * ratio),
                                                   spec.bold, spec.italic, spec.kerning);
    }

    m_monospaced = m_shaper.isMonospaced();
    if (m_monospaced) {
        // A typewriter font: the space is one character wide and never stretches or
        // shrinks, as with TeX's cmtt; tab stops every 8 characters.
        const Scaled w = m_shaper.width(" ");
        m_spaceSkip = w;
        m_xspaceSkip = 2 * w;
        m_interwordSpace = w;
        m_interwordStretch = 0;
        m_interwordShrink = 0;
        m_extraSpace = w;
        m_tabStop = 8 * w;
    } else {
        // \spaceskip and \xspaceskip of plain TeX's \raggedright, and for justified text
        // Computer Modern's interword glue (cmr10's \fontdimen2-4 and 7).
        m_spaceSkip = TeXArithmetic::em({3, 3, 3, 3}, spec.size);
        m_xspaceSkip = TeXArithmetic::em({5}, spec.size);
        m_interwordSpace = TeXArithmetic::em({3, 3, 3, 3, 3, 4}, spec.size);
        m_interwordStretch = TeXArithmetic::em({1, 6, 6, 6, 6, 7}, spec.size);
        m_interwordShrink = TeXArithmetic::em({1, 1, 1, 1, 1, 1}, spec.size);
        m_extraSpace = TeXArithmetic::em({1, 1, 1, 1, 1, 1}, spec.size);
        m_tabStop = Length::toSp(0.5, Unit::in);
    }
}

// MARK: - Measuring words

QList<LineBuilder::CapsRun> LineBuilder::capsRuns(const QString &word) const
{
    // Each lowercase letter (or for all small caps, each letter) as a capital in the
    // smaller font. A letter with no one-character capital (ß) stays as it is.
    QList<CapsRun> runs;
    for (QChar ch : word) {
        const QChar capital = ch.toUpper();
        const bool shrink = ch.isLetter() && (ch.isLower() || m_spec.caps == Caps::AllSmallCaps)
                            && !(ch.isLower() && capital == ch);
        const QChar shown = shrink ? capital : ch;
        if (!runs.isEmpty() && runs.last().small == shrink)
            runs.last().text += shown;
        else
            runs.append({QString(shown), shrink});
    }
    return runs;
}

Scaled LineBuilder::width(const QString &word) const
{
    if (!m_smallCaps)
        return m_shaper.width(word);
    Scaled w = 0;
    for (const CapsRun &run : capsRuns(word))
        w += run.small ? m_smallCaps->width(run.text) : m_shaper.width(run.text);
    return w;
}

FontShaper::HeightDepth LineBuilder::heightDepth(const QString &word) const
{
    if (!m_smallCaps)
        return m_shaper.heightDepth(word);
    FontShaper::HeightDepth result;
    for (const CapsRun &run : capsRuns(word)) {
        const FontShaper::HeightDepth hd = run.small ? m_smallCaps->heightDepth(run.text)
                                                     : m_shaper.heightDepth(run.text);
        result.height = std::max(result.height, hd.height);
        result.depth = std::max(result.depth, hd.depth);
    }
    return result;
}

Scaled LineBuilder::offset(const QString &word, int count) const
{
    if (!m_smallCaps)
        return m_shaper.offset(word, count);
    return width(word.left(count));
}

int LineBuilder::characters(const QString &word, Scaled nearestTo) const
{
    int best = 0;
    Scaled bestDistance = std::numeric_limits<Scaled>::max();
    for (int count = 0; count <= word.size(); ++count) {
        const Scaled distance = std::abs(offset(word, count) - nearestTo);
        if (distance < bestDistance) {
            best = count;
            bestDistance = distance;
        }
    }
    return best;
}

// MARK: - The horizontal list

QList<LineItem> LineBuilder::items(const QString &text, bool justified,
                                   const QList<LineBuilderPtr> &fonts, bool hyphenate,
                                   const QHash<int, MathBoxPtr> &maths) const
{
    QList<LineItem> items;
    int spaceFactor = 1000;               // new_graf
    QString word;
    LineBuilderPtr wordFont;              // the font of `word` (nullptr: this one)
    int position = 0;                     // where the character is in the paragraph
    int wordStart = 0;
    bool leading = true;                  // only tabs and spaces so far
    Scaled leadingWidth = 0;

    // C++ idiom: lambdas that capture everything by reference ([&]), so they read and
    // change the variables above, as Swift's nested functions do.
    auto fontAt = [&](int pos) -> LineBuilderPtr {
        return pos < fonts.size() ? fonts[pos] : nullptr;
    };
    auto of = [this](const LineBuilderPtr &p) -> const LineBuilder & { return p ? *p : *this; };

    auto finishWord = [&]() {
        if (word.isEmpty())
            return;
        LineItem item;
        item.kind = LineItem::Kind::Word;
        item.text = word;
        item.width = of(wordFont).width(word);
        item.start = wordStart;
        item.length = int(word.size());
        item.builder = wordFont;
        items.append(item);
        word.clear();
    };
    auto addSpace = [&](LineItem::Kind kind, Scaled w, Scaled stretch = 0, Scaled shrink = 0) {
        LineItem item;
        item.kind = kind;
        item.width = w;
        item.start = position;
        item.length = 1;
        item.stretch = stretch;
        item.shrink = shrink;
        item.builder = fontAt(position);
        items.append(item);
    };
    // Justified: the font's glue, as append_normal_space gives it (line 20332).
    auto addNormalSpace = [&](LineItem::Kind kind) {
        const LineBuilder &f = of(fontAt(position));
        addSpace(kind, f.m_interwordSpace, f.m_interwordStretch, f.m_interwordShrink);
    };

    for (int i = 0; i < text.size();) {
        int units = 1;
        const char32_t ch = codePointAt(text, i, units);
        const LineBuilderPtr fptr = fontAt(position);
        const LineBuilder &f = of(fptr);
        if (ch != U'\t' && ch != U' ')
            leading = false;

        if (ch == newline || ch == lineBreak) {
            finishWord();
            // The spaces before it take no room (LaTeX's \unskip).
            for (qsizetype k = items.size() - 1; k >= 0 && items[k].isSpace(); --k) {
                items[k].width = 0;
                items[k].stretch = 0;
                items[k].shrink = 0;
            }
            addSpace(ch == newline ? LineItem::Kind::Newline : LineItem::Kind::LineBreak, 0);
            spaceFactor = 1000;
        } else if (ch == hbox) {
            finishWord();
            addSpace(LineItem::Kind::HBox, f.m_spec.boxWidth);
            spaceFactor = 1000;                       // as after any box
        } else if (ch == indexMark || ch == marginMark) {
            finishWord();
            addSpace(LineItem::Kind::HBox, 0);        // a \write: the space factor stays
        } else if (ch == mathMark) {
            // A formula: one box, as TeX's math in a paragraph becomes (with no
            // \mathsurround). TeX could break a line after a + or = in it; TX keeps
            // it whole for now.
            finishWord();
            const MathBoxPtr box = maths.value(position);
            addSpace(LineItem::Kind::Math, box ? box->width : 0);
            items.last().math = box;
            spaceFactor = 1000;
        } else if (ch == footnoteMark) {
            finishWord();
            addSpace(LineItem::Kind::HBox, f.m_spec.boxWidth);   // LaTeX keeps the space factor too
        } else if (ch == fill) {
            finishWord();
            addSpace(LineItem::Kind::Fill, 0, 65536);            // 0pt plus 1fill
        } else if (ch == U'\t') {
            finishWord();
            if (leading) {
                // Before the paragraph's first word: out to the next tab stop.
                const Scaled w = f.m_tabStop - leadingWidth % f.m_tabStop;
                addSpace(LineItem::Kind::Tab, w);
                leadingWidth += w;
            } else {
                // After a word, an ordinary space.
                addSpace(LineItem::Kind::Space, justified ? f.m_interwordSpace : f.m_spaceSkip,
                         justified ? f.m_interwordStretch : 0, justified ? f.m_interwordShrink : 0);
            }
        } else if (ch == tie) {
            finishWord();
            // Plain TeX's ~ is \penalty10000\ : always the ordinary space, even after "Mr.".
            if (justified)
                addNormalSpace(LineItem::Kind::Tie);
            else
                addSpace(LineItem::Kind::Tie, f.m_spaceSkip);
        } else if (ch == controlSpace) {
            finishWord();
            if (justified)
                addNormalSpace(LineItem::Kind::ControlSpace);
            else
                addSpace(LineItem::Kind::ControlSpace, f.m_spaceSkip);
        } else if (ch == U' ' && justified) {
            finishWord();
            if (spaceFactor == 1000) {
                addNormalSpace(LineItem::Kind::Space);
            } else {
                // app_space (line 20359), with \xspaceskip zero.
                Scaled w = f.m_interwordSpace;
                if (spaceFactor >= 2000)
                    w += f.m_extraSpace;
                addSpace(LineItem::Kind::Space, w,
                         TeXArithmetic::xnOverD(f.m_interwordStretch, spaceFactor, 1000),
                         TeXArithmetic::xnOverD(f.m_interwordShrink, 1000, spaceFactor));
            }
        } else if (ch == U' ') {
            finishWord();
            addSpace(LineItem::Kind::Space, spaceFactor >= 2000 ? f.m_xspaceSkip : f.m_spaceSkip);
        } else {
            if (!word.isEmpty() && fptr != wordFont)
                finishWord();                         // a font change inside the word
            if (word.isEmpty()) {
                wordStart = position;
                wordFont = fptr;
            }
            word += text.mid(i, units);
            spaceFactor = SpaceFactor::after(ch, spaceFactor, m_spec.frenchSpacing);
            if (ch == U'-' || ch == U'–' || ch == U'—') {
                // An explicit hyphen or dash ends the word, followed by an empty
                // discretionary where the line may break.
                finishWord();
                LineItem disc;
                disc.kind = LineItem::Kind::Discretionary;
                disc.start = position + units;
                items.append(disc);
            } else if (f.m_spec.kern != 0) {
                // \kern after the letter: a box of that width, where the line can't break.
                finishWord();
                LineItem kern;
                kern.kind = LineItem::Kind::HBox;
                kern.width = f.m_spec.kern;
                kern.start = position + units;
                items.append(kern);
            }
        }
        if (leading && ch == U' ' && !items.isEmpty())
            leadingWidth += items.last().width;
        position += units;
        i += units;
    }
    finishWord();
    guardFontChanges(items);
    if (hyphenate)
        findHyphens(items);
    return items;
}

LineBuilder::Edge LineBuilder::edge(const QString &word, bool last) const
{
    if (!m_smallCaps)
        return {&m_shaper, word, 0};
    const QList<CapsRun> runs = capsRuns(word);
    if (runs.isEmpty())
        return {&m_shaper, word, 0};
    if (!last)
        return {runs.first().small ? m_smallCaps.get() : &m_shaper, runs.first().text, 0};
    Scaled offset = 0;
    for (int r = 0; r + 1 < runs.size(); ++r)
        offset += runs[r].small ? m_smallCaps->width(runs[r].text) : m_shaper.width(runs[r].text);
    return {runs.last().small ? m_smallCaps.get() : &m_shaper, runs.last().text, offset};
}

// Two words with no space between them in different fonts or sizes (an italic f
// before a roman parenthesis, a raised letter): each was guarded inside itself, so
// here the last letter of one is measured against the first of the next, each at its
// own size and baseline, and a kern opens the gap to the larger font's minimum. With
// TX's kerning on both sides, the kern also closes the gap as FontShaper does (by the
// smaller of the two percentages).
// Characters with a \kern of their own are left as the author set them.
void LineBuilder::guardFontChanges(QList<LineItem> &items) const
{
    for (qsizetype i = 1; i < items.size(); ++i) {
        const LineItem &a = items[i - 1];
        const LineItem &b = items[i];
        if (a.kind != LineItem::Kind::Word || b.kind != LineItem::Kind::Word || a.start + a.length != b.start)
            continue;
        const LineBuilder &left = a.builder ? *a.builder : *this;
        const LineBuilder &right = b.builder ? *b.builder : *this;
        if (&left == &right || left.m_spec.kern != 0 || right.m_spec.kern != 0)
            continue;
        const Edge ea = left.edge(a.text, true), eb = right.edge(b.text, false);
        if (!ea.shaper->guardsCollisions() || !eb.shaper->guardsCollisions()
            || !FontShaper::lettersStandApart(a.text) || !FontShaper::lettersStandApart(b.text))
            continue;
        double lastX = 0;
        GlyphProfiles::Side sa, sb;
        sa.profiles = &ea.shaper->profiles();
        sa.glyph = ea.shaper->lastGlyph(ea.text, &lastX);
        sa.scale = double(ea.shaper->size()) / ea.shaper->unitsPerEm();
        sa.origin = ea.offset + lastX * sa.scale;
        sa.raise = left.m_spec.raise;
        sb.profiles = &eb.shaper->profiles();
        sb.glyph = eb.shaper->firstGlyph(eb.text);
        sb.scale = double(eb.shaper->size()) / eb.shaper->unitsPerEm();
        sb.origin = a.width;
        sb.raise = right.m_spec.raise;
        if (sa.glyph == 0 || sb.glyph == 0)
            continue;
        const std::optional<double> gap = GlyphProfiles::gapBetween(sa, sb);
        if (!gap)
            continue;
        const double minimum = std::max(ea.shaper->minimumGap() * sa.scale, eb.shaper->minimumGap() * sb.scale);
        const double most = std::min(ea.shaper->mostTightening() * sa.scale, eb.shaper->mostTightening() * sb.scale);
        const int percent = std::min(left.m_spec.kerning, right.m_spec.kerning);   // -1 if either is off
        const double width = FontShaper::desiredGap(*gap, minimum, most, percent) - *gap;
        if (std::abs(width) < 0.5)
            continue;
        // A kern, as for \kern after a letter: a box the line can't break at.
        LineItem kern;
        kern.kind = LineItem::Kind::HBox;
        kern.width = Scaled(std::lround(width));
        kern.start = b.start;
        items.insert(i, kern);
        ++i;
    }
}

// TeX's rules for which words to hyphenate (tex.web sections 894-899): only a word
// after a space (never a paragraph's first), skipping leading non-letters, taking the
// letters up to the first non-letter, and not a word with a hyphen or dash in it.
void LineBuilder::findHyphens(QList<LineItem> &items) const
{
    Hyphenator &hyphenator = Hyphenator::shared();
    if (!hyphenator.hasPatterns())
        return;
    for (qsizetype i = 1; i < items.size(); ++i) {
        if (!items[i - 1].isSpace() || items[i].kind != LineItem::Kind::Word)
            continue;
        // Nothing but word items up to the next space.
        bool allowed = true;
        for (qsizetype k = i + 1; k < items.size() && !items[k].isSpace(); ++k) {
            if (items[k].kind != LineItem::Kind::Word) {
                allowed = false;
                break;
            }
        }
        if (!allowed)
            continue;

        const QString &word = items[i].text;
        int first = 0, units = 1;
        while (first < word.size() && !QChar::isLetter(codePointAt(word, first, units)))
            first += units;
        int end = first;
        while (end < word.size() && QChar::isLetter(codePointAt(word, end, units)))
            end += units;
        if (end - first < Hyphenator::leftHyphenMin + Hyphenator::rightHyphenMin)
            continue;
        const QList<int> places = hyphenator.hyphens(word.mid(first, end - first));
        const LineBuilder &font = items[i].builder ? *items[i].builder : *this;
        for (int place : places) {
            const QString prefix = word.left(first + place);
            const Scaled before = font.width(prefix);
            items[i].hyphens.append({first + place, before, font.width(prefix + "-") - before});
        }
    }
}

BuiltLine LineBuilder::placed(const QList<LineItem> &items, Scaled left) const
{
    BuiltLine line;
    Scaled x = left;
    for (LineItem item : items) {          // a copy of each item, so it can be changed
        item.x = x;
        x += item.width;
        line.items.append(item);
    }
    line.width = x;
    if (!items.isEmpty()) {
        line.start = items.first().start;
        line.end = items.last().start + items.last().length;
    }
    return line;
}

LineBuilder::Widest LineBuilder::widestUnbreakable(const QString &text) const
{
    Widest result;
    for (const QString &paragraph : text.split('\n')) {
        Scaled run = 0;
        bool isFirst = true;
        auto endRun = [&]() {
            result.any = std::max(result.any, run);
            if (isFirst && run > 0) {
                result.first = std::max(result.first, run);
                isFirst = false;
            }
            run = 0;
        };
        for (const LineItem &item : items(paragraph)) {
            switch (item.kind) {
            case LineItem::Kind::Word:
            case LineItem::Kind::Tie:
            case LineItem::Kind::DropCap:
            case LineItem::Kind::Label:
            case LineItem::Kind::HBox:
            case LineItem::Kind::Math:
                run += item.width;
                break;
            case LineItem::Kind::Indent:
                break;
            default:                         // spaces, fills, breaks, discretionaries
                endRun();
                break;
            }
        }
        endRun();
    }
    return result;
}

BuiltLine LineBuilder::build(const QString &text) const
{
    return placed(items(text));
}

LineItem LineBuilder::labelItem(const QString &label) const
{
    LineItem item;
    item.kind = LineItem::Kind::Label;
    item.text = label;
    item.width = width(label) + m_quad;
    return item;
}

// MARK: - Breaking a paragraph into lines

QList<BuiltLine> LineBuilder::breakLines(const QString &text, Scaled hsize, const BreakOptions &options) const
{
    Indents indents = options.indents;
    auto measure = [&](int i) -> Scaled {
        if (options.lineHsizes.isEmpty())
            return hsize;
        return options.lineHsizes[std::min<qsizetype>(i, options.lineHsizes.size() - 1)];
    };

    // A chapter's "Chapter 1" on a line of its own above the title.
    if (options.labelAbove && options.label) {
        BreakOptions titleOptions = options;
        titleOptions.labelAbove = false;
        titleOptions.label.reset();
        titleOptions.filStretch = false;
        titleOptions.evenStretch = 0;
        const QList<BuiltLine> title = breakLines(text, hsize, titleOptions);
        LineItem item;
        item.kind = LineItem::Kind::Label;
        item.text = *options.label;
        item.width = width(*options.label);
        const BuiltLine above = pack({item}, 0, true, measure(0), indents,
                                     options.alignment == Alignment::CenteredEqual ? Alignment::Centered
                                                                                   : options.alignment);
        return QList<BuiltLine>{above} + title;
    }
    if (options.alignment == Alignment::CenteredEqual) {
        // A headline that runs onto another page is set to the narrower measure.
        Scaled narrowest = hsize;
        if (!options.lineHsizes.isEmpty())
            narrowest = *std::min_element(options.lineHsizes.begin(), options.lineHsizes.end());
        return breakEqual(text, narrowest, options);
    }

    const bool justified = options.alignment == Alignment::Justified;
    QList<LineItem> items = this->items(text, justified, options.fonts, options.hyphenate, options.maths);
    if (options.dropCap) {
        if (std::optional<Scaled> made = makeDropCap(*options.dropCap, items)) {
            indents.firstLine = 0;        // the initial takes the indent's place, as with lettrine
            indents.dropCapLines = options.dropCap->lines;
            indents.dropCapWidth = *made;
        }
    }
    if (options.label)
        items.prepend(labelItem(*options.label));
    if (indents.firstLine != 0) {
        LineItem indent;
        indent.kind = LineItem::Kind::Indent;
        indent.width = indents.firstLine;
        items.prepend(indent);
    }
    if (items.isEmpty())
        return {pack({}, 0, true, measure(0), indents, options.alignment)};

    // TeX's horizontal list for the C engine: a box for each word, glue for each space,
    // \penalty10000 then glue for a tie, and a discretionary after a hyphen.
    // itemOfNode[n]: which item node n came from. pieceOfNode[n]: for a word that may be
    // hyphenated, which piece of it (or the piece before a hyphen's discretionary); -1 otherwise.
    std::vector<tx_node> nodes;
    std::vector<int> itemOfNode, pieceOfNode;
    auto append = [&](const tx_node &node, int index, int piece) {
        nodes.push_back(node);
        itemOfNode.push_back(index);
        pieceOfNode.push_back(piece);
    };
    for (int index = 0; index < items.size(); ++index) {
        const LineItem &item = items[index];
        tx_node node{};
        switch (item.kind) {
        case LineItem::Kind::Word:
            if (!item.hyphens.isEmpty()) {
                // The word's pieces as boxes, with a discretionary holding a hyphen
                // between them, as TeX's hyphenate procedure leaves it (section 903).
                Scaled done = 0;
                for (int k = 0; k < item.hyphens.size(); ++k) {
                    const LineItem::Hyphen &h = item.hyphens[k];
                    tx_node box{};
                    box.type = TX_NODE_BOX;
                    box.width = h.before - done;
                    done = h.before;
                    tx_node disc{};
                    disc.type = TX_NODE_DISC;
                    disc.pre_break = std::max<Scaled>(1, h.hyphen);
                    append(box, index, k);
                    append(disc, index, k);
                }
                node.type = TX_NODE_BOX;
                node.width = item.width - done;
                append(node, index, int(item.hyphens.size()));
                continue;
            }
            node.type = TX_NODE_BOX;
            node.width = item.width;
            break;
        case LineItem::Kind::Indent:
        case LineItem::Kind::DropCap:
        case LineItem::Kind::Label:
        case LineItem::Kind::HBox:
        case LineItem::Kind::Leaders:
        case LineItem::Kind::Math:
            node.type = TX_NODE_BOX;
            node.width = item.width;
            break;
        case LineItem::Kind::Discretionary:
            node.type = TX_NODE_DISC;
            break;
        case LineItem::Kind::Newline: {
            // LaTeX's \\: \hfil\penalty-10000.
            tx_node fil{};
            fil.type = TX_NODE_GLUE;
            fil.glue.stretch = 65536;
            fil.glue.stretch_order = TX_FIL;
            append(fil, index, -1);
            node.type = TX_NODE_PENALTY;
            node.penalty = -10000;
            break;
        }
        case LineItem::Kind::LineBreak:
            node.type = TX_NODE_PENALTY;          // TeX's \break
            node.penalty = -10000;
            break;
        case LineItem::Kind::Fill:
            node.type = TX_NODE_GLUE;             // glue of the fill order
            node.glue.stretch = item.stretch;
            node.glue.stretch_order = TX_FILL;
            break;
        case LineItem::Kind::Tie:
        case LineItem::Kind::Tab: {
            tx_node penalty{};
            penalty.type = TX_NODE_PENALTY;
            penalty.penalty = 10000;
            append(penalty, index, -1);
            node.type = TX_NODE_GLUE;
            node.glue.width = item.width;
            node.glue.stretch = item.stretch;
            node.glue.shrink = item.shrink;
            break;
        }
        case LineItem::Kind::Space:
        case LineItem::Kind::ControlSpace:
            node.type = TX_NODE_GLUE;
            node.glue.width = item.width;
            node.glue.stretch = item.stretch;     // zero unless justified
            node.glue.shrink = item.shrink;
            break;
        }
        append(node, index, -1);
    }
    // TeX drops glue at the very end of a paragraph, fills too; TX adds the \null
    // TeX users write after a final \hfill, so the fill stays.
    if (!nodes.empty() && nodes.back().type == TX_NODE_GLUE
        && items[itemOfNode.back()].kind == LineItem::Kind::Fill) {
        tx_node empty{};
        empty.type = TX_NODE_BOX;
        append(empty, itemOfNode.back(), -1);
    }
    const int nodeCount = int(nodes.size());

    // Hanging punctuation: at each place a line may break, how far the mark before it
    // may hang into the right margin, and the mark after it into the left margin.
    Scaled firstLeftHang = 0;
    if (m_spec.hangingPunctuation) {
        struct BoxWord {
            const LineItem *item = nullptr;
            bool isStart = false, isEnd = false;
        };
        auto wordOfBox = [&](int n) -> BoxWord {
            if (nodes[n].type != TX_NODE_BOX || items[itemOfNode[n]].kind != LineItem::Kind::Word)
                return {};
            const LineItem &item = items[itemOfNode[n]];
            const int piece = pieceOfNode[n];
            return {&item, piece <= 0, piece < 0 || piece == item.hyphens.size()};
        };
        auto font = [this](const LineItem &item) -> const LineBuilder & { return item.builder ? *item.builder : *this; };
        for (int n = 0; n < nodeCount; ++n) {
            if (nodes[n].type == TX_NODE_BOX)
                continue;
            if (nodes[n].type == TX_NODE_DISC && nodes[n].pre_break > 0) {
                nodes[n].right_hang = font(items[itemOfNode[n]]).hangRight(U'-');
            } else {
                int before = n - 1;
                if (before >= 0 && nodes[before].type == TX_NODE_DISC && nodes[before].pre_break == 0)
                    --before;
                if (before >= 0) {
                    const BoxWord w = wordOfBox(before);
                    if (w.item && w.isEnd && !w.item->text.isEmpty())
                        nodes[n].right_hang = font(*w.item).hangRight(lastCodePoint(w.item->text));
                }
            }
            int next = n + 1;
            while (next < nodeCount && (nodes[next].type == TX_NODE_GLUE || nodes[next].type == TX_NODE_PENALTY))
                ++next;
            if (next < nodeCount) {
                const BoxWord w = wordOfBox(next);
                if (w.item && w.isStart && !w.item->text.isEmpty())
                    nodes[n].left_hang = font(*w.item).hangLeft(firstCodePoint(w.item->text));
            }
        }
        const BoxWord w = wordOfBox(0);
        if (w.item && !w.item->text.isEmpty())
            firstLeftHang = font(*w.item).hangLeft(firstCodePoint(w.item->text));
    }

    // Plain TeX's parameters, then TeX's line_break.
    tx_params params;
    tx_plain_params(&params, hsize, m_quad, justified ? 0 : 1);
    if (options.filStretch) {
        params.right_skip.stretch = 65536;          // \centering: \rightskip=0pt plus 1fil
        params.right_skip.stretch_order = TX_FIL;
    }
    if (options.evenStretch > 0) {
        // Lines made even: each may stretch only `evenStretch`, the last too.
        params.right_skip.stretch = options.evenStretch;
        params.right_skip.stretch_order = TX_NORMAL;
        params.par_fill_skip.stretch = 0;
        params.par_fill_skip.stretch_order = TX_NORMAL;
        params.pretolerance = -1;
        params.tolerance = 10000;
    }
    params.left_skip.width = indents.left;
    params.right_skip.width = indents.right;
    params.hang_indent = indents.hanging;           // \hangafter stays 1
    params.first_left_hang = firstLeftHang;
    // Lines of different measures (\parshape): each line's room, less the hanging indent.
    std::vector<tx_scaled> shape;
    if (options.lineHsizes.size() > 1 || indents.dropCapLines > 0) {
        const int count = std::max({int(std::max<qsizetype>(1, options.lineHsizes.size())),
                                    indents.hanging != 0 ? 2 : 1, indents.dropCapLines + 1});
        for (int i = 0; i < count; ++i) {
            const bool hung = i >= 1 && indents.hanging != 0;
            shape.push_back(measure(i) - (hung ? std::abs(indents.hanging) : 0) - indents.dropCapShift(i));
        }
    }
    params.par_shape_count = int32_t(shape.size());
    params.par_shape_widths = shape.empty() ? nullptr : shape.data();

    std::vector<tx_line> ranges(nodeCount + 1);
    const int lineCount = tx_line_break(nodes.data(), nodeCount, &params, ranges.data(), int32_t(ranges.size()));
    if (lineCount <= 0)                              // can't happen; just in case
        return {pack(items, 0, true, measure(0), indents, options.alignment)};

    // Each line gets the items whose nodes it holds; a hyphenated word is split.
    QList<BuiltLine> lines;
    int lastItemUsed = -1;
    for (int i = 0; i < lineCount; ++i) {
        QList<LineItem> lineItems;
        const int lineEnd = ranges[i].end;
        int n = ranges[i].start;
        while (n < lineEnd) {
            const int index = itemOfNode[n];
            if (index == lastItemUsed && pieceOfNode[n] < 0) {    // a tie's second node
                ++n;
                continue;
            }
            lastItemUsed = index;
            int last = n;
            while (last + 1 < lineEnd && itemOfNode[last + 1] == index)
                ++last;
            const LineItem &item = items[index];
            if (item.hyphens.isEmpty()) {
                lineItems.append(item);
            } else {
                const bool endsWithHyphen = nodes[last].type == TX_NODE_DISC && last == lineEnd - 1;
                lineItems.append(piece(item, pieceOfNode[n], pieceOfNode[last], endsWithHyphen));
            }
            n = last + 1;
        }
        BuiltLine line = pack(lineItems, i, i == lineCount - 1, measure(i), indents, options.alignment);
        line.endsWithHyphen = i < lineCount - 1 && lineEnd > 0 && nodes[lineEnd - 1].type == TX_NODE_DISC;
        lines.append(line);
    }

    // TeX drops a space at the end of a paragraph; TX shows it at the end of the last
    // line, so the insertion point goes after the space just typed. It changes nothing.
    if (lastItemUsed < items.size() - 1) {
        BuiltLine &last = lines.last();               // a reference: changes the line in the list
        Scaled x = last.width;
        for (qsizetype k = lastItemUsed + 1; k < items.size(); ++k) {
            LineItem item = items[k];
            item.x = x;
            x += item.width;
            last.items.append(item);
            last.end = item.start + item.length;
        }
        last.width = x;
    }
    return lines;
}

// Pieces `first` through `last` of a word that may be hyphenated, with the hyphen at
// the end when the line breaks there.
LineItem LineBuilder::piece(const LineItem &item, int first, int last, bool hyphen) const
{
    const int count = int(item.hyphens.size());
    if (first == 0 && last == count && !hyphen)
        return item;
    const QString &word = item.text;
    auto offsetOf = [&](int k) { return k == 0 ? 0 : (k > count ? int(word.size()) : item.hyphens[k - 1].offset); };
    auto beforeOf = [&](int k) { return k == 0 ? 0 : (k > count ? item.width : item.hyphens[k - 1].before); };
    const int from = offsetOf(first), to = offsetOf(last + 1);
    LineItem part = item;
    part.text = word.mid(from, to - from);
    part.width = beforeOf(last + 1) - beforeOf(first);
    if (hyphen) {
        part.text += '-';                         // the hyphen TeX puts at the break
        part.width += item.hyphens[last].hyphen;
    }
    part.start = item.start + from;
    part.length = to - from;                      // the hyphen isn't in the text
    const Scaled startWidth = beforeOf(first);
    part.hyphens.clear();
    for (const LineItem::Hyphen &h : item.hyphens)
        if (h.offset > from && h.offset < to)
            part.hyphens.append({h.offset - from, h.before - startWidth, h.hyphen});
    return part;
}

BuiltLine LineBuilder::pack(const QList<LineItem> &items, int i, bool isLast, Scaled hsize,
                            const Indents &indents, Alignment alignment) const
{
    Scaled left = 0, right = 0;
    if (m_spec.hangingPunctuation)
        hangs(items, left, right);
    BuiltLine line = setLine(items, i, isLast, hsize, indents, alignment, left, right);
    for (const LineItem &item : items) {
        if (item.kind == LineItem::Kind::Math && item.math) {
            line.height = std::max(line.height, item.math->height);
            line.depth = std::max(line.depth, item.math->depth);
            continue;
        }
        if (item.kind != LineItem::Kind::Word && item.kind != LineItem::Kind::Label)
            continue;
        const FontShaper::HeightDepth hd = (item.builder ? *item.builder : *this).heightDepth(item.text);
        line.height = std::max(line.height, hd.height);
        line.depth = std::max(line.depth, hd.depth);
    }
    return line;
}

BuiltLine LineBuilder::setLine(const QList<LineItem> &items, int i, bool isLast, Scaled hsize,
                               const Indents &indents, Alignment alignment,
                               Scaled hangLeft, Scaled hangRight) const
{
    // The room the line has, and where its left indent ends.
    const bool hung = i >= 1 && indents.hanging != 0;
    const Scaled room = (hung ? hsize - std::abs(indents.hanging) : hsize) + hangLeft + hangRight
                        - indents.dropCapShift(i);
    const Scaled start = indents.left + (i >= 1 && indents.hanging > 0 ? indents.hanging : 0) - hangLeft
                         + indents.dropCapShift(i);
    Scaled natural = indents.left + indents.right;
    for (const LineItem &item : items)
        natural += item.width;
    const Scaled excess = room - natural;          // negative if the line is too wide
    // A line ended by \\ is set as a last line is.
    if (!items.isEmpty() && items.last().kind == LineItem::Kind::Newline)
        isLast = true;

    auto setRange = [&](BuiltLine &line) {
        if (!items.isEmpty()) {
            line.start = items.first().start;
            line.end = items.last().start + items.last().length;
        }
    };

    // Fills share all the room left over, and nothing else stretches.
    const auto fills = std::count_if(items.begin(), items.end(),
                                     [](const LineItem &item) { return item.kind == LineItem::Kind::Fill; });
    if (fills > 0 && excess > 0) {
        BuiltLine line;
        Scaled x = start;
        int fillNumber = 0;
        for (LineItem item : items) {
            item.x = x;
            if (item.kind == LineItem::Kind::Fill) {
                // Even shares, rounded so they add up to exactly `excess`.
                item.width = Scaled(int64_t(excess) * (fillNumber + 1) / fills - int64_t(excess) * fillNumber / fills);
                ++fillNumber;
            }
            x += item.width;
            line.items.append(item);
        }
        line.width = x;
        setRange(line);
        return line;
    }

    // Justified (all but the last line): TeX's glue set ratio (hpack), with each space
    // placed as hlist_out places it (section 625), so rounding errors don't add up.
    if (alignment == Alignment::Justified && !isLast) {
        int64_t totalStretch = 0, totalShrink = 0;
        for (const LineItem &item : items) {
            if (item.isSpace()) {
                totalStretch += item.stretch;
                totalShrink += item.shrink;
            }
        }
        double ratio = 0;
        bool stretching = true;
        if (excess > 0 && totalStretch > 0) {
            ratio = double(excess) / double(totalStretch);
        } else if (excess < 0 && totalShrink > 0) {
            stretching = false;
            ratio = std::min(1.0, double(-excess) / double(totalShrink));
        }
        BuiltLine line;
        Scaled x = start;
        double glueSoFar = 0;             // TeX's cur_glue
        Scaled setSoFar = 0;              // TeX's cur_g
        for (LineItem item : items) {
            item.x = x;
            Scaled w = item.width;
            if (item.isSpace() && ratio > 0) {
                glueSoFar += stretching ? double(item.stretch) : -double(item.shrink);
                const Scaled g = roundToScaled(ratio * glueSoFar);
                w += g - setSoFar;
                setSoFar = g;
            }
            x += w;
            line.items.append(item);
        }
        line.width = x;
        setRange(line);
        line.overfullBy = Scaled(std::max<int64_t>(0, -int64_t(excess) - totalShrink));
        return line;
    }

    // The other alignments: words at natural width, moved right by the room left over
    // (flush right) or half of it (centered).
    Scaled shift = 0;
    if (excess > 0) {
        if (alignment == Alignment::RaggedLeft)
            shift = excess;
        else if (alignment == Alignment::Centered || alignment == Alignment::CenteredEqual)
            shift = excess / 2;
    }
    BuiltLine line = placed(items, start + shift);
    line.overfullBy = std::max<Scaled>(0, -excess);
    return line;
}

// MARK: - Drop caps

std::optional<Scaled> LineBuilder::makeDropCap(const DropCap &dropCap, QList<LineItem> &items) const
{
    if (dropCap.lines < 2 || items.isEmpty())
        return std::nullopt;
    const LineItem first = items.first();
    if (first.start != 0 || first.kind != LineItem::Kind::Word || first.text.isEmpty())
        return std::nullopt;
    int units = 1;
    const char32_t letter = codePointAt(first.text, 0, units);
    if (!QChar::isLetter(letter) && !QChar::isNumber(letter))
        return std::nullopt;

    const LineBuilder &base = first.builder ? *first.builder : *this;
    const Scaled drop = (dropCap.lines - 1) * dropCap.lineSpacing;
    const double capHeight = std::max(1, base.m_shaper.capHeight());
    FontSpec big;
    big.family = base.m_spec.family;
    big.bold = base.m_spec.bold;
    big.italic = base.m_spec.italic;
    big.size = roundToScaled(double(base.m_spec.size) * (capHeight + drop) / capHeight);
    auto bigBuilder = std::make_shared<LineBuilder>(big);
    const QString letterText = first.text.left(units);
    const Scaled width = bigBuilder->m_shaper.inkWidth(letterText) + base.m_quad / 8;

    LineItem initial;
    initial.kind = LineItem::Kind::DropCap;
    initial.text = letterText;
    initial.drop = drop;
    initial.width = width;
    initial.length = units;
    initial.builder = bigBuilder;

    QList<LineItem> result{initial};
    if (first.text.size() > units) {
        LineItem after;
        after.kind = LineItem::Kind::Word;
        after.text = first.text.mid(units);
        after.width = base.width(after.text);
        after.start = units;
        after.length = int(after.text.size());
        after.builder = first.builder;
        result.append(after);
    }
    result.append(items.mid(1));
    items = result;
    return width;
}

// MARK: - Hanging punctuation

namespace {

// How far a mark may hang past the margin, as a share of its width: the small marks
// all the way, larger ones partly (as pdfTeX's protrusion), others not at all.
double rightHangShare(char32_t c)
{
    switch (c) {
    case U'.': case U',': case U'-': case U'‐': case U'\'': case U'’': case U'"': case U'”':
        return 1;
    case U':': case U';': case U'»': case U'›':
        return 0.5;
    case U'!': case U'?':
        return 0.2;
    case U')': case U']':
        return 0.1;
    default:
        return 0;
    }
}

double leftHangShare(char32_t c)
{
    switch (c) {
    case U'‘': case U'“': case U'\'': case U'"':
        return 1;
    case U'«': case U'‹':
        return 0.5;
    case U'(': case U'[':
        return 0.1;
    default:
        return 0;
    }
}

}  // namespace

Scaled LineBuilder::hangRight(char32_t c) const
{
    const double share = rightHangShare(c);
    return share == 0 ? 0 : roundToScaled(width(QString::fromUcs4(&c, 1)) * share);
}

Scaled LineBuilder::hangLeft(char32_t c) const
{
    const double share = leftHangShare(c);
    return share == 0 ? 0 : roundToScaled(width(QString::fromUcs4(&c, 1)) * share);
}

// How far a line's first and last marks hang out.
void LineBuilder::hangs(const QList<LineItem> &items, Scaled &left, Scaled &right) const
{
    left = right = 0;
    if (!items.isEmpty() && items.first().kind == LineItem::Kind::Word && !items.first().text.isEmpty()) {
        const LineItem &first = items.first();
        left = (first.builder ? *first.builder : *this).hangLeft(firstCodePoint(first.text));
    }
    // The last item that isn't a discretionary or a forced break.
    for (qsizetype k = items.size() - 1; k >= 0; --k) {
        const LineItem &item = items[k];
        if (item.kind == LineItem::Kind::Discretionary || item.kind == LineItem::Kind::LineBreak
            || item.kind == LineItem::Kind::Newline)
            continue;
        if (item.kind == LineItem::Kind::Word && !item.text.isEmpty())
            right = (item.builder ? *item.builder : *this).hangRight(lastCodePoint(item.text));
        break;
    }
}

// MARK: - Centered, equal lines

// As for a headline: the narrowest measure that needs no more lines than the full
// width does, found by halving; then the lines centered in the full width.
// (No hyphens: a headline is never hyphenated.)
QList<BuiltLine> LineBuilder::breakEqual(const QString &text, Scaled hsize, const BreakOptions &options) const
{
    BreakOptions centered = options;
    centered.alignment = Alignment::Centered;
    centered.hyphenate = false;
    centered.filStretch = true;
    centered.lineHsizes.clear();
    centered.dropCap.reset();
    centered.labelAbove = false;

    const QList<BuiltLine> full = breakLines(text, hsize, centered);
    if (full.size() <= 1)
        return full;
    const bool anyOverfull = std::any_of(full.begin(), full.end(), [](const BuiltLine &l) { return l.isOverfull(); });
    auto fits = [&](Scaled narrower) {
        const QList<BuiltLine> lines = breakLines(text, hsize - narrower, centered);
        const bool overfull = std::any_of(lines.begin(), lines.end(), [](const BuiltLine &l) { return l.overfullBy > 0; });
        return lines.size() <= full.size() && (anyOverfull || !overfull);
    };
    Scaled good = 0, bad = hsize;
    while (bad - good > 1) {
        const Scaled middle = (good + bad) / 2;
        if (fits(middle))
            good = middle;
        else
            bad = middle;
    }
    const Scaled measure = hsize - good;
    const QList<BuiltLine> some = good == 0 ? full : breakLines(text, measure, centered);
    BreakOptions even = centered;
    even.filStretch = false;
    even.evenStretch = std::max<Scaled>(1, measure / 4);
    QList<BuiltLine> lines = breakLines(text, measure, even);
    const bool evenOverfull = std::any_of(lines.begin(), lines.end(), [](const BuiltLine &l) { return l.overfullBy > 0; });
    if (lines.size() != some.size() || (evenOverfull && !anyOverfull))
        lines = some;
    if (good != 0) {
        for (BuiltLine &line : lines) {
            for (LineItem &item : line.items)
                item.x += good / 2;
            line.width += good / 2;
        }
    }
    return evenLastTwo(lines, text, hsize, options);
}

// The last two lines of a balanced heading, split again where they come out most
// nearly equal (the first the longer, if they can't be equal).
QList<BuiltLine> LineBuilder::evenLastTwo(const QList<BuiltLine> &lines, const QString &text, Scaled hsize,
                                          const BreakOptions &options) const
{
    const qsizetype n = lines.size();
    const Indents &indents = options.indents;
    if (n < 2 || indents.hanging != 0 || indents.dropCapLines > 0)
        return lines;
    const int from = lines[n - 2].start;
    QList<LineItem> tail;
    for (const LineItem &item : items(text, false, options.fonts, false, options.maths))
        if (item.start >= from)
            tail.append(item);
    if (n == 2 && options.label)
        tail.prepend(labelItem(*options.label));
    for (const LineItem &item : tail)
        if (item.kind != LineItem::Kind::Word && item.kind != LineItem::Kind::Space
            && item.kind != LineItem::Kind::Label)
            return lines;
    QList<LineItem> trailing;
    while (!tail.isEmpty() && tail.last().isSpace())
        trailing.prepend(tail.takeLast());
    const Scaled room = hsize - indents.left - indents.right;
    auto widthOf = [&](qsizetype from, qsizetype to) {
        Scaled w = 0;
        for (qsizetype k = from; k < to; ++k)
            w += tail[k].width;
        return w;
    };
    qsizetype split = -1;
    Scaled bestDifference = 0;
    for (qsizetype k = 1; k < tail.size(); ++k) {
        if (!tail[k].isSpace())
            continue;
        const Scaled top = widthOf(0, k), bottom = widthOf(k + 1, tail.size());
        if (top > room || bottom > room)
            continue;
        const Scaled difference = top - bottom;
        if (split >= 0 && (std::abs(difference) > std::abs(bestDifference)
                           || (std::abs(difference) == std::abs(bestDifference) && difference < bestDifference)))
            continue;
        split = k;
        bestDifference = difference;
    }
    if (split < 0)
        return lines;
    QList<BuiltLine> result = lines.mid(0, n - 2);
    result.append(pack(tail.mid(0, split), int(n - 2), false, hsize, indents, Alignment::Centered));
    BuiltLine last = pack(tail.mid(split + 1), int(n - 1), true, hsize, indents, Alignment::Centered);
    for (LineItem item : trailing) {
        item.x = last.width;
        last.width += item.width;
        last.items.append(item);
        last.end = item.start + item.length;
    }
    result.append(last);
    return result;
}
