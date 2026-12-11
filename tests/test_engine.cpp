// Tests of the engine: units, TeX's arithmetic, the space factor, hyphenation and
// line breaking. The numbers are TeX's own (from SelfTest.swift in the Swift TX).
//
// Qt Test idiom: each private slot of the class is one test; QCOMPARE(actual, expected)
// and QVERIFY(condition) report a failure and end that test.

#include "engine/Hyphenator.h"
#include "engine/TeXArithmetic.h"
#include "engine/Units.h"
#include "engine/tx_linebreak.h"

#include <QTemporaryDir>
#include <QTest>

#include <vector>

class TestEngine : public QObject
{
    Q_OBJECT

private slots:
    void units();
    void parsing();
    void arithmetic();
    void spaceFactor();
    void badness();
    void lineBreaking();
    void hyphenation();
    void userExceptions();
};

static const Scaled pt = kSpPerPoint;

void TestEngine::units()
{
    QCOMPARE(Length::toSp(1, Unit::pt), pt);
    QCOMPARE(Length::toSp(1, Unit::pc), 12 * pt);
    // TeX's own values, which TeX truncates where TX rounds: so within 1sp, as in the Swift TX.
    auto near = [](Scaled a, Scaled b) { return qAbs(a - b) <= 1; };
    QVERIFY(near(Length::toSp(1, Unit::in), 4736286));     // 72.27pt
    QVERIFY(near(Length::toSp(1, Unit::cm), 1864679));
    QVERIFY(near(Length::toSp(1, Unit::mm), 186468));
    QVERIFY(near(Length::toSp(1, Unit::dd), 70124));
    QVERIFY(near(Length::toSp(1, Unit::cc), 841489));
    QVERIFY(qAbs(Length::toSp(72, Unit::bp) - Length::toSp(72.27, Unit::pt)) <= 1);
    QCOMPARE(Length::format(Length::toSp(25.4, Unit::mm), Unit::mm), QString("25.4"));
    QCOMPARE(Length::format(Length::toSp(1, Unit::in), Unit::in), QString("1"));
}

void TestEngine::parsing()
{
    QCOMPARE(Length::parse("1in", Unit::mm), Length::toSp(1, Unit::in));
    QCOMPARE(Length::parse(" 25 mm ", Unit::pt), Length::toSp(25, Unit::mm));
    QCOMPARE(Length::parse("2,5cm", Unit::pt), Length::toSp(2.5, Unit::cm));
    QCOMPARE(Length::parse("12", Unit::pc), 12 * 12 * pt);
    QCOMPARE(Length::parse("1em", Unit::pt), 10 * pt);
    QCOMPARE(Length::parse("1EN", Unit::pt), 5 * pt);
    QVERIFY(!Length::parse("abc", Unit::pt));
    QVERIFY(!Length::parse("3 furlongs", Unit::pt));
    QVERIFY(!Length::parse("-1in", Unit::pt));
    QVERIFY(!Length::parse("", Unit::pt));
    QCOMPARE(Length::parseSigned("-1in", Unit::pt), -Length::toSp(1, Unit::in));
}

void TestEngine::arithmetic()
{
    QCOMPARE(TeXArithmetic::roundDecimals({3, 3, 3, 3}), 21843);
    QCOMPARE(TeXArithmetic::em({3, 3, 3, 3}, 10 * pt), 218430);
    QCOMPARE(TeXArithmetic::em({5}, 10 * pt), 327680);
    QCOMPARE(TeXArithmetic::xnOverD(-7, 1, 2), -3);        // truncates toward zero
}

void TestEngine::spaceFactor()
{
    // C++ idiom: a lambda stored in a local variable, used as a small helper function.
    auto factor = [](const QString &text, bool french = false) {
        int f = 1000;
        for (QChar ch : text)
            f = SpaceFactor::after(ch.unicode(), f, french);
        return f;
    };
    QCOMPARE(factor("Mr."), 3000);
    QCOMPARE(factor("U.S."), 1000);
    QCOMPARE(factor("end.)"), 3000);
    QCOMPARE(factor("word,"), 1250);
    QCOMPARE(factor("A"), 999);
    QCOMPARE(factor("Mr.", true), 1000);
}

void TestEngine::badness()
{
    QCOMPARE(tx_badness(100, 100), 100);
    QCOMPARE(tx_badness(0, 0), 0);
    QCOMPARE(tx_badness(1, 0), 10000);
}

// A paragraph of equal "words" (boxes) w wide with spaces s wide, ragged right, as the
// Swift TX's tests with "aaa bbb".
static std::vector<tx_node> paragraph(int words, tx_scaled w, tx_scaled s)
{
    std::vector<tx_node> nodes;           // std::vector: a C array that grows by itself
    for (int i = 0; i < words; ++i) {
        if (i > 0) {
            tx_node glue{};               // {}: every field zero, as memset in C
            glue.type = TX_NODE_GLUE;
            glue.glue.width = s;
            nodes.push_back(glue);
        }
        tx_node box{};
        box.type = TX_NODE_BOX;
        box.width = w;
        nodes.push_back(box);
    }
    return nodes;
}

static int breakInto(const std::vector<tx_node> &nodes, tx_scaled hsize, std::vector<tx_line> &lines)
{
    tx_params params;
    tx_plain_params(&params, hsize, 10 * pt, 1);
    lines.resize(64);
    const int n = tx_line_break(nodes.data(), int32_t(nodes.size()), &params, lines.data(), int32_t(lines.size()));
    lines.resize(n < 0 ? 0 : n);
    return n;
}

void TestEngine::lineBreaking()
{
    const tx_scaled w = 20 * pt, s = 218430;
    std::vector<tx_line> lines;

    // Two words that just fit stay on one line.
    QCOMPARE(breakInto(paragraph(2, w, s), 2 * w + s, lines), 1);
    QCOMPARE(lines[0].start, 0);
    QCOMPARE(lines[0].end, 3);

    // One sp less, and the second word goes to the next line, without the space.
    QCOMPARE(breakInto(paragraph(2, w, s), 2 * w + s - 1, lines), 2);
    QCOMPARE(lines[0].end, 1);            // the break is the glue (node 1)
    QCOMPARE(lines[1].start, 2);          // the next line starts with the second word

    // Ten words, five to a line.
    QCOMPARE(breakInto(paragraph(10, w, s), 5 * w + 4 * s, lines), 2);
    QCOMPARE(lines[1].start, 10);
}

void TestEngine::hyphenation()
{
    Hyphenator &hyph = Hyphenator::shared();
    QVERIFY(hyph.hasPatterns());
    auto spelled = [&hyph](const QString &word) { return Hyphenator::spelled(word, hyph.hyphens(word)); };
    // As TeX's \showhyphens shows them.
    QCOMPARE(spelled("hyphenation"), QString("hy-phen-ation"));
    QCOMPARE(spelled("concatenation"), QString("con-cate-na-tion"));
    QCOMPARE(spelled("Mergenthaler"), QString("Mer-gen-thaler"));
    QCOMPARE(spelled("supercalifragilisticexpialidocious"),
             QString("su-per-cal-ifrag-ilis-tic-ex-pi-ali-do-cious"));
    // Knuth's exceptions.
    QCOMPARE(spelled("table"), QString("ta-ble"));
    QCOMPARE(spelled("Table"), QString("Ta-ble"));
    QCOMPARE(spelled("present"), QString("present"));
    QVERIFY(hyph.hyphens("four").isEmpty());
}

void TestEngine::userExceptions()
{
    QTemporaryDir dir;                    // deleted, with everything in it, at the end of this test
    const QString file = dir.filePath("exceptions.txt");
    Hyphenator mine(Hyphenator::bundledSource(), file);
    mine.setException("Table", QList<int>{});
    mine.setException("hyphenation", QList<int>{2, 6, 7});

    Hyphenator reread(Hyphenator::bundledSource(), file);
    QVERIFY(reread.hyphens("table").isEmpty());
    QCOMPARE(reread.hyphens("hyphenation"), (QList<int>{2, 6, 7}));

    reread.setException("table", std::nullopt);       // back to Knuth's ta-ble
    QCOMPARE(reread.hyphens("table"), (QList<int>{2}));
}

QTEST_GUILESS_MAIN(TestEngine)     // a main() that runs the tests with no window system
#include "test_engine.moc"         // the code moc made for the Q_OBJECT class in this .cpp file
