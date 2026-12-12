// Tests of font measuring (FontShaper) with the fonts built into TX. The widths must
// be the same on every system, so some are checked against the fonts' own numbers.

#include "layout/FontCatalog.h"
#include "layout/FontShaper.h"
#include "layout/Fonts.h"

#include <QFontDatabase>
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
    void fontNames();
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

void TestFonts::fontNames()
{
    // A PostScript name that adds to its family's ("ArialMT", "TimesNewRomanPSMT")
    // is the family with the longest name that starts it.
    QCOMPARE(FontCatalog::resolve("TeXGyreHerosMT").family, QString("TeX Gyre Heros"));
    QVERIFY(!FontCatalog::resolve("TeXGyreHerosMT").substituted);
    // Every name postScriptName gives resolves back to its family and face.
    for (const QString family : {QString("TeX Gyre Pagella"), QString("TeX Gyre Cursor")}) {
        for (int face = 0; face < 4; ++face) {
            const QString name = FontCatalog::postScriptName(family, face & 1, face & 2);
            QVERIFY(!name.isEmpty());
            const FontFace back = FontCatalog::resolve(name);
            QCOMPARE(back.family, family);
            QCOMPARE(back.bold, bool(face & 1));
            QCOMPARE(back.italic, bool(face & 2));
        }
    }

    // PostScript names, read from the fonts themselves.
    QCOMPARE(FontCatalog::postScriptName("TeX Gyre Termes", false, false), QString("TeXGyreTermes-Regular"));
    QCOMPARE(FontCatalog::postScriptName("TeX Gyre Termes", true, true), QString("TeXGyreTermes-BoldItalic"));
    QCOMPARE(FontCatalog::postScriptName("No Such Font", false, false), QString());

    // And back, for the names the Swift TX saved.
    const FontFace termes = FontCatalog::resolve("TeXGyreTermes-BoldItalic");
    QCOMPARE(termes.family, QString("TeX Gyre Termes"));
    QVERIFY(termes.bold && termes.italic && !termes.substituted);
    const FontFace lm = FontCatalog::resolve("LMRoman10-Regular");
    QCOMPARE(lm.family, QString("Latin Modern Roman"));
    QVERIFY(!lm.substituted);
    // A font that isn't installed gets its look-alike, marked as such.
    const FontFace palatino = FontCatalog::resolve("NoSuchPalatino-Italic");
    QCOMPARE(palatino.family, QString("TeX Gyre Termes"));
    QVERIFY(palatino.substituted && palatino.italic);
    if (!QFontDatabase::families().contains("Courier")) {
        const FontFace courier = FontCatalog::resolve("Courier-Bold");
        QCOMPARE(courier.family, QString("TeX Gyre Cursor"));
        QVERIFY(courier.substituted && courier.bold);
    }
}

QTEST_MAIN(TestFonts)
#include "test_fonts.moc"
