// Tests of documents: TeX's quotes, setting a document's text in lines, and saving,
// reopening and undoing.

#include "layout/Fonts.h"
#include "layout/Typesetter.h"
#include "model/TeXQuotes.h"
#include "ui/Document.h"

#include <QTemporaryDir>
#include <QTest>
#include <QUndoStack>

class TestDocument : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { Fonts::registerBuiltIn(); }
    void texQuotes();
    void typesetting();
    void fontsAndSubstitutes();
    void saveOpenUndo();
};

static const Scaled pt = kSpPerPoint;

void TestDocument::texQuotes()
{
    QString text = "``Don't,'' she said. `No.'";
    CharStyles styles(text.size());
    CharacterOverrides bold;
    bold.bold = true;
    styles[1] = bold;                     // the second ` of the opening pair
    styles[3] = bold;                     // the o of Don't
    TeXQuotes::convert(text, styles);
    QCOMPARE(text, QString("“Don’t,” she said. ‘No.’"));
    QCOMPARE(styles.size(), text.size());
    QVERIFY(!styles[0]);                  // a pair takes its first mark's settings
    QVERIFY(styles[2] && styles[2]->bold == true);

    TXFile file;
    file.text = "a``b";
    Footnote note{"``x''", {}};
    CharacterOverrides mark;
    mark.footnote = std::make_shared<const Footnote>(note);
    file.styles = {std::nullopt, mark, std::nullopt, std::nullopt};
    TeXQuotes::convert(file);
    QCOMPARE(file.text, QString("a“b"));
    QCOMPARE(file.styles[1]->footnote->text, QString("“x”"));
}

void TestDocument::typesetting()
{
    TXFile file;
    file.settings = DocumentSettings::standard();
    file.settings.lineSpacing = 12 * pt;
    file.settings.paragraphSpacing = 6 * pt;
    file.text = "One.\nTwo.\nThree.";
    ParagraphOverrides big;
    big.fontSize = 20 * pt;
    big.lineSpacing = 24 * pt;
    file.paragraphs = {std::nullopt, big};

    Typesetter t;
    t.setFile(file);
    QCOMPARE(t.lines().size(), 3);
    QCOMPARE(t.lines()[0].baseline, 12 * pt);
    QCOMPARE(t.lines()[1].baseline, 12 * pt + 6 * pt + 24 * pt);
    QCOMPARE(t.lines()[2].baseline, 42 * pt + 6 * pt + 12 * pt);
    QCOMPARE(t.lines()[1].paragraph, 1);
    QCOMPARE(t.lines()[1].builder->spec().size, 20 * pt);
    QCOMPARE(t.lines()[0].builder, t.lines()[2].builder);     // one builder for alike paragraphs
    QCOMPARE(t.lines()[0].builder->spec().family, QString("TeX Gyre Termes"));
    QVERIFY(t.substitutions().isEmpty());

    // A long paragraph breaks to the text area's width.
    file.text = QString("word ").repeated(200).trimmed();
    file.paragraphs.clear();
    t.setFile(file);
    QVERIFY(t.lines().size() > 5);
    const Scaled hsize = file.settings.pageWidth - file.settings.marginLeft - file.settings.marginRight;
    QCOMPARE(t.lines()[0].line.width, hsize);
}

void TestDocument::fontsAndSubstitutes()
{
    TXFile file;
    file.settings = DocumentSettings::standard();
    file.settings.fontName = "NoSuchFont-Roman";
    file.text = "Plain bold.";
    CharacterOverrides bold;
    bold.bold = true;
    file.styles = CharStyles(file.text.size());
    for (int i = 6; i < 10; ++i)
        file.styles[i] = bold;

    Typesetter t;
    t.setFile(file);
    QCOMPARE(t.substitutions(), QStringList({"NoSuchFont-Roman → TeX Gyre Termes"}));
    // "bold" was set in the bold face: its word carries a builder of its own.
    bool sawBold = false;
    for (const LineItem &item : t.lines()[0].line.items)
        if (item.builder && item.builder->spec().bold)
            sawBold = true;
    QVERIFY(sawBold);
}

void TestDocument::saveOpenUndo()
{
    QTemporaryDir dir;
    const QString path = dir.filePath("test.tx");

    Document document;
    QVERIFY(!document.isModified());
    TXFile changed = document.file();
    changed.text = "Hello, ``world.''";
    document.change("Typing", changed);
    QVERIFY(document.isModified());
    QCOMPARE(document.undoStack()->undoText(), QString("Typing"));

    QString error;
    QVERIFY(document.saveAs(path, &error));
    QVERIFY(!document.isModified());
    QCOMPARE(document.path(), QFileInfo(path).canonicalFilePath());

    document.undoStack()->undo();
    QCOMPARE(document.file().text, QString());
    QVERIFY(document.isModified());
    document.undoStack()->redo();
    QVERIFY(!document.isModified());

    // Reopened: the same text, with TeX's quotes made curly.
    Document reopened;
    QVERIFY(reopened.load(path, &error));
    QCOMPARE(reopened.file().text, QString("Hello, “world.”"));
    QCOMPARE(reopened.file().settings.toJson(), document.file().settings.toJson());
    QVERIFY(!reopened.isModified());

    // A file that isn't there, or isn't TX.
    QVERIFY(!reopened.load(dir.filePath("none.tx"), &error));
    QVERIFY(!error.isEmpty());
    QFile junk(dir.filePath("junk.tx"));
    QVERIFY(junk.open(QIODevice::WriteOnly));
    junk.write("{\"format\": \"Other\"}");
    junk.close();
    QVERIFY(!reopened.load(junk.fileName(), &error));
    QCOMPARE(reopened.file().text, QString("Hello, “world.”"));   // unchanged
}

QTEST_MAIN(TestDocument)
#include "test_document.moc"
