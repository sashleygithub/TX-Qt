// Tests of TeX's mathematics: formulas read and written as LaTeX, the editor's
// insertion point and changes, the MATH table, and formulas set by Appendix G.

#include "layout/MathFont.h"
#include "layout/MathLayout.h"
#include "model/Math.h"
#include "model/TXFile.h"

#include <QTest>

class TestMath : public QObject
{
    Q_OBJECT

private slots:
    void latinRoundTrip();
    void editing();
    void deleting();
    void mathTable();
    void layout();
    void savedInFile();
    void matrices();
};

static const Scaled pt = kSpPerPoint;

void TestMath::latinRoundTrip()
{
    for (const char *tex : {"x+1", "\\sqrt[3]{x}", "\\frac{a}{b}", "x^{2}_{i}", "\\alpha\\le\\beta",
                            "\\sum_{i}^{n}", "{}^{14}C", "\\sqrt{}", "a-b*c", "\\{x\\}",
                            "\\left(\\frac{a}{b}\\right)", "\\left\\langle x\\right|", "\\vec{F}=m\\vec{a}",
                            "\\mathrm{H}_{2}\\mathrm{O}", "\\int u\\,dv", "a\\;(\\mathrm{mod}\\;p)", "\\lim_{x\\to0}\\frac{\\sin x}{x}"}) {
        const MathFormula f = MathFormula::fromTeX(tex);
        QCOMPARE(f.toTeX(), QString(tex).replace("x^{2}_{i}", "x_{i}^{2}"));
        QCOMPARE(MathFormula::fromTeX(f.toTeX()), f);
    }
    // Braces may be left out, as in TeX.
    QCOMPARE(MathFormula::fromTeX("x^2").toTeX(), QString("x^{2}"));
    QCOMPARE(MathFormula::fromTeX("f'(x)").toTeX(), QString("f'(x)"));
    QCOMPARE(MathFormula::fromTeX("E[X]").list.size(), size_t(4));
    // Classes: + is a Bin, = a Rel, \sum an Op with limits.
    const MathFormula f = MathFormula::fromTeX("a+b=\\sum");
    QCOMPARE(f.list.size(), size_t(5));
    QCOMPARE(f.list[1].mathClass, MathClass::Bin);
    QCOMPARE(f.list[3].mathClass, MathClass::Rel);
    QCOMPARE(f.list[4].mathClass, MathClass::Op);
    QVERIFY(f.list[4].limits);
}

void TestMath::editing()
{
    MathFormula f;
    MathEditor e(f, MathPlace{});
    e.insertSymbol(*MathSymbols::forKey('x'));
    e.addScript(true);
    e.insertSymbol(*MathSymbols::forKey('2'));
    QVERIFY(e.moveRight());                  // out of the superscript
    e.insertSymbol(*MathSymbols::forKey('+'));
    e.insertRadical();
    e.insertSymbol(*MathSymbols::forKey('y'));
    QCOMPARE(f.toTeX(), QString("x^{2}+\\sqrt{y}"));
    // Up from the radicand: the degree.
    QVERIFY(e.moveUp());
    e.insertSymbol(*MathSymbols::forKey('3'));
    QCOMPARE(f.toTeX(), QString("x^{2}+\\sqrt[3]{y}"));
    e.moveToEnd();
    e.insertFraction();
    e.insertSymbol(*MathSymbols::forKey('a'));
    QVERIFY(e.moveDown());
    e.insertSymbol(*MathSymbols::forKey('b'));
    QCOMPARE(f.toTeX(), QString("x^{2}+\\sqrt[3]{y}\\frac{a}{b}"));
    // Left steps back through every place, to the start.
    int steps = 0;
    while (e.moveLeft())
        ++steps;
    QCOMPARE(e.place(), MathPlace({}, 0));
    QVERIFY(steps > 10);
    // Tab: to the first empty slot after the insertion point.
    MathFormula g = MathFormula::fromTeX("\\frac{}{}");
    MathEditor tab(g, MathPlace{});
    QVERIFY(tab.nextSlot());
    QCOMPARE(tab.place().path.back().second, MathSlot::Numerator);
    QVERIFY(tab.nextSlot());
    QCOMPARE(tab.place().path.back().second, MathSlot::Denominator);
}

void TestMath::deleting()
{
    MathFormula f = MathFormula::fromTeX("a+\\sqrt{}");
    MathEditor e(f, MathPlace{{}, 3});
    QVERIFY(e.deleteBackward());             // the empty root goes
    QCOMPARE(f.toTeX(), QString("a+"));
    f = MathFormula::fromTeX("\\sqrt{x}");
    MathEditor e2(f, MathPlace{{}, 1});
    QVERIFY(e2.deleteBackward());            // into the root, not deleting it
    QCOMPARE(f.toTeX(), QString("\\sqrt{x}"));
    QCOMPARE(e2.place().index, 1);
    QVERIFY(e2.deleteBackward());
    QVERIFY(e2.deleteBackward());            // at the empty radicand's start: the root goes
    QCOMPARE(f.toTeX(), QString(""));
    QVERIFY(!e2.deleteBackward());
    // Backspace in an empty superscript takes it away.
    f = MathFormula::fromTeX("x^{}");
    MathEditor e3(f, MathPlace{{{0, MathSlot::Sup}}, 0});
    QVERIFY(e3.deleteBackward());
    QCOMPARE(f.toTeX(), QString("x"));
}

void TestMath::mathTable()
{
    const auto font = MathFont::forTextFamily("Latin Modern Roman");
    QVERIFY(font->isValid());
    QCOMPARE(font->unitsPerEm(), 1000);
    // Latin Modern Math's own numbers (as fontTools reads them).
    QCOMPARE(font->constants().axisHeight, 250);
    QCOMPARE(font->constants().fractionRuleThickness, 40);
    QCOMPARE(font->constants().radicalDegreeBottomRaisePercent, 60);
    QCOMPARE(font->constants().displayOperatorMinHeight, 1300);
    QCOMPARE(font->constants().scriptPercentScaleDown, 70);
    const quint32 root = font->glyph(0x221A);
    QVERIFY(root != 0);
    QCOMPARE(font->verticalVariants(root).size(), 5);
    QCOMPARE(font->verticalVariants(root)[1].advance, 1201);
    QCOMPARE(font->verticalAssembly(root).size(), 3);
    QVERIFY(font->verticalAssembly(root)[1].extender);
    QVERIFY(font->glyph(MathLayout::mathCharacter('x')) != font->glyph('x'));    // italic
    QVERIFY(MathFont::forTextFamily("TeX Gyre Termes")->isValid());
    QVERIFY(MathFont::forTextFamily("TeX Gyre Pagella")->isValid());
}

void TestMath::layout()
{
    const auto font = MathFont::forTextFamily("Latin Modern Roman");
    const MathBox x = MathLayout::layOut(MathFormula::fromTeX("x"), font, 10 * pt);
    QVERIFY(x.width > 4 * pt && x.width < 7 * pt);
    // A root is taller than what is under it, and its degree makes it wider.
    const MathBox root = MathLayout::layOut(MathFormula::fromTeX("\\sqrt{x}"), font, 10 * pt);
    QVERIFY(root.height > x.height + pt);
    const MathBox cube = MathLayout::layOut(MathFormula::fromTeX("\\sqrt[3]{x}"), font, 10 * pt);
    QVERIFY(cube.width >= root.width);
    QCOMPARE(root.rules.size(), 1);
    // A very tall radicand: the sign is built from pieces.
    const MathBox tall = MathLayout::layOut(
        MathFormula::fromTeX("\\sqrt{\\frac{\\frac{\\frac{a}{b}}{c}}{\\frac{\\frac{d}{e}}{f}}}", true), font, 10 * pt);
    QVERIFY(tall.glyphs.size() > 6 + 3);
    // Display style sets fractions larger, and a \sum larger with its limits above and below.
    const MathBox text = MathLayout::layOut(MathFormula::fromTeX("\\frac{1}{2}"), font, 10 * pt);
    const MathBox display = MathLayout::layOut(MathFormula::fromTeX("\\frac{1}{2}", true), font, 10 * pt);
    QVERIFY(display.height > text.height);
    const MathBox sum = MathLayout::layOut(MathFormula::fromTeX("\\sum_{i}^{n}", true), font, 10 * pt);
    const MathBox inlineSum = MathLayout::layOut(MathFormula::fromTeX("\\sum_{i}^{n}"), font, 10 * pt);
    QVERIFY(sum.height > inlineSum.height);
    QVERIFY(sum.width < inlineSum.width + pt);
    // Spaces from TeX's table: a+b is wider than ab by two medium spaces (4mu each).
    const MathBox ab = MathLayout::layOut(MathFormula::fromTeX("ab"), font, 10 * pt);
    const MathBox aplusb = MathLayout::layOut(MathFormula::fromTeX("a+b"), font, 10 * pt);
    const MathBox plus = MathLayout::layOut(MathFormula::fromTeX("+"), font, 10 * pt);
    QVERIFY(qAbs(aplusb.width - ab.width - plus.width - 2 * (10 * pt / 18) * 4) < 4);
    // An empty slot shows a box; the root's empty degree is a slot that takes no room.
    QCOMPARE(root.placeholders.size(), 1);
    QVERIFY(root.placeholders[0].optional);
    const MathBox empty = MathLayout::layOut(MathFormula::fromTeX("\\sqrt{}"), font, 10 * pt);
    QCOMPARE(empty.placeholders.size(), 2);
    // Every place has an insertion point.
    QCOMPARE(qsizetype(MathEditor::allPlaces(MathFormula::fromTeX("\\sqrt[3]{x}+\\frac{a}{b}").list).size()),
             MathLayout::layOut(MathFormula::fromTeX("\\sqrt[3]{x}+\\frac{a}{b}"), font, 10 * pt).carets.size());
}

void TestMath::savedInFile()
{
    // A formula is its character's setting, kept as LaTeX in the .tx file.
    TXFile file;
    file.text = QString("Area ") + QChar(0xE007) + "\n" + QChar(0xE007);
    file.styles.resize(file.text.size());
    CharacterOverrides inLine, display;
    inLine.math = std::make_shared<const MathFormula>(MathFormula::fromTeX("\\pi r^{2}"));
    display.math = std::make_shared<const MathFormula>(MathFormula::fromTeX("\\sum_{k}^{}", true));
    file.styles[5] = inLine;
    file.styles[7] = display;
    const QByteArray bytes = file.toBytes();
    QVERIFY(bytes.contains("\"tex\": \"\\\\pi r^{2}\""));
    const std::optional<TXFile> read = TXFile::fromBytes(bytes);
    QVERIFY(read);
    QVERIFY(read->styles[5] && read->styles[5]->math);
    QCOMPARE(*read->styles[5]->math, *inLine.math);
    QVERIFY(read->styles[7]->math->display);
    QCOMPARE(*read, file);
}

void TestMath::matrices()
{
    // LaTeX's matrices read and write back the same.
    for (const char *tex : {"\\begin{pmatrix}a&b\\\\c&d\\end{pmatrix}",
                            "\\left[\\begin{array}{cc|c}1&2&3\\\\4&5&6\\end{array}\\right]",
                            "A=\\begin{bmatrix}\\cos\\theta&-\\sin\\theta\\\\\\sin\\theta&\\cos\\theta\\end{bmatrix}"}) {
        const MathFormula f = MathFormula::fromTeX(tex);
        QCOMPARE(f.toTeX(), QString(tex));
        QCOMPARE(MathFormula::fromTeX(f.toTeX()), f);
    }
    const MathFormula aug = MathFormula::fromTeX("\\left[\\begin{array}{cc|c}1&2&3\\\\4&5&6\\end{array}\\right]");
    const MathAtom &m = aug.list[0].body[0];
    QCOMPARE(m.kind, MathAtom::Kind::Matrix);
    QCOMPARE(m.columns, 3);
    QCOMPARE(m.rows(), 2);
    // Short rows are filled out; a \\ before \end makes no row.
    const MathFormula ragged = MathFormula::fromTeX("\\begin{matrix}a&b\\\\c\\\\\\end{matrix}");
    QCOMPARE(ragged.toTeX(), QString("\\begin{matrix}a&b\\\\c&\\end{matrix}"));

    // Typing one: & and \\ make cells, columns and rows; ↓ goes down a column.
    MathFormula f;
    MathEditor e(f, MathPlace{});
    e.insertMatrix("bmatrix", 1, 1);
    e.insertSymbol(*MathSymbols::forKey('a'));
    QVERIFY(e.nextCell());                   // a second column
    e.insertSymbol(*MathSymbols::forKey('b'));
    QVERIFY(e.newRow());
    e.insertSymbol(*MathSymbols::forKey('c'));
    QVERIFY(e.nextCell());
    e.insertSymbol(*MathSymbols::forKey('d'));
    QCOMPARE(f.toTeX(), QString("\\begin{bmatrix}a&b\\\\c&d\\end{bmatrix}"));
    QVERIFY(e.moveUp());
    QCOMPARE(e.place().path.back().second, cellSlot(1));
    QVERIFY(!e.moveUp());
    // In a new 2 by 2 matrix, \\ goes to the empty second row rather than add a third.
    MathFormula n;
    MathEditor e4(n, MathPlace{});
    e4.insertMatrix("pmatrix", 2, 2);
    e4.insertSymbol(*MathSymbols::forKey('a'));
    QVERIFY(e4.newRow());
    QCOMPARE(n.list[0].rows(), 2);
    QCOMPARE(e4.place(), MathPlace({{0, cellSlot(2)}}, 0));
    // Backspace at the start of an empty last row takes it away.
    MathFormula g = MathFormula::fromTeX("\\begin{pmatrix}a&b\\\\&\\end{pmatrix}");
    MathEditor e2(g, MathPlace{{{0, cellSlot(2)}}, 0});
    QVERIFY(e2.deleteBackward());
    QCOMPARE(g.toTeX(), QString("\\begin{pmatrix}a&b\\end{pmatrix}"));
    QCOMPARE(e2.place(), MathPlace({{0, cellSlot(1)}}, 1));
    // Outside a matrix, & does nothing.
    MathFormula h = MathFormula::fromTeX("x");
    MathEditor e3(h, MathPlace{{}, 1});
    QVERIFY(!e3.nextCell());

    // Set: two rows are taller than one; the augmented matrix has its rule, as tall
    // as the rows; the brackets grow to cover them.
    const auto font = MathFont::forTextFamily("Latin Modern Roman");
    const MathBox one = MathLayout::layOut(MathFormula::fromTeX("\\begin{matrix}a\\end{matrix}"), font, 10 * pt);
    const MathBox two = MathLayout::layOut(MathFormula::fromTeX("\\begin{matrix}a\\\\b\\end{matrix}"), font, 10 * pt);
    QVERIFY(two.height + two.depth >= one.height + one.depth + 11 * pt);
    const MathBox box = MathLayout::layOut(aug, font, 10 * pt);
    QCOMPARE(box.rules.size(), 1);
    QVERIFY(box.rules[0].height >= 2 * 12 * pt - pt / 10);
    QVERIFY(box.height + box.depth > box.rules[0].height);
    QCOMPARE(box.placeholders.size(), 0);
}

QTEST_MAIN(TestMath)
#include "test_math.moc"
