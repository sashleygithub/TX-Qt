// Tests of font measuring (FontShaper) with the fonts built into TX. The widths must
// be the same on every system, so some are checked against the fonts' own numbers.

#include "layout/FontCatalog.h"
#include "layout/FontShaper.h"
#include "layout/GlyphProfiles.h"
#include "layout/Fonts.h"

#include <QElapsedTimer>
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
    void glyphGaps();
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

void TestFonts::glyphGaps()
{
    FontShaper termes("TeX Gyre Termes", 10 * pt);
    const QRawFont &raw = termes.rawFont();
    GlyphProfiles profiles(raw);

    // Two straight stems: the gap is exactly H's right side bearing plus its left one.
    const quint32 h = profiles.glyphFor('H');
    const QRectF ink = raw.boundingRect(h);
    const double advance = raw.advancesForGlyphIndexes(QList<quint32>{h}).first().x();
    const double bearings = (advance - ink.right()) + ink.left();
    QVERIFY(qAbs(*profiles.gap('H', 'H') - bearings) < 0.5);

    // A space has no ink, so it never touches anything.
    QVERIFY(!profiles.gap(' ', 'A'));
    QVERIFY(!profiles.gap('o', ' '));


    // The numbers, for a look: the gap at normal spacing and the font's own kern, both
    // in design units (Termes: 1000 to the em).
    const auto fontKern = [&](const QString &pair) {
        const Scaled sp = termes.width(pair) - termes.width(pair.left(1)) - termes.width(pair.mid(1));
        return double(sp) * termes.unitsPerEm() / termes.size();
    };
    // Slanted and overhanging pairs leave far more white than two stems at normal spacing.
    QVERIFY(*profiles.gap('A', 'V') > 5 * *profiles.gap('H', 'H'));
    QVERIFY(*profiles.gap('T', 'o') > 5 * *profiles.gap('H', 'H'));
    // What the collision guard is for: Termes kerns f? by -50 units, but their ink is
    // only 40 apart, so the font's own kerning makes them overlap. And f' overlaps
    // before any kerning at all.
    QVERIFY(*profiles.gap('f', '?') + fontKern("f?") < 0);
    QVERIFY(*profiles.gap('f', '\'') < 0);

    for (const QString &pair : {QString("HH"), QString("nn"), QString("oo"), QString("AV"),
                                QString("To"), QString("Ty"), QString("LT"), QString("r."),
                                QString("f?"), QString("f'"), QString("fj")}) {
        const std::optional<double> g = profiles.gap(pair[0], pair[1]);
        qInfo("%s  gap %7.1f   font kern %7.1f", qPrintable(pair), g ? *g : 0.0, fontKern(pair));
    }
    FontShaper italic("TeX Gyre Termes", 10 * pt, false, true);
    GlyphProfiles italics(italic.rawFont());
    for (const QString &pair : {QString("f?"), QString("f'"), QString("fj"), QString("f)")}) {
        const std::optional<double> g = italics.gap(pair[0], pair[1]);
        qInfo("italic %s  gap %7.1f", qPrintable(pair), g ? *g : 0.0);
    }

    // How long it takes: every pair of letters, from empty caches.
    QElapsedTimer timer;
    timer.start();
    GlyphProfiles fresh(raw);
    const QString letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    double sum = 0;
    for (QChar a : letters)
        for (QChar b : letters)
            sum += fresh.gap(a, b).value_or(0);
    qInfo("%lld pairs from empty caches: %.2f ms", qlonglong(letters.size()) * letters.size(),
          timer.nsecsElapsed() / 1e6);
    QVERIFY(sum != 0);
}

QTEST_MAIN(TestFonts)
#include "test_fonts.moc"
