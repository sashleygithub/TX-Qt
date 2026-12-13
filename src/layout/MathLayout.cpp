#include "layout/MathLayout.h"

#include <algorithm>
#include <cmath>
#include <limits>

// MARK: - The box

void MathBox::add(const MathBox &box, Scaled dx, Scaled dy)
{
    for (Glyph g : box.glyphs) {
        g.x += dx;
        g.y += dy;
        glyphs.append(g);
    }
    for (Rule r : box.rules) {
        r.x += dx;
        r.y += dy;
        rules.append(r);
    }
    for (Slot s : box.placeholders) {
        s.x += dx;
        s.y += dy;
        placeholders.append(s);
    }
    for (Caret c : box.carets) {
        c.x += dx;
        c.y += dy;
        carets.append(c);
    }
    if (box.ghost)
        return;
    height = std::max(height, dy + box.height);
    depth = std::max(depth, box.depth - dy);
}

const MathBox::Caret *MathBox::caret(const MathPlace &place) const
{
    for (const Caret &c : carets)
        if (c.place == place)
            return &c;
    return nullptr;
}

MathPlace MathBox::nearest(Scaled x, Scaled y) const
{
    // The caret whose line is nearest: first by height (inside its reach counts as 0),
    // then across.
    const Caret *best = nullptr;
    double bestScore = std::numeric_limits<double>::max();
    for (const Caret &c : carets) {
        const double dy = y > c.y + c.height ? y - (c.y + c.height) : (y < c.y - c.depth ? (c.y - c.depth) - y : 0);
        const double score = dy * 3 + std::abs(double(x - c.x));
        if (score < bestScore) {
            bestScore = score;
            best = &c;
        }
    }
    return best ? best->place : MathPlace{};
}

// MARK: - Characters

char32_t MathLayout::mathCharacter(char32_t c)
{
    // Unicode's Mathematical Alphanumeric Symbols: the italic letters TeX's \fam1
    // (cmmi) gave. The italic h is Planck's constant, U+210E, outside the block.
    if (c >= U'a' && c <= U'z')
        return c == U'h' ? 0x210E : 0x1D44E + (c - U'a');
    if (c >= U'A' && c <= U'Z')
        return 0x1D434 + (c - U'A');
    if (c >= 0x03B1 && c <= 0x03C9)                 // α to ω
        return 0x1D6FC + (c - 0x03B1);
    switch (c) {
    case 0x03F5: return 0x1D716;                     // ϵ
    case 0x03D1: return 0x1D717;                     // ϑ
    case 0x03D5: return 0x1D719;                     // ϕ
    case 0x03F1: return 0x1D71A;                     // ϱ
    case 0x03D6: return 0x1D71B;                     // ϖ
    default: return c;
    }
}

namespace {

// TeX's styles (tex.web section 688): display, text, script and scriptscript, each
// also cramped (odd numbers), with the rules for the style of a script, numerator
// and denominator (section 702).
enum Style { D = 0, Dc = 1, T = 2, Tc = 3, S = 4, Sc = 5, SS = 6, SSc = 7 };
bool cramped(int s) { return s & 1; }
int crampedStyle(int s) { return 2 * (s / 2) + 1; }
int supStyle(int s) { return 2 * (s / 4) + 4 + (s % 2); }
int subStyle(int s) { return 2 * (s / 4) + 5; }
int numStyle(int s) { return s + 2 - 2 * (s / 6); }
int denomStyle(int s) { return 2 * (s / 2) + 1 + 2 - 2 * (s / 6); }

// TeX's table of spaces between atoms (section 764): rows are the class on the left,
// columns the class on the right, in the order Ord Op Bin Rel Open Close Punct Inner.
// 0 none, 1 thin, 2 thin (not in scripts), 3 medium (not in scripts), 4 thick (not in
// scripts), * can't happen.
const char *const kSpacing[8] = {
    "02340001", "22*40001", "33**3**3", "44*04004", "00*00000", "02340001", "11*11111", "12341011",
};

class Setter
{
public:
    Setter(std::shared_ptr<const MathFont> font, Scaled size) : m_font(std::move(font)), m_size(size) {}

    MathBox list(const MathList &list, int style, std::vector<std::pair<int, MathSlot>> &path, bool optional);

private:
    // The size of the type in a style: the text size, or the script sizes.
    Scaled size(int style) const
    {
        const MathFont::Constants &c = m_font->constants();
        if (style >= SS)
            return Scaled(qint64(m_size) * c.scriptScriptPercentScaleDown / 100);
        if (style >= S)
            return Scaled(qint64(m_size) * c.scriptPercentScaleDown / 100);
        return m_size;
    }
    // Design units to sp at a style's size.
    Scaled u(int units, int style) const
    {
        return Scaled(std::llround(double(units) * size(style) / m_font->unitsPerEm()));
    }
    const MathFont::Constants &c() const { return m_font->constants(); }

    MathBox glyphBox(quint32 glyph, int style, Scaled *italic = nullptr) const;
    MathBox symbol(const MathAtom &atom, int style, Scaled *italic) const;
    MathBox bigOperator(const MathAtom &atom, int style, Scaled *italic) const;
    MathBox radical(const MathAtom &atom, int style, std::vector<std::pair<int, MathSlot>> &path, int index);
    MathBox fraction(const MathAtom &atom, int style, std::vector<std::pair<int, MathSlot>> &path, int index);
    MathBox slotList(const MathAtom &atom, MathSlot slot, int style, std::vector<std::pair<int, MathSlot>> &path,
                     int index);
    MathBox atom(const MathAtom &atom, int style, std::vector<std::pair<int, MathSlot>> &path, int index);
    MathBox placeholder(int style) const;
    MathBox stretched(quint32 base, Scaled need, int style) const;
    MathBox fenced(const MathAtom &atom, int style, std::vector<std::pair<int, MathSlot>> &path, int index);
    MathBox accent(const MathAtom &atom, int style, std::vector<std::pair<int, MathSlot>> &path, int index);
    MathBox fence(const MathBox &body, const QString &open, const QString &close, int style) const;
    MathBox matrix(const MathAtom &atom, int style, std::vector<std::pair<int, MathSlot>> &path, int index);
    int m_roman = 0;                          // inside \mathrm: letters upright

    std::shared_ptr<const MathFont> m_font;
    Scaled m_size;
};

MathBox Setter::glyphBox(quint32 glyph, int style, Scaled *italic) const
{
    MathBox box;
    const MathFont::Ink ink = m_font->ink(glyph);
    box.width = u(m_font->advance(glyph), style);
    box.height = std::max(0, u(ink.top, style));
    box.depth = std::max(0, -u(ink.bottom, style));
    box.glyphs.append({glyph, 0, 0, size(style)});
    if (italic)
        *italic = u(m_font->italicCorrection(glyph), style);
    return box;
}

MathBox Setter::symbol(const MathAtom &atom, int style, Scaled *italic) const
{
    // Usually one character; an unknown command ("\foo") is set letter by letter.
    MathBox box;
    *italic = 0;
    // TeX's spaces: so many mu (eighteenths of an em) of empty room.
    const Scaled mu = size(style) / 18;
    if (atom.symbol == spaceNamed(",")) { box.width = 3 * mu; return box; }
    if (atom.symbol == spaceNamed(":")) { box.width = 4 * mu; return box; }
    if (atom.symbol == spaceNamed(";")) { box.width = 5 * mu; return box; }
    if (atom.symbol == spaceNamed("quad")) { box.width = 18 * mu; return box; }
    if (atom.symbol == spaceNamed("qquad")) { box.width = 36 * mu; return box; }
    const QList<uint> chars = atom.symbol.toUcs4();
    for (uint ch : chars) {
        const char32_t mapped = (atom.mathClass == MathClass::Ord && chars.size() == 1 && m_roman == 0)
                                    ? MathLayout::mathCharacter(ch) : char32_t(ch);
        quint32 g = m_font->glyph(mapped);
        if (g == 0)
            g = m_font->glyph(ch);
        MathBox one = glyphBox(g, style, italic);
        box.add(one, box.width, 0);
        box.width += one.width;
    }
    return box;
}

// Rule 13: a big operator, larger in display style, centered on the axis.
MathBox Setter::bigOperator(const MathAtom &atom, int style, Scaled *italic) const
{
    const QList<uint> chars = atom.symbol.toUcs4();
    quint32 g = chars.isEmpty() ? 0 : m_font->glyph(chars.first());
    if (style < T) {
        // The first larger size at least DisplayOperatorMinHeight tall.
        for (const MathFont::Variant &v : m_font->verticalVariants(g)) {
            g = v.glyph;
            if (v.advance >= c().displayOperatorMinHeight)
                break;
        }
    }
    MathBox box = glyphBox(g, style, italic);
    const Scaled shift = (box.height - box.depth) / 2 - u(c().axisHeight, style);
    MathBox centered;
    centered.add(box, 0, -shift);
    centered.width = box.width;
    return centered;
}

MathBox Setter::placeholder(int style) const
{
    // About the size of a capital letter, so the box reads as "something goes here".
    MathBox box;
    const Scaled em = size(style);
    box.width = em * 6 / 10;
    box.height = em * 7 / 10;
    box.depth = em / 10;
    return box;
}

MathBox Setter::list(const MathList &list, int style, std::vector<std::pair<int, MathSlot>> &path, bool optional)
{
    MathBox box;
    const Scaled em = size(style);
    if (list.empty()) {
        // An empty slot: a placeholder the user can see and type into.
        const MathBox p = placeholder(style);
        MathBox::Slot slot{MathPlace{path, 0}, 0, 0, p.width, p.height, p.depth, optional};
        box.placeholders.append(slot);
        box.carets.append({MathPlace{path, 0}, p.width / 2, 0, p.height, p.depth});
        if (optional) {
            box.ghost = true;
        } else {
            box.width = p.width;
            box.height = p.height;
            box.depth = p.depth;
        }
        return box;
    }

    // First pass (rules 5 and 6): a Bin after nothing or after Bin, Op, Rel, Open or
    // Punct is an Ord; so is one before Rel, Close or Punct, or at the end.
    std::vector<MathClass> classes;
    for (const MathAtom &a : list)
        classes.push_back(a.mathClass);
    for (size_t i = 0; i < classes.size(); ++i) {
        if (classes[i] != MathClass::Bin)
            continue;
        const MathClass before = i == 0 ? MathClass::Op : classes[i - 1];
        if (i == 0 || before == MathClass::Bin || before == MathClass::Op || before == MathClass::Rel
            || before == MathClass::Open || before == MathClass::Punct)
            classes[i] = MathClass::Ord;
        else if (i + 1 == classes.size())
            classes[i] = MathClass::Ord;
        else if (classes[i + 1] == MathClass::Rel || classes[i + 1] == MathClass::Close
                 || classes[i + 1] == MathClass::Punct)
            classes[i] = MathClass::Ord;
    }

    // Second pass (section 760): each atom's box, with the spaces of the table between.
    const Scaled mu = em / 18;
    QList<Scaled> starts, ends;
    for (int i = 0; i < int(list.size()); ++i) {
        if (i > 0) {
            const char code = kSpacing[int(classes[i - 1])][int(classes[i])];
            Scaled space = 0;
            const bool script = style >= S;
            switch (code) {
            case '1': space = 3 * mu; break;                      // \thinmuskip
            case '2': space = script ? 0 : 3 * mu; break;
            case '3': space = script ? 0 : 4 * mu; break;         // \medmuskip
            case '4': space = script ? 0 : 5 * mu; break;         // \thickmuskip
            default: break;
            }
            box.width += space;
        }
        const MathBox one = atom(list[i], style, path, i);
        starts.append(box.width);
        box.add(one, box.width, 0);
        box.width += one.width;
        ends.append(box.width);
    }

    // The insertion point between atoms: midway across the space between them.
    const Scaled reachUp = std::max(box.height, em * 7 / 10), reachDown = std::max(box.depth, em / 5);
    for (int i = 0; i <= int(list.size()); ++i) {
        Scaled x = 0;
        if (i == 0)
            x = 0;
        else if (i == int(list.size()))
            x = box.width;
        else
            x = (ends[i - 1] + starts[i]) / 2;
        box.carets.append({MathPlace{path, i}, x, 0, reachUp, reachDown});
    }
    return box;
}

MathBox Setter::slotList(const MathAtom &atom, MathSlot slot, int style, std::vector<std::pair<int, MathSlot>> &path,
                         int index)
{
    path.push_back({index, slot});
    MathBox box = list(*atom.list(slot), style, path, atom.isOptional(slot));
    path.pop_back();
    return box;
}

// A glyph that grows (a root sign, a parenthesis): the first of the font's larger
// sizes at least `need` tall, or one built from its pieces (tex.web's var_delimiter).
MathBox Setter::stretched(quint32 base, Scaled need, int style) const
{
    MathBox sign;
    bool found = false;
    quint32 largest = base;
    for (const MathFont::Variant &v : m_font->verticalVariants(base)) {
        largest = v.glyph;
        if (u(v.advance, style) >= need) {
            sign = glyphBox(v.glyph, style);
            found = true;
            break;
        }
    }
    const QList<MathFont::Part> parts = m_font->verticalAssembly(base);
    if (!found && !parts.isEmpty()) {
        // As many extenders as it takes: the fewest whose parts, overlapping as little
        // as allowed, reach `need`; then the overlaps grown evenly to fit it exactly.
        const int overlapMin = m_font->minConnectorOverlap();
        for (int repeats = 0; repeats < 200; ++repeats) {
            QList<MathFont::Part> pieces;
            for (const MathFont::Part &p : parts) {
                if (!p.extender) {
                    pieces.append(p);
                    continue;
                }
                for (int r = 0; r < repeats; ++r)
                    pieces.append(p);
            }
            int total = 0;
            for (const MathFont::Part &p : pieces)
                total += p.fullAdvance;
            const int joins = int(pieces.size()) - 1;
            const int longest = total - joins * overlapMin;
            if (u(longest, style) < need && repeats < 199)
                continue;
            // Grow the overlaps (not past the shortest connector) to come out at `need`.
            int overlap = overlapMin;
            if (joins > 0) {
                const int needUnits = int(std::lround(double(need) * m_font->unitsPerEm() / size(style)));
                int most = std::numeric_limits<int>::max();
                for (int k = 0; k < joins; ++k)
                    most = std::min(most, std::min(pieces[k].endConnector, pieces[k + 1].startConnector));
                overlap = std::clamp((total - needUnits) / joins, overlapMin, std::max(overlapMin, most));
            }
            int y = 0;
            for (const MathFont::Part &p : pieces) {
                MathBox one = glyphBox(p.glyph, style);
                sign.add(one, 0, u(y, style));
                sign.width = std::max(sign.width, one.width);
                y += p.fullAdvance - overlap;
            }
            break;
        }
        found = true;
    }
    if (!found)
        sign = glyphBox(largest, style);
    return sign;
}

// Rule 11: \sqrt, with the font's radical sign (a larger size, or built from pieces),
// and rule 11's clearance from the MATH table; the degree as LuaTeX places it.
MathBox Setter::radical(const MathAtom &atom, int style, std::vector<std::pair<int, MathSlot>> &path, int index)
{
    const MathBox body = slotList(atom, MathSlot::Body, crampedStyle(style), path, index);
    const Scaled theta = u(c().radicalRuleThickness, style);
    Scaled gap = u(style < T ? c().radicalDisplayStyleVerticalGap : c().radicalVerticalGap, style);
    const Scaled need = body.height + body.depth + gap + theta;

    // The sign: the first size tall enough, or one built from pieces.
    const MathBox sign = stretched(m_font->glyph(0x221A), need, style);

    // Rule 11: any room the sign has to spare goes half above the radicand.
    const Scaled signTotal = sign.height + sign.depth;
    if (signTotal > need)
        gap += (signTotal - need) / 2;
    const Scaled top = body.height + gap + theta;       // the rule's top
    const Scaled signShift = top - sign.height;

    MathBox box;
    // The degree, in scriptscript style, raised by RadicalDegreeBottomRaisePercent of
    // the sign's height; the kerns before and after it from the MATH table.
    const MathBox degree = slotList(atom, MathSlot::Degree, SS, path, index);
    Scaled signX = 0;
    if (!atom.degree.empty()) {
        const Scaled before = u(c().radicalKernBeforeDegree, style), after = u(c().radicalKernAfterDegree, style);
        signX = std::max(0, before + degree.width + after);
        const Scaled degreeX = signX - after - degree.width;
        const Scaled raise = Scaled(qint64(signTotal) * c().radicalDegreeBottomRaisePercent / 100);
        box.add(degree, degreeX, signShift - sign.depth + raise + degree.depth);
    } else {
        const Scaled raise = Scaled(qint64(signTotal) * c().radicalDegreeBottomRaisePercent / 100);
        box.add(degree, 0, signShift - sign.depth + raise);       // a ghost: room for nothing
    }
    box.add(sign, signX, signShift);
    box.add(body, signX + sign.width, 0);
    box.rules.append({signX + sign.width, top - theta, body.width, theta});
    box.width = signX + sign.width + body.width;
    box.height = std::max(box.height, top + u(c().radicalExtraAscender, style));
    return box;
}

// Rule 15: \frac, with its numerator and denominator in the smaller styles, kept
// clear of the bar, between null delimiters (\nulldelimiterspace, 1.2pt at 10pt).
MathBox Setter::fraction(const MathAtom &atom, int style, std::vector<std::pair<int, MathSlot>> &path, int index)
{
    const MathBox num = slotList(atom, MathSlot::Numerator, numStyle(style), path, index);
    const MathBox den = slotList(atom, MathSlot::Denominator, denomStyle(style), path, index);
    const bool display = style < T;
    const Scaled theta = u(c().fractionRuleThickness, style);
    const Scaled axis = u(c().axisHeight, style);
    Scaled shiftUp = u(display ? c().fractionNumeratorDisplayStyleShiftUp : c().fractionNumeratorShiftUp, style);
    Scaled shiftDown = u(display ? c().fractionDenominatorDisplayStyleShiftDown : c().fractionDenominatorShiftDown, style);
    const Scaled gapNum = u(display ? c().fractionNumDisplayStyleGapMin : c().fractionNumeratorGapMin, style);
    const Scaled gapDen = u(display ? c().fractionDenomDisplayStyleGapMin : c().fractionDenominatorGapMin, style);
    const Scaled clearNum = (shiftUp - num.depth) - (axis + theta / 2);
    if (clearNum < gapNum)
        shiftUp += gapNum - clearNum;
    const Scaled clearDen = (axis - theta / 2) - (den.height - shiftDown);
    if (clearDen < gapDen)
        shiftDown += gapDen - clearDen;

    const Scaled nullDelimiter = size(style) * 12 / 100;
    const Scaled w = std::max(num.width, den.width);
    MathBox box;
    box.add(num, nullDelimiter + (w - num.width) / 2, shiftUp);
    box.add(den, nullDelimiter + (w - den.width) / 2, -shiftDown);
    box.rules.append({nullDelimiter, axis - theta / 2, w, theta});
    box.width = w + 2 * nullDelimiter;
    return box;
}

// Rule 19: \left and \right, grown to cover what is between them, centered on
// the axis (\delimiterfactor 901, \delimitershortfall 5pt).
MathBox Setter::fenced(const MathAtom &atom, int style, std::vector<std::pair<int, MathSlot>> &path, int index)
{
    const MathBox body = slotList(atom, MathSlot::Body, style, path, index);
    return fence(body, atom.symbol, atom.closing, style);
}

// Delimiters on both sides of a box, grown to cover it.
MathBox Setter::fence(const MathBox &body, const QString &open, const QString &close, int style) const
{
    const Scaled axis = u(c().axisHeight, style);
    const Scaled delta = std::max(body.height - axis, body.depth + axis);
    const Scaled need = std::max(Scaled(qint64(delta) * 2 * 901 / 1000), 2 * delta - size(style) / 2);
    auto delimiter = [&](const QString &d) {
        MathBox box;
        const QList<uint> chars = d.toUcs4();
        if (d == "." || chars.isEmpty()) {
            box.width = size(style) * 12 / 100;           // \nulldelimiterspace
            return box;
        }
        const MathBox grown = stretched(m_font->glyph(chars.first()), need, style);
        box.add(grown, 0, -((grown.height - grown.depth) / 2 - axis));
        box.width = grown.width;
        return box;
    };
    const MathBox left = delimiter(open), right = delimiter(close);
    MathBox box;
    box.add(left, 0, 0);
    box.add(body, left.width, 0);
    box.add(right, left.width + body.width, 0);
    box.width = left.width + body.width + right.width;
    return box;
}

// A matrix, as LaTeX's array environment sets one (an \halign in a \vcenter): the
// cells in text style, each column \arraycolsep (half an em) clear of the next on
// both sides, every row at least as tall and deep as \@arstrut (0.7 and 0.3 of a
// 12pt \baselineskip at 10pt), the rows touching, and the whole centered on the
// axis. A | in an array's columns is a rule (\arrayrulewidth, 0.4pt) from top to
// bottom. amsmath's matrices leave out the room outside the first and last columns,
// and pmatrix and the others put \left( and \right) around.
MathBox Setter::matrix(const MathAtom &a, int style, std::vector<std::pair<int, MathSlot>> &path, int index)
{
    const int cellStyle = style < T ? T : style;
    const Scaled em = size(cellStyle);
    const Scaled colSep = em / 2, ruleWidth = em * 4 / 100, ruleGap = em / 5;
    const Scaled strutHeight = em * 84 / 100, strutDepth = em * 36 / 100;
    const int columns = std::max(1, a.columns), rows = std::max(1, a.rows());
    const bool array = a.environment == "array";

    // The columns' alignments, and how many rules come before each column (and after
    // the last).
    std::vector<QChar> align(size_t(columns), QChar('c'));
    std::vector<int> rulesBefore(size_t(columns) + 1, 0);
    if (array) {
        int column = 0;
        for (QChar ch : a.columnSpec) {
            if (ch == '|')
                rulesBefore[size_t(std::min(column, columns))] += 1;
            else if ((ch == 'c' || ch == 'l' || ch == 'r') && column < columns)
                align[size_t(column++)] = ch;
        }
    }

    // Each cell's box; the columns' widths, the rows' heights and depths.
    std::vector<MathBox> boxes;
    std::vector<Scaled> widths(size_t(columns), 0), heights(size_t(rows), strutHeight), depths(size_t(rows), strutDepth);
    for (int k = 0; k < int(a.cells.size()); ++k) {
        path.push_back({index, cellSlot(k)});
        MathBox cell = list(a.cells[k], cellStyle, path, false);
        path.pop_back();
        const int r = k / columns, col = k % columns;
        widths[size_t(col)] = std::max(widths[size_t(col)], cell.width);
        heights[size_t(r)] = std::max(heights[size_t(r)], cell.height);
        depths[size_t(r)] = std::max(depths[size_t(r)], cell.depth);
        boxes.push_back(cell);
    }

    // Across: where each column starts, and the rules between.
    std::vector<Scaled> starts(size_t(columns), 0);
    std::vector<Scaled> ruleXs;
    Scaled x = 0;
    for (int col = 0; col <= columns; ++col) {
        for (int n = 0; n < rulesBefore[size_t(col)]; ++n) {
            if (n > 0)
                x += ruleGap;                                   // \doublerulesep
            ruleXs.push_back(x);
            x += ruleWidth;
        }
        if (col == columns)
            break;
        if (array || col > 0)
            x += colSep;
        starts[size_t(col)] = x;
        x += widths[size_t(col)];
        if (array || col + 1 < columns)
            x += colSep;
    }
    const Scaled width = x;

    // Down: each row's baseline, from the first row's (0); then all centered on the axis.
    std::vector<Scaled> baselines(size_t(rows), 0);
    for (int r = 1; r < rows; ++r)
        baselines[size_t(r)] = baselines[size_t(r - 1)] - depths[size_t(r - 1)] - heights[size_t(r)];
    const Scaled top = heights[0], bottom = baselines[size_t(rows - 1)] - depths[size_t(rows - 1)];
    const Scaled shift = u(c().axisHeight, cellStyle) - (top + bottom) / 2;

    MathBox body;
    for (int k = 0; k < int(boxes.size()); ++k) {
        const int r = k / columns, col = k % columns;
        const MathBox &cell = boxes[size_t(k)];
        const Scaled room = widths[size_t(col)] - cell.width;
        const QChar al = align[size_t(col)];
        const Scaled dx = al == 'l' ? 0 : (al == 'r' ? room : room / 2);
        body.add(cell, starts[size_t(col)] + dx, baselines[size_t(r)] + shift);
    }
    for (Scaled rx : ruleXs)
        body.rules.append({rx, bottom + shift, ruleWidth, top - bottom});
    body.width = width;
    body.height = std::max(body.height, top + shift);
    body.depth = std::max(body.depth, -(bottom + shift));
    if (a.symbol == "." && a.closing == ".")
        return body;
    return fence(body, a.symbol, a.closing, style);
}

// Rule 12: an accent over its nucleus, where the font's top accent attachments say
// (the middle, if they don't), no lower than AccentBaseHeight allows.
MathBox Setter::accent(const MathAtom &atom, int style, std::vector<std::pair<int, MathSlot>> &path, int index)
{
    const MathBox body = slotList(atom, MathSlot::Body, crampedStyle(style), path, index);
    const QList<uint> chars = atom.symbol.toUcs4();
    const quint32 g = chars.isEmpty() ? 0 : m_font->glyph(chars.first());
    const MathBox mark = glyphBox(g, style);
    const MathFont::Ink ink = m_font->ink(g);
    const Scaled markMiddle = u(m_font->topAccent(g).value_or((ink.left + ink.right) / 2), style);
    Scaled bodyMiddle = body.width / 2;
    if (body.glyphs.size() == 1) {
        const quint32 bg = body.glyphs.first().glyph;
        const MathFont::Ink bodyInk = m_font->ink(bg);
        bodyMiddle = body.glyphs.first().x + u(m_font->topAccent(bg).value_or((bodyInk.left + bodyInk.right) / 2), style);
    }
    const Scaled raise = std::max(0, body.height - u(c().accentBaseHeight, style));
    MathBox box;
    box.add(body, 0, 0);
    box.add(mark, bodyMiddle - markMiddle, raise);
    box.width = body.width;
    return box;
}

MathBox Setter::atom(const MathAtom &a, int style, std::vector<std::pair<int, MathSlot>> &path, int index)
{
    // The nucleus.
    MathBox nucleus;
    Scaled italic = 0;
    bool isCharacter = false;
    switch (a.kind) {
    case MathAtom::Kind::Symbol:
        if (a.mathClass == MathClass::Op && a.symbol.toUcs4().size() > 1) {
            // \sin, \lim: the name in upright letters.
            ++m_roman;
            nucleus = symbol(a, style, &italic);
            --m_roman;
            italic = 0;
        } else if (a.mathClass == MathClass::Op) {
            nucleus = bigOperator(a, style, &italic);
        } else {
            nucleus = symbol(a, style, &italic);
            isCharacter = a.symbol.toUcs4().size() == 1;
        }
        break;
    case MathAtom::Kind::Group: {
        nucleus = slotList(a, MathSlot::Body, style, path, index);
        if (nucleus.ghost) {
            // An empty {} holding scripts: its slot is shown, but it is nothing.
            MathBox empty;
            empty.add(nucleus, 0, 0);
            nucleus = empty;
        }
        break;
    }
    case MathAtom::Kind::Radical:
        nucleus = radical(a, style, path, index);
        break;
    case MathAtom::Kind::Fraction:
        nucleus = fraction(a, style, path, index);
        break;
    case MathAtom::Kind::Fenced:
        nucleus = fenced(a, style, path, index);
        break;
    case MathAtom::Kind::Accent:
        nucleus = accent(a, style, path, index);
        break;
    case MathAtom::Kind::Roman:
        ++m_roman;
        nucleus = slotList(a, MathSlot::Body, style, path, index);
        --m_roman;
        break;
    case MathAtom::Kind::Matrix:
        nucleus = matrix(a, style, path, index);
        break;
    }
    if (!a.hasSub && !a.hasSup) {
        // Rule 17 would add the italic correction after a letter; with OpenType math
        // fonts it is used only before a superscript (as LuaTeX and XeTeX do), else
        // f(x) gets a gap.
        return nucleus;
    }

    const MathBox sup = a.hasSup ? slotList(a, MathSlot::Sup, supStyle(style), path, index) : MathBox();
    const MathBox sub = a.hasSub ? slotList(a, MathSlot::Sub, subStyle(style), path, index) : MathBox();

    // Rule 13a: limits above and below a big operator in display style.
    if (a.mathClass == MathClass::Op && a.limits && style < T) {
        MathBox box;
        const Scaled w = std::max({nucleus.width, sup.ghost ? 0 : sup.width, sub.ghost ? 0 : sub.width});
        box.add(nucleus, (w - nucleus.width) / 2, 0);
        if (a.hasSup) {
            const Scaled up = nucleus.height + std::max(u(c().upperLimitGapMin, style),
                                                        u(c().upperLimitBaselineRiseMin, style) - sup.depth) + sup.depth;
            box.add(sup, (w - sup.width) / 2 + italic / 2, up);
        }
        if (a.hasSub) {
            const Scaled down = nucleus.depth + std::max(u(c().lowerLimitGapMin, style),
                                                         u(c().lowerLimitBaselineDropMin, style) - sub.height) + sub.height;
            box.add(sub, (w - sub.width) / 2 - italic / 2, -down);
        }
        box.width = w;
        return box;
    }

    // Rule 18: scripts beside the nucleus.
    const int supSize = supStyle(style), subSize = subStyle(style);
    Scaled up = isCharacter ? 0 : nucleus.height - u(c().superscriptBaselineDropMax, supSize);
    Scaled down = isCharacter ? 0 : nucleus.depth + u(c().subscriptBaselineDropMin, subSize);
    if (a.hasSup) {
        up = std::max({up, u(cramped(style) ? c().superscriptShiftUpCramped : c().superscriptShiftUp, style),
                       sup.depth + u(c().superscriptBottomMin, style)});
    }
    if (a.hasSub && !a.hasSup) {
        down = std::max({down, u(c().subscriptShiftDown, style), sub.height - u(c().subscriptTopMax, style)});
    } else if (a.hasSub) {
        down = std::max(down, u(c().subscriptShiftDown, style));
        // Rule 18e: keep the scripts apart, then the superscript's bottom up.
        const Scaled gap = (up - sup.depth) - (sub.height - down);
        const Scaled gapMin = u(c().subSuperscriptGapMin, style);
        if (gap < gapMin)
            down += gapMin - gap;
        const Scaled psi = u(c().superscriptBottomMaxWithSubscript, style) - (up - sup.depth);
        if (psi > 0) {
            up += psi;
            down -= psi;
        }
    }
    MathBox box;
    box.add(nucleus, 0, 0);
    // The superscript after the italic correction; a big operator's subscript tucked
    // in under it (its width already counts the correction).
    const bool op = a.mathClass == MathClass::Op;
    const Scaled nucleusWidth = nucleus.width + (op ? italic : 0);
    Scaled right = nucleusWidth;
    if (a.hasSup) {
        const Scaled x = op ? nucleusWidth : nucleus.width + italic;
        box.add(sup, x, up);
        right = std::max(right, x + (sup.ghost ? 0 : sup.width));
    }
    if (a.hasSub) {
        const Scaled x = op ? nucleusWidth - italic : nucleus.width;
        box.add(sub, x, -down);
        right = std::max(right, x + (sub.ghost ? 0 : sub.width));
    }
    const bool anyScript = (a.hasSup && !sup.ghost) || (a.hasSub && !sub.ghost);
    box.width = right + (anyScript ? u(c().spaceAfterScript, style) : 0);
    return box;
}

}  // namespace

MathBox MathLayout::layOut(const MathFormula &formula, std::shared_ptr<const MathFont> font, Scaled size)
{
    MathBox box;
    box.font = font;
    if (!font || !font->isValid())
        return box;
    Setter setter(font, size);
    std::vector<std::pair<int, MathSlot>> path;
    MathBox set = setter.list(formula.list, formula.display ? D : T, path, false);
    set.ghost = false;
    box.add(set, 0, 0);
    box.width = set.width;
    return box;
}
