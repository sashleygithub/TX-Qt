// Tests of font measuring (FontShaper) with the fonts built into TX. The widths must
// be the same on every system, so some are checked against the fonts' own numbers.

#include "layout/FontShaper.h"
#include "layout/Fonts.h"

#include <QTest>

class TestFonts : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void builtInFonts();
    void exactWidths();
    void kerningAndLigatures();
    void monospaced();
    void heightDepthAndOffsets();
};

static const Scaled pt = kSpPerPoint;

void TestFonts::initTestCase()
{
    const QStringList families = Fonts::registerBuiltIn();
    QVERIFY2(families.contains("TeX Gyre Termes"), qPrintable(families.join(", ")));
}

void TestFonts::builtInFonts()
{
    for (const char *family : {"TeX Gyre Termes", "TeX Gyre Pagella", "TeX Gyre Heros",
                               "TeX Gyre Cursor", "Latin Modern Roman"}) {
        FontShaper font(family, 10 * pt);
        QVERIFY2(font.isExactMatch(), family);
    }
}

void TestFonts::exactWidths()
{
    // Termes has 1000 units per em; its "A" is 722 units wide. At 10pt (an em of
    // 655360 sp) that is 722/1000 * 655360 = 473169.92, so 473170 sp, on every system.
    FontShaper termes("TeX Gyre Termes", 10 * pt);
    QCOMPARE(termes.unitsPerEm(), 1000);
    QCOMPARE(termes.width("A"), 473170);
    QCOMPARE(termes.width(""), 0);
    // Twice the size, twice the width (to the sp).
    FontShaper big("TeX Gyre Termes", 20 * pt);
    QVERIFY(qAbs(big.width("Typography") - 2 * termes.width("Typography")) <= 1);
}

void TestFonts::kerningAndLigatures()
{
    FontShaper termes("TeX Gyre Termes", 10 * pt);
    QVERIFY(termes.width("AV") < termes.width("A") + termes.width("V"));    // kerned
    FontShaper lm("Latin Modern Roman", 10 * pt);
    QVERIFY(lm.width("ffi") < 3 * lm.width("f"));                          // ligature or kerned
}

void TestFonts::monospaced()
{
    FontShaper cursor("TeX Gyre Cursor", 10 * pt);
    QVERIFY(cursor.isMonospaced());
    QCOMPARE(cursor.width("iii"), cursor.width("mmm"));
    QVERIFY(!FontShaper("TeX Gyre Termes", 10 * pt).isMonospaced());
}

void TestFonts::heightDepthAndOffsets()
{
    FontShaper termes("TeX Gyre Termes", 10 * pt);
    const FontShaper::HeightDepth x = termes.heightDepth("x");
    const FontShaper::HeightDepth gh = termes.heightDepth("gh");
    QVERIFY(x.height > 0 && x.height < gh.height);     // h is taller than x
    QVERIFY(gh.depth > 0 && x.depth < gh.depth);       // g goes below the baseline
    QCOMPARE(termes.offset("AV", 0), 0);
    QCOMPARE(termes.offset("AV", 2), termes.width("AV"));
    QVERIFY(termes.offset("AV", 1) > 0 && termes.offset("AV", 1) < termes.width("A"));  // the kern
}

QTEST_MAIN(TestFonts)
#include "test_fonts.moc"
