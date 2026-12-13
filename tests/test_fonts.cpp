// Tests of font measuring (FontShaper) with the fonts built into TX. The widths must
// be the same on every system, so some are checked against the fonts' own numbers.

#include "layout/FontCatalog.h"
#include "layout/FontShaper.h"
#include "layout/GlyphProfiles.h"
#include "layout/Fonts.h"

#include <QElapsedTimer>
#include <QFontDatabase>
#include <QTextLayout>

#include <memory>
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
    void collisionGuard();
    void kerning();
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

// A two-letter word as the font alone sets it, without the guard: its width, and the
// font's kern between the letters (where the second glyph is, less the first's
// advance), in design units. (A word's width includes an overhang at its end, such as
// f's hook, so subtracting the letters' widths would not give the kern.)
static QTextLayout *laidOut(const FontShaper &font, const QString &word)
{
    auto *layout = new QTextLayout(word, font.designFont());
    layout->beginLayout();
    layout->createLine();
    layout->endLayout();
    return layout;
}

static double unguardedWidth(const FontShaper &font, const QString &word)
{
    // C++ idiom: std::unique_ptr deletes the object when it goes out of scope, so no
    // `delete` is needed (Objective-C's autorelease, but at the closing brace).
    std::unique_ptr<QTextLayout> layout(laidOut(font, word));
    return layout->lineAt(0).naturalTextWidth();
}

static double kernBetween(const FontShaper &font, const QString &pair)
{
    std::unique_ptr<QTextLayout> layout(laidOut(font, pair));
    const QGlyphRun run = layout->glyphRuns().first();
    const QList<QPointF> advances = run.rawFont().advancesForGlyphIndexes(run.glyphIndexes());
    return run.positions()[1].x() - advances[0].x();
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
    const auto fontKern = [&](const QString &pair) { return kernBetween(termes, pair); };
    // Slanted and overhanging pairs leave far more white than two stems at normal spacing.
    QVERIFY(*profiles.gap('A', 'V') > 5 * *profiles.gap('H', 'H'));
    QVERIFY(*profiles.gap('T', 'o') > 5 * *profiles.gap('H', 'H'));
    // What the collision guard is for: f' overlaps at the font's own spacing.
    QVERIFY(*profiles.gap('f', '\'') + fontKern("f'") < 0);
    QVERIFY(*profiles.gap('f', '?') + fontKern("f?") > 0);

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

void TestFonts::collisionGuard()
{
    FontShaper termes("TeX Gyre Termes", 10 * pt);
    QVERIFY(termes.guardsCollisions());
    QCOMPARE(termes.minimumGap(), 10.0);              // a hundredth of Termes's 1000-unit em
    const GlyphProfiles &profiles = termes.profiles();

    // f' overlaps at the font's spacing: the guard opens the gap to the minimum.
    const double ink = *profiles.gap('f', '\'') + kernBetween(termes, "f'");
    QVERIFY(ink < 0);
    const double extra = termes.minimumGap() - ink;
    QCOMPARE(termes.width("f'"), termes.toSp(unguardedWidth(termes, "f'") + extra));
    // The ' is drawn after the extra space, and the insertion point between them too.
    const QList<QGlyphRun> runs = termes.glyphRuns("f'");
    QCOMPARE(runs.size(), 1);
    QCOMPARE(runs[0].positions().size(), 2);
    QCOMPARE(runs[0].positions()[0], QPointF(0, 0));                    // on the baseline
    const double second = runs[0].positions()[1].x();
    const double advance = termes.rawFont().advancesForGlyphIndexes(QList<quint32>{profiles.glyphFor('f')}).first().x();
    QVERIFY(qAbs(second - (advance + kernBetween(termes, "f'") + extra)) < 0.01);
    QCOMPARE(termes.offset("f'", 1), termes.toSp(second));

    // Ordinary words are left exactly as the font sets them.
    for (const char *word : {"nn", "oo", "minimum", "Typography", "AV", "office", "HH", "f?"})
        QCOMPARE(termes.width(word), termes.toSp(unguardedWidth(termes, word)));

    // A monospaced font keeps its columns.
    FontShaper cursor("TeX Gyre Cursor", 10 * pt);
    QVERIFY(!cursor.guardsCollisions());
    QCOMPARE(cursor.width("f?"), 2 * cursor.width("f"));
}

// Where the second glyph of a two-letter word is drawn, in design units.
static double secondX(const FontShaper &font, const QString &pair)
{
    return font.glyphRuns(pair).first().positions()[1].x();
}

void TestFonts::kerning()
{
    FontShaper own("TeX Gyre Termes", 10 * pt);
    FontShaper none("TeX Gyre Termes", 10 * pt, false, false, 0);
    FontShaper half("TeX Gyre Termes", 10 * pt, false, false, 50);
    FontShaper full("TeX Gyre Termes", 10 * pt, false, false, 100);
    QCOMPARE(own.kerning(), -1);
    QCOMPARE(full.kerning(), 100);
    QCOMPARE(full.mostTightening(), 150.0);              // 0.15 em of 1000 units
    const GlyphProfiles &profiles = own.profiles();
    const auto advance = [&](QChar c) {
        return own.rawFont().advancesForGlyphIndexes(QList<quint32>{profiles.glyphFor(c)}).first().x();
    };

    // AV: 356 units apart unkerned; the font kerns it by 130.
    QVERIFY(qAbs(secondX(own, "AV") - (advance('A') - 130)) < 0.01);
    QVERIFY(qAbs(secondX(none, "AV") - advance('A')) < 0.01);              // 0%: the font's kern is gone
    QVERIFY(qAbs(secondX(half, "AV") - (advance('A') - 75)) < 0.01);       // halfway to the cap of 150
    QVERIFY(qAbs(secondX(full, "AV") - (advance('A') - 150)) < 0.01);      // the cap
    // nn: 33 units apart; at 100% it closes to the 10-unit minimum, and never further.
    const double nn = *profiles.gap('n', 'n');
    QVERIFY(qAbs(secondX(none, "nn") - advance('n')) < 0.01);
    QVERIFY(qAbs(secondX(full, "nn") - (advance('n') - (nn - 10))) < 0.01);
    // The guard still opens a pair that collides, at any percentage.
    QVERIFY(*profiles.gap('f', '\'') < 10);
    QVERIFY(qAbs(secondX(full, "f'") - (advance('f') + 10 - *profiles.gap('f', '\''))) < 0.01);
    // Tighter kerning, narrower words; the insertion point follows the letters.
    QVERIFY(full.width("WAVE") < half.width("WAVE") && half.width("WAVE") < none.width("WAVE"));
    QCOMPARE(full.offset("AV", 1), full.toSp(secondX(full, "AV")));

    // A monospaced font keeps its columns: no kerning of TX's.
    FontShaper cursor("TeX Gyre Cursor", 10 * pt, false, false, 100);
    QCOMPARE(cursor.kerning(), -1);
    QCOMPARE(cursor.width("AV"), 2 * cursor.width("A"));
}

QTEST_MAIN(TestFonts)
#include "test_fonts.moc"
