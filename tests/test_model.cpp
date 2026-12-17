// Tests of the document model and .tx files: what the Swift TX writes, TX-Qt reads,
// and the other way round. (Ported from SelfTest.swift, plus files in its format.)

#include "model/Find.h"
#include "model/PaperSize.h"
#include "model/PlainText.h"
#include "model/Book.h"
#include "model/Spelling.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include "model/TXFile.h"
#include "model/TeXCommands.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

class TestModel : public QObject
{
    Q_OBJECT

private slots:
    void paperSizes();
    void texCommands();
    void settingsRoundTrip();
    void olderFiles();
    void notTX();
    void textAndStyles();
    void notes();
    void paragraphs();
    void spellingWords();
    void headers();
    void swiftFile();
    void find();
    void plainText();
    void book();
};

static const Scaled pt = kSpPerPoint;

void TestModel::paperSizes()
{
    QCOMPARE(PaperSize::all().size(), 11);
    const PaperSize a4 = *PaperSize::named("A4");
    QCOMPARE(a4.width, Length::toSp(210, Unit::mm));
    QCOMPARE(a4.height, Length::toSp(297, Unit::mm));
    QCOMPARE(PaperSize::named("Letter")->width, Length::toSp(8.5, Unit::in));
    QVERIFY(!PaperSize::named("Napkin"));
}

void TestModel::settingsRoundTrip()
{
    DocumentSettings s = DocumentSettings::standard();
    s.marginLeft = Length::toSp(30, Unit::mm);
    s.fontName = "TeXGyrePagella-Regular";
    s.fontSize = 11 * pt;
    s.alignment = Alignment::RaggedLeft;
    s.pageMargins.append(PageMargins{3, Margins{1, 2, 3, 4}});
    s.columns.count = 2;
    s.headings[4].numbered = false;
    s.headers.parts[4] = "\\thepage";
    const std::optional<DocumentSettings> back = DocumentSettings::fromJson(s.toJson());
    QVERIFY(back);
    QCOMPARE(back->marginLeft, s.marginLeft);
    QCOMPARE(back->fontName, s.fontName);
    QCOMPARE(back->fontSize, 11 * pt);
    QCOMPARE(back->alignment, Alignment::RaggedLeft);
    QVERIFY(back->pageMargins == s.pageMargins);
    QCOMPARE(back->columns.count, 2);
    QVERIFY(back->headings == s.headings);
    QVERIFY(back->headers == s.headers);
    QCOMPARE(back->margins(3).right, 4);
    QCOMPARE(back->margins(2).right, s.marginRight);
}

void TestModel::olderFiles()
{
    // Settings saved before fonts, spacing and alignment existed.
    const QJsonObject old{{"paperName", "Letter"}, {"pageWidth", 40000000}, {"pageHeight", 50000000},
                          {"marginTop", 1}, {"marginBottom", 2}, {"marginLeft", 3}, {"marginRight", 4}};
    const std::optional<DocumentSettings> s = DocumentSettings::fromJson(old);
    QVERIFY(s);
    QCOMPARE(s->fontName, QString("Times-Roman"));
    QCOMPARE(s->fontSize, 10 * pt);
    QCOMPARE(s->lineSpacing, 12 * pt);
    QCOMPARE(s->paragraphSpacing, 6 * pt);           // half the line spacing
    QCOMPARE(s->alignment, Alignment::RaggedRight);  // as such files were set
    QCOMPARE(s->headings.size(), HeadingStyle::levels);
}

void TestModel::notTX()
{
    QString error;
    QVERIFY(!TXFile::fromBytes("{}", &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!TXFile::fromBytes("not json at all"));
    QVERIFY(!TXFile::fromBytes(R"({"format":"TX","version":1,"settings":{}})"));   // no paper
}

void TestModel::textAndStyles()
{
    TXFile file;
    // "e" + a combining acute accent is one character in the Swift TX, two UTF-16 units here.
    file.text = "Héllo\nworld";
    CharacterOverrides bold;
    bold.bold = true;
    file.styles = CharStyles(file.text.size());
    file.styles[1] = bold;                  // the é, both of its units
    file.styles[2] = bold;
    file.styles[7] = bold;                  // the w

    // The file counts whole characters, as the Swift TX does: H, é, llo\n, w, orld.
    const QJsonObject json = QJsonDocument::fromJson(file.toBytes()).object();
    const QJsonArray runs = json.value("styles").toArray();
    QCOMPARE(runs.size(), 5);
    QCOMPARE(runs[0].toObject().value("length").toInt(), 1);
    QCOMPARE(runs[1].toObject().value("length").toInt(), 1);
    QVERIFY(runs[1].toObject().value("style").toObject().value("bold").toBool());
    QCOMPARE(runs[2].toObject().value("length").toInt(), 4);
    QVERIFY(!runs[2].toObject().contains("style"));

    const std::optional<TXFile> back = TXFile::fromBytes(file.toBytes());
    QVERIFY(back);
    QCOMPARE(back->text, file.text);
    QVERIFY(back->styles == file.styles);

    TXFile plain;
    plain.text = "abc";
    QVERIFY(!QJsonDocument::fromJson(plain.toBytes()).object().contains("styles"));   // none: not written
    QCOMPARE(TXFile::fromBytes(plain.toBytes())->styles.size(), 3);

    // TX's kerning, a percentage, is a setting of its own and is kept in the file.
    CharacterOverrides tight;
    tight.kerning = 50;
    QVERIFY(!tight.isEmpty());
    QVERIFY(!(tight == CharacterOverrides()));
    QCOMPARE(tight.toJson().value("kerning").toInt(), 50);
    QCOMPARE(CharacterOverrides::fromJson(tight.toJson()).kerning, std::optional<int>(50));
    QVERIFY(!CharacterOverrides::fromJson(CharacterOverrides().toJson()).kerning);
}

void TestModel::notes()
{
    // A footnote holds character settings of its own, which may hold a footnote...
    auto note = std::make_shared<Footnote>();
    note->text = "See Knuth.";
    CharacterOverrides italic;
    italic.italic = true;
    note->styles = CharStyles(note->text.size());
    note->styles[4] = italic;
    CharacterOverrides mark;
    mark.footnote = note;
    mark.indexEntry = QStringList{"apple", "red"};
    mark.indexSortAs = QString("Apfel");

    TXFile file;
    file.text = QString("x") + QChar(0xE005);
    file.styles = {std::nullopt, mark};
    const std::optional<TXFile> back = TXFile::fromBytes(file.toBytes());
    QVERIFY(back);
    QVERIFY(back->styles[1]);
    QVERIFY(back->styles[1]->footnote);
    QCOMPARE(back->styles[1]->footnote->text, QString("See Knuth."));
    QVERIFY(back->styles[1]->footnote->styles[4]->italic == true);
    QVERIFY(back->styles == file.styles);
    QCOMPARE(back->styles[1]->indexSortAs.value_or(QString()), QString("Apfel"));
    // A letter's size as a share of the type around it (the LaTeX logo's small A).
    CharacterOverrides small;
    small.relativeSize = 45875;                 // 70%
    QCOMPARE(CharacterOverrides::fromJson(small.toJson()).relativeSize.value_or(0), 45875);
    QVERIFY(!small.isEmpty() && !small.contentOnly());
    QVERIFY(mark.contentOnly() && !mark.withoutContent());
}

void TestModel::paragraphs()
{
    ParagraphOverrides big;
    big.fontSize = 14 * pt;
    big.alignment = Alignment::CenteredEqual;
    big.heading = 5;
    big.pageBreakBefore = PageBreak::FillPage;
    QVERIFY(ParagraphOverrides().isEmpty() && !big.isEmpty());
    QVERIFY(big.withoutPageBreak()->heading == std::nullopt);
    // A bare page (\thispagestyle{empty}) is saved, and stays with its own paragraph.
    ParagraphOverrides bare;
    bare.plainPage = true;
    QVERIFY(ParagraphOverrides::fromJson(bare.toJson()).plainPage == true);
    QVERIFY(!bare.withoutPageBreak());
    QCOMPARE(big.withoutPageBreak()->fontSize, 14 * pt);

    TXFile file;
    file.text = "one\ntwo";
    file.paragraphs = {std::nullopt, big};
    const std::optional<TXFile> back = TXFile::fromBytes(file.toBytes());
    QCOMPARE(back->paragraphs.size(), 2);
    QVERIFY(!back->paragraphs[0]);
    QVERIFY(back->paragraphs[1] == big);

    const DocumentSettings s = DocumentSettings::standard().applying(big);
    QCOMPARE(s.fontSize, 14 * pt);
    QCOMPARE(s.alignment, Alignment::CenteredEqual);
}

void TestModel::headers()
{
    HeadersFooters h;
    QVERIFY(h.isEmpty());
    h.parts[4] = "Page \\thepage";
    h.firstPage = 2;
    QVERIFY(!h.shows(0) && h.shows(1));
    QCOMPARE(h.text(h.parts[4], 1), QString("Page 1"));
    QCOMPARE(HeadersFooters::romanNumeral(1999), QString("mcmxcix"));
    QCOMPARE(HeadersFooters::romanNumeral(4), QString("iv"));
    h.roman = true;
    QCOMPARE(h.pageNumber(4), QString("iv"));
}

void TestModel::swiftFile()
{
    // A file as the Swift TX writes it (JSONEncoder, pretty-printed, sorted keys).
    const QByteArray swift = R"({
  "format" : "TX",
  "paragraphs" : [
    null,
    {
      "alignment" : "centered",
      "heading" : 4
    }
  ],
  "settings" : {
    "alignment" : "justified",
    "baselineSkip" : 786432,
    "columns" : { "count" : 1, "gap" : 1179648 },
    "fontName" : "Times-Roman",
    "fontSize" : 655360,
    "frenchSpacing" : false,
    "headers" : { "footerCenter" : "\\thepage", "firstNumber" : 1, "firstPage" : 1, "roman" : false,
                  "styles" : [ null, null, null, null, null, null ] },
    "hfuzz" : 6554,
    "marginBottom" : 4736286, "marginLeft" : 4736286, "marginRight" : 4736286, "marginTop" : 4736286,
    "pageHeight" : 52099146, "pageWidth" : 40258431, "paperName" : "Letter",
    "parSkip" : 393216
  },
  "styles" : [
    { "length" : 6 },
    { "length" : 3, "style" : { "italic" : true, "caps" : "smallCaps" } },
    { "length" : 4 }
  ],
  "text" : "Hello été\nTwo",
  "version" : 1
})";
    QString error;
    const std::optional<TXFile> file = TXFile::fromBytes(swift, &error);
    QVERIFY2(file, qPrintable(error));
    QCOMPARE(file->settings.paperName, QString("Letter"));
    QCOMPARE(file->settings.lineSpacing, 12 * pt);
    QCOMPARE(file->settings.headers.parts[4], QString("\\thepage"));
    QCOMPARE(file->text, QString::fromUtf8("Hello été\nTwo"));
    QVERIFY(!file->styles[5]);
    QVERIFY(file->styles[6]->italic == true);
    QVERIFY(file->styles[8]->caps == Caps::SmallCaps);
    QVERIFY(!file->styles[9]);
    QCOMPARE(file->paragraphs[1]->heading, 4);
    QCOMPARE(*file->paragraphs[1]->alignment, Alignment::Centered);
}

// Find: matches in the text and in a footnote (just after its mark), not
// overlapping, with or without case; a note's text replaced, its settings kept.
void TestModel::find()
{
    QCOMPARE(Find::matches("aaaa", "aa", false), QList<Find::Range>({{0, 2}, {2, 4}}));
    QCOMPARE(Find::matches("Apple apple", "apple", false), QList<Find::Range>({{6, 11}}));
    QCOMPARE(Find::matches("Apple apple", "apple", true).size(), 2);

    TXFile file;
    file.text = QString("Cat") + QChar(0xE005) + " dog cat";
    file.styles = CharStyles(file.text.size());
    Footnote note;
    note.text = "A cat note.";
    CharacterOverrides bold;
    bold.bold = true;
    note.styles = CharStyles(note.text.size());
    note.styles[2] = bold;
    CharacterOverrides mark;
    mark.footnote = std::make_shared<const Footnote>(note);
    file.styles[3] = mark;
    const QList<Find::Match> found = Find::allMatches(file, "cat", true);
    QCOMPARE(found.size(), 3);
    QCOMPARE(found[0].range, Find::Range({0, 3}));
    QCOMPARE(found[1].range, Find::Range({3, 4}));              // the footnote's mark
    QCOMPARE(*found[1].inNote, Find::Range({2, 5}));
    QCOMPARE(found[2].range, Find::Range({9, 12}));
    const Footnote replaced = Find::replacing(note, {2, 5}, "dog");
    QCOMPARE(replaced.text, QString("A dog note."));
    QVERIFY(replaced.styles[2] && replaced.styles[2]->bold == true && replaced.styles[4]);
    Find::setNote(file, 3, replaced);
    QCOMPARE(Find::noteAt(file, 3)->text, QString("A dog note."));
}

// File > Import Text.
void TestModel::plainText()
{
    // Line endings of every kind; the last one dropped.
    QCOMPARE(PlainText::read("one\r\ntwo\rthree\n"), QString("one\ntwo\nthree"));
    QCOMPARE(PlainText::read("caf\xc3\xa9"), QString("caf\u00e9"));           // UTF-8
    QCOMPARE(PlainText::read("caf\xe9"), QString("caf\u00e9"));                // not UTF-8: Latin-1
    QByteArray utf16("\xff\xfeh\0i\0", 6);                                   // UTF-16 with its mark
    QCOMPARE(PlainText::read(utf16), QString("hi"));
    const TXFile file = PlainText::document("x", DocumentSettings::standard());
    QCOMPARE(file.settings.fontName, QString("CourierNewPSMT"));
    QCOMPARE(file.settings.alignment, Alignment::RaggedRight);
    QCOMPARE(file.text, QString("x"));
}

// A book: book.tx lists its files; Export Book as PDF sets them as one text.
void TestModel::book()
{
    QVERIFY(Book::isBookFile("/x/Book.tx"));
    QVERIFY(!Book::isBookFile("/x/chapter.tx"));
    QCOMPARE(Book::pathFor("/a/b/c.tx", "/a/b/book.tx"), QString("c.tx"));
    // Outside the book's folder: the full path (on Windows with its drive letter).
    QCOMPARE(Book::pathFor("/a/d/c.tx", "/a/b/book.tx"), QDir::cleanPath(QFileInfo("/a/d/c.tx").absoluteFilePath()));

    // Two chapter files: A has one chapter, B two (one of them unnumbered).
    QTemporaryDir dir;
    auto write = [&](const QString &name, const TXFile &file) {
        QFile out(QDir(dir.path()).filePath(name));
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(file.toBytes());
    };
    ParagraphOverrides chapter;
    chapter.heading = HeadingStyle::firstSection;
    ParagraphOverrides unnumbered = chapter;
    unnumbered.unnumbered = true;
    TXFile a;
    a.text = "Alpha\nText of A";
    a.paragraphs = {chapter};
    CharacterOverrides bold;
    bold.bold = true;
    a.styles = CharStyles(a.text.size());
    a.styles[6] = bold;                                   // the T of "Text"
    write("a.tx", a);
    TXFile b;
    b.text = "Beta\nPreface\nText of B";
    b.paragraphs = {chapter, unnumbered};
    write("b.tx", b);
    TXFile list;
    list.text = "\\tableofcontents\na\nb.tx\nmissing\n\\printindex";
    write("book.tx", list);

    const Book::Assembled book = Book::assemble(list.text, list.settings, [&](const QString &line) {
        const std::optional<QString> name = Book::fileName(line, dir.path());
        return name ? Book::load(QDir(dir.path()).filePath(*name)) : std::nullopt;
    });
    QCOMPARE(book.missing, QStringList{"missing"});
    QCOMPARE(book.file.text, QString("\nAlpha\nText of A\nBeta\nPreface\nText of B\n"));
    QCOMPARE(book.file.styles.size(), book.file.text.size());
    QCOMPARE(book.file.styles[1 + 6], CharStyle(bold));    // A's styles moved along with it
    QVERIFY(book.file.paragraphs[0]->contents == true);
    QVERIFY(book.file.paragraphs[1]->include == QString("a"));
    QVERIFY(book.file.paragraphs[1]->mainMatter == true);  // the first chapter starts the main matter
    QVERIFY(book.file.paragraphs[3]->include == QString("b.tx"));
    QVERIFY(book.file.paragraphs[6]->printIndex == true);
    const DocumentSettings settings = Book::bookSettings(book.file.settings, true);
    QVERIFY(settings.mirrorMargins);
    QVERIFY(settings.headers.twoSided && settings.headers.roman);

    // B opened on its own goes on from A's one chapter.
    QCOMPARE(Book::chaptersBefore(QDir(dir.path()).filePath("b.tx")), std::optional<int>(1));
    QCOMPARE(Book::chaptersBefore(QDir(dir.path()).filePath("a.tx")), std::optional<int>(0));
}

void TestModel::texCommands()
{
    using namespace TeXCommands;
    // Names as TeX has them, letters only or one other character.
    QVERIFY(named("newpage") && named("newpage")->kind == Kind::PageBreak);
    QVERIFY(named("%") && named("%")->text == "%");
    QVERIFY(named("\\") && named("\\")->text == QString(QChar(0xE001)));   // \\: a line break
    QCOMPARE(named("textbackslash")->text, QString("\\"));
    QVERIFY(named("Large") && named("large") && named("Large") != named("large"));   // case counts
    QVERIFY(!named("sub"));
    QVERIFY(isPrefix("newp"));
    QVERIFY(!isPrefix("newpx"));
    // No name twice.
    QStringList names;
    for (const Command &c : all()) {
        QVERIFY2(!names.contains(c.name), qPrintable(c.name));
        names << c.name;
    }
    // LaTeX's sizes: its own tables at 10, 11 and 12pt, in proportion elsewhere.
    QCOMPARE(size(4, 10 * kSpPerPoint), 10 * kSpPerPoint);
    QCOMPARE(size(5, 10 * kSpPerPoint), 12 * kSpPerPoint);
    QCOMPARE(size(0, 12 * kSpPerPoint), 6 * kSpPerPoint);
    QCOMPARE(size(9, 20 * kSpPerPoint), Scaled(std::lround(24.88 * 2 * kSpPerPoint)));
}

QTEST_GUILESS_MAIN(TestModel)
// The words a spell checker gets: an apostrophe inside a word kept, words with digits,
// one-letter words and a logo's raised letters left out, and a word that only starts
// in the range found whole.
void TestModel::spellingWords()
{
    const QString text = QString("Don\u2019t ship B52s, a TEX tset.");
    CharStyles styles(text.size());
    CharacterOverrides lowered;
    lowered.raise = -15663;
    styles[text.indexOf("TEX") + 1] = lowered;
    QStringList found;
    for (const Spelling::Word &w : Spelling::words(text, styles, 0, int(text.size())))
        found.append(text.mid(w.from, w.to - w.from));
    QCOMPARE(found, QStringList({QString("Don\u2019t"), "ship", "tset"}));
    const QList<Spelling::Word> middle = Spelling::words(text, styles, 2, 3);
    QCOMPARE(middle.size(), 1);
    QCOMPARE(middle.first().from, 0);
    QCOMPARE(Spelling::checkable(QString("Don\u2019t")), QString("Don't"));
}

#include "test_model.moc"
