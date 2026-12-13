// Tests of LineBuilder: spaces, the space factor, breaking paragraphs into lines,
// indents, alignment, hyphenation and hanging punctuation. Ported from SelfTest.swift,
// with TeX Gyre Termes (a Times look-alike) where the Swift TX used Times.

#include "engine/TeXArithmetic.h"
#include "layout/Fonts.h"
#include "layout/LineBuilder.h"

#include <QTest>

#include <memory>

class TestLineBuilder : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { Fonts::registerBuiltIn(); }
    void spaces();
    void breaking();
    void indents();
    void overfull();
    void itemRanges();
    void alignment();
    void forcedBreaks();
    void hyphenation();
    void hangingPunctuation();
    void collisionGuardAcrossFonts();
    void kerningAcrossFonts();
};

static const Scaled pt = kSpPerPoint;
static const QString termes = "TeX Gyre Termes";

// Each line's words, joined by "|", spaces left out.
static QStringList words(const QList<BuiltLine> &lines)
{
    QStringList result;
    for (const BuiltLine &line : lines) {
        QStringList parts;
        for (const LineItem &item : line.items)
            if (item.kind == LineItem::Kind::Word)
                parts.append(item.text);
        result.append(parts.join('|'));
    }
    return result;
}

// Where a line's first item starts and its last item with any width ends.
struct Ends {
    Scaled left = 0, right = 0;
};
static Ends wordEnds(const BuiltLine &line)
{
    Ends e;
    if (line.items.isEmpty())
        return e;
    e.left = line.items.first().x;
    for (qsizetype k = line.items.size() - 1; k >= 0; --k) {
        if (line.items[k].width > 0 || line.items[k].kind == LineItem::Kind::Word) {
            e.right = line.items[k].x + line.items[k].width;
            break;
        }
    }
    return e;
}

static LineBuilder::BreakOptions with(Indents indents)
{
    LineBuilder::BreakOptions options;
    options.indents = indents;
    return options;
}

static LineBuilder::BreakOptions aligned(Alignment alignment)
{
    LineBuilder::BreakOptions options;
    options.alignment = alignment;
    return options;
}

void TestLineBuilder::spaces()
{
    FontSpec frenchSpec;
    frenchSpec.family = termes;
    frenchSpec.frenchSpacing = true;
    const BuiltLine french = LineBuilder(frenchSpec).build("a b. C");
    QCOMPARE(french.items.size(), 5);
    QCOMPARE(french.items[3].width, 218430);          // French spacing: .3333em after a sentence

    const LineBuilder builder(FontSpec{});
    const BuiltLine tied = builder.build("Mr. Jones");
    QCOMPARE(tied.items.size(), 3);
    QCOMPARE(tied.items[1].width, 218430);            // a tie after Mr. is an ordinary space
    const BuiltLine controlSpaced = builder.build("Mr. Jones");
    QCOMPARE(controlSpaced.items[1].kind, LineItem::Kind::ControlSpace);
    QCOMPARE(controlSpaced.items[1].width, 218430);

    const BuiltLine line = builder.build("a b. C");
    QCOMPARE(line.items.size(), 5);
    const Scaled wA = builder.width("a"), wB = builder.width("b.");
    QCOMPARE(line.items[1].x, wA);
    QCOMPARE(line.items[1].width, 218430);            // .3333em
    QCOMPARE(line.items[2].x, wA + 218430);
    QCOMPARE(line.items[3].width, 327680);            // .5em after a sentence
    QCOMPARE(line.items[4].x, wA + 218430 + wB + 327680);
    QCOMPARE(line.width, line.items[4].x + builder.width("C"));

    // Justified: the font's glue, wider and stretchier after a sentence.
    const QList<LineItem> items = builder.items("Aaa. Bbb ccc", true);
    QCOMPARE(items[1].width, builder.interwordSpace() + builder.extraSpace());
    QCOMPARE(items[3].width, builder.interwordSpace());
    QCOMPARE(items[1].stretch, TeXArithmetic::xnOverD(builder.interwordStretch(), 3000, 1000));
}

void TestLineBuilder::breaking()
{
    const LineBuilder builder(FontSpec{});
    const Scaled aaaBbb = builder.width("aaa") + 218430 + builder.width("bbb");
    QCOMPARE(words(builder.breakLines("aaa bbb", aaaBbb)), QStringList{"aaa|bbb"});
    const QList<BuiltLine> straddle = builder.breakLines("aaa bbb", aaaBbb - 1);
    QCOMPARE(words(straddle), (QStringList{"aaa", "bbb"}));
    QCOMPARE(straddle[1].items.first().x, 0);         // without the space
    QCOMPARE(words(builder.breakLines("aaa bbb", aaaBbb - 1)), QStringList{"aaa|bbb"});   // no break at a tie
    QCOMPARE(words(builder.breakLines("aaa bbb", aaaBbb - 1)), (QStringList{"aaa", "bbb"}));

    const Scaled wellKnown = builder.width("known") + pt;
    QCOMPARE(words(builder.breakLines("well-known", wellKnown)), (QStringList{"well-", "known"}));

    const QList<BuiltLine> spaced = builder.breakLines("aaa ", 100 * pt);
    QCOMPARE(spaced.size(), 1);
    QCOMPARE(spaced[0].width, builder.width("aaa") + 218430);       // a space typed at the end shows
    QCOMPARE(builder.breakLines("", 100 * pt).size(), 1);

    const QString paragraph = QString("The quick brown fox jumps over the lazy dog. ").repeated(12);
    const QList<BuiltLine> broken = builder.breakLines(paragraph, 200 * pt);
    QVERIFY(broken.size() > 5);
    for (const BuiltLine &line : broken)
        QVERIFY(line.width <= 200 * pt + 327680);
    QCOMPARE(words(broken).join('|'), words({builder.build(paragraph)})[0]);
}

void TestLineBuilder::indents()
{
    const LineBuilder builder(FontSpec{});
    const Scaled aaaBbb = builder.width("aaa") + 218430 + builder.width("bbb");
    Indents leftFirst;
    leftFirst.left = 5 * pt;
    leftFirst.firstLine = 20 * pt;
    const QList<BuiltLine> indented = builder.breakLines("aaa bbb", 100 * pt, with(leftFirst));
    QCOMPARE(indented.size(), 1);
    QCOMPARE(indented[0].items[1].x, 25 * pt);        // items[0] is the indent's box

    Indents right;
    right.right = 1;
    QCOMPARE(words(builder.breakLines("aaa bbb", aaaBbb, with(right))), (QStringList{"aaa", "bbb"}));
    Indents first;
    first.firstLine = 1;
    QCOMPARE(words(builder.breakLines("aaa bbb", aaaBbb, with(first))), (QStringList{"aaa", "bbb"}));

    Indents hanging;
    hanging.hanging = 10 * pt;
    const QList<BuiltLine> hung = builder.breakLines("aaa bbb", aaaBbb - 1, with(hanging));
    QCOMPARE(hung.size(), 2);
    QCOMPARE(hung[0].items.first().x, 0);
    QCOMPARE(hung[1].items.first().x, 10 * pt);

    Indents emptyIndent;
    emptyIndent.firstLine = 20 * pt;
    QCOMPARE(builder.breakLines("", 100 * pt, with(emptyIndent))[0].width, 20 * pt);

    const LineBuilder::Widest joined = builder.widestUnbreakable("ab Mr. Jones well-known\nxyz q");
    QCOMPARE(joined.any, builder.width("Mr.") + 218430 + builder.width("Jones"));
    QCOMPARE(joined.first, std::max(builder.width("ab"), builder.width("xyz")));

    Indents warn;
    warn.left = 10 * pt;
    warn.right = 10 * pt;
    warn.firstLine = 5 * pt;
    warn.hanging = 30 * pt;
    const Indents::TooNarrow t = warn.tooNarrow(50 * pt, 25 * pt, 28 * pt);
    QVERIFY(!t.sides && t.firstLine && t.hanging);
}

void TestLineBuilder::overfull()
{
    const LineBuilder builder(FontSpec{});
    const Scaled aaaBbb = builder.width("aaa") + 218430 + builder.width("bbb");
    for (const BuiltLine &line : builder.breakLines("aaa bbb", aaaBbb - 1))
        QVERIFY(!line.isOverfull());
    Indents wide;
    wide.hanging = 35 * pt;
    bool anyOverfull = false;
    for (const BuiltLine &line : builder.breakLines("aaa bbb ccc ddd", 40 * pt, with(wide)))
        anyOverfull = anyOverfull || line.isOverfull();
    QVERIFY(anyOverfull);
    const QList<BuiltLine> tooWide = builder.breakLines("aaa", builder.width("aaa") - 2 * pt);
    QCOMPARE(tooWide[0].overfullBy, 2 * pt);
    QVERIFY(tooWide[0].isOverfull());
    const QList<BuiltLine> barely = builder.breakLines("aaa", builder.width("aaa") - 6554);
    QCOMPARE(barely[0].overfullBy, 6554);
    QVERIFY(!barely[0].isOverfull());                 // overfull by just \hfuzz isn't
}

void TestLineBuilder::itemRanges()
{
    const LineBuilder builder(FontSpec{});
    QList<QList<int>> ranges;
    for (const LineItem &item : builder.items("ab cd-ef"))
        ranges.append({item.start, item.length});
    QCOMPARE(ranges, (QList<QList<int>>{{0, 2}, {2, 1}, {3, 3}, {6, 0}, {6, 2}}));
}

void TestLineBuilder::alignment()
{
    const LineBuilder builder(FontSpec{});
    const QString text = "The quick brown fox jumps over the lazy dog. Pack my box with five dozen liquor jugs. "
                         "How vexingly quick daft zebras jump!";
    const Scaled measure = 150 * pt;
    const QList<BuiltLine> justified = builder.breakLines(text, measure, aligned(Alignment::Justified));
    QVERIFY(justified.size() >= 3);
    bool someFit = false;
    for (qsizetype i = 0; i + 1 < justified.size(); ++i) {
        const BuiltLine &line = justified[i];
        if (line.isOverfull())
            continue;
        someFit = true;
        QVERIFY(qAbs(wordEnds(line).right - measure) <= 1);
        QCOMPARE(wordEnds(line).left, 0);
    }
    QVERIFY(someFit);
    QVERIFY(wordEnds(justified.last()).right < measure);

    const QList<BuiltLine> raggedLeft = builder.breakLines(text, measure, aligned(Alignment::RaggedLeft));
    for (const BuiltLine &line : raggedLeft)
        QVERIFY(line.isOverfull() || wordEnds(line).right == measure);
    QCOMPARE(words(raggedLeft), words(builder.breakLines(text, measure)));

    const QList<BuiltLine> equal = builder.breakLines(text, measure, aligned(Alignment::CenteredEqual));
    QVERIFY(equal.size() >= 3);
    QCOMPARE(words(equal).join('|'), words({builder.build(text)})[0]);
}

void TestLineBuilder::forcedBreaks()
{
    const LineBuilder builder(FontSpec{});
    // C++ trap: `QString nl(QChar(x));` can be read as declaring a function (the "most
    // vexing parse"); braces always mean "make an object".
    const QString nl{QChar(LineBuilder::newline)}, lb{QChar(LineBuilder::lineBreak)};
    const QList<BuiltLine> shortLine = builder.breakLines("a b c" + nl + "d", 200 * pt, aligned(Alignment::Justified));
    QCOMPARE(shortLine.size(), 2);
    QVERIFY(shortLine[0].width < 50 * pt);            // a line ended by \\ isn't stretched
    const QList<BuiltLine> stretched = builder.breakLines("a b c" + lb + "d", 200 * pt, aligned(Alignment::Justified));
    QCOMPARE(stretched.size(), 2);
    QCOMPARE(stretched[0].width, 200 * pt);           // \linebreak stretches it to the margin
}

void TestLineBuilder::hyphenation()
{
    const LineBuilder builder(FontSpec{});
    auto hyphenCount = [&](const QString &text) {
        QList<int> counts;
        for (const LineItem &item : builder.items(text, true))
            counts.append(int(item.hyphens.size()));
        return counts;
    };
    QCOMPARE(hyphenCount("hyphenation is")[0], 0);    // never a paragraph's first word
    QCOMPARE(hyphenCount("a hyphenation")[2], 2);
    QCOMPARE(hyphenCount("a (hyphenation),")[2], 2);
    for (int count : hyphenCount("a hyphenation-free"))
        QCOMPARE(count, 0);                           // a word with a hyphen in it isn't

    const QString text = "The typesetting algorithm considers hyphenation and concatenation together.";
    const QList<BuiltLine> lines = builder.breakLines(text, 60 * pt, aligned(Alignment::Justified));
    bool sawHyphen = false;
    int covered = 0;
    for (const BuiltLine &line : lines) {
        for (const LineItem &item : line.items)
            if (item.kind == LineItem::Kind::Word && item.text.endsWith('-') && item.length == item.text.size() - 1)
                sawHyphen = true;
        covered = std::max(covered, line.end);
    }
    QVERIFY(sawHyphen);
    QCOMPARE(covered, int(text.size()));
}

void TestLineBuilder::hangingPunctuation()
{
    FontSpec spec;
    spec.hangingPunctuation = true;
    const LineBuilder hanger(spec);
    QCOMPARE(hanger.hangRight(U'.'), hanger.width("."));
    QCOMPARE(hanger.hangRight(U'a'), 0);

    const QString text = "Now we are engaged in a great civil war, testing whether that nation, or any nation so "
                         "conceived and so dedicated, can long endure. “Quoted words,” he said, "
                         "“and more of them, as many as it takes.”";
    const Scaled measure = 150 * pt;
    int hangsRight = 0;
    const QList<BuiltLine> lines = hanger.breakLines(text, measure, aligned(Alignment::Justified));
    for (qsizetype i = 0; i + 1 < lines.size(); ++i) {
        const BuiltLine &line = lines[i];
        if (line.isOverfull())
            continue;
        const LineItem &first = line.items.first();
        const LineItem *last = nullptr;
        for (qsizetype k = line.items.size() - 1; k >= 0 && !last; --k)
            if (line.items[k].width > 0)
                last = &line.items[k];
        if (first.kind != LineItem::Kind::Word || !last || last->kind != LineItem::Kind::Word)
            continue;
        const Scaled left = hanger.hangLeft(first.text.front().unicode());
        const Scaled right = hanger.hangRight(last->text.back().unicode());
        if (right > 0)
            ++hangsRight;
        QVERIFY(qAbs(first.x + left) <= 2);
        QVERIFY(qAbs(last->x + last->width - right - measure) <= 2);
    }
    QVERIFY(hangsRight > 0);
}

// An italic f between roman parentheses: three words in two fonts, each guarded inside
// itself. Italic f's tail sweeps left under the opening parenthesis, so the guard puts
// a kern between them; its hook clears the closing one.
void TestLineBuilder::collisionGuardAcrossFonts()
{
    const LineBuilder roman(FontSpec{});
    FontSpec italicSpec;
    italicSpec.italic = true;
    // C++ idiom: std::make_shared makes an object and the shared pointer that owns it
    // in one step (LineBuilderPtr, in LineBuilder.h).
    const LineBuilderPtr italic = std::make_shared<LineBuilder>(italicSpec);

    const QList<LineItem> items = roman.items("(f)", false, {nullptr, italic, nullptr}, false);
    QStringList kinds;
    for (const LineItem &item : items)
        kinds << (item.kind == LineItem::Kind::Word ? item.text : QString("kern %1").arg(double(item.width) / 65536, 0, 'f', 3));
    qInfo("%s", qPrintable(kinds.join(" | ")));
    QCOMPARE(items.size(), 4);
    QCOMPARE(items[0].text, QString("("));
    QCOMPARE(items[1].kind, LineItem::Kind::HBox);
    QVERIFY(items[1].width > 0);
    QCOMPARE(items[2].text, QString("f"));
    QCOMPARE(items[3].text, QString(")"));

    // The same in one font: no kern item (the shaper guards inside the word).
    QCOMPARE(roman.items("(f)", false, {}, false).size(), 1);
    // A \kern of the author's own turns the guard off for those letters.
    FontSpec kerned = italicSpec;
    kerned.kern = -6554;
    const LineBuilderPtr tight = std::make_shared<LineBuilder>(kerned);
    for (const LineItem &item : roman.items("f)", false, {tight, nullptr}, false))
        QVERIFY(item.kind != LineItem::Kind::HBox || item.width == kerned.kern);
}

// TX's kerning where the font changes: the kern closes the gap too, but only when both
// sides have kerning on.
void TestLineBuilder::kerningAcrossFonts()
{
    FontSpec romanSpec, italicSpec;
    italicSpec.italic = true;
    romanSpec.kerning = italicSpec.kerning = 100;
    const LineBuilderPtr roman = std::make_shared<LineBuilder>(romanSpec);
    const LineBuilderPtr italic = std::make_shared<LineBuilder>(italicSpec);
    const LineBuilder plain(FontSpec{});

    // An italic f before a roman parenthesis, both kerned: closer than without kerning.
    const QList<LineItem> kerned = plain.items("f)", false, {italic, roman}, false);
    QCOMPARE(kerned.size(), 3);
    QCOMPARE(kerned[1].kind, LineItem::Kind::HBox);
    QVERIFY(kerned[1].width < 0);
    // Only the f kerned: the parenthesis's side decides nothing, so no kern at all.
    QCOMPARE(plain.items("f)", false, {italic, nullptr}, false).size(), 2);
}

QTEST_MAIN(TestLineBuilder)
#include "test_linebuilder.moc"
