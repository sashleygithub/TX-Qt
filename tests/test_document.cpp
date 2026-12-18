// Tests of documents: TeX's quotes, setting a document's text in lines, and saving,
// reopening and undoing.

#include "layout/Fonts.h"
#include "layout/LaTeXExport.h"
#include "layout/Typesetter.h"
#include "model/Math.h"
#include "model/TeXQuotes.h"
#include "ui/Document.h"

#include <QFontDatabase>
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
    void lookAlikes();
    void saveOpenUndo();
    void pages();
    void pageBreaksAndColumns();
    void headersAndFooters();
    void headings();
    void headingSpaces();
    void changeAndChangeBack();
    void footnotes();
    void contentsAndIndex();
    void logosInTitles();
    void includedFiles();
    void latexExport();
    void plainPageParagraph();
    void dropCap();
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
    QCOMPARE(t.lines()[0].depthOnPage, 12 * pt);
    QCOMPARE(t.lines()[1].depthOnPage, 12 * pt + 6 * pt + 24 * pt);
    QCOMPARE(t.lines()[2].depthOnPage, 42 * pt + 6 * pt + 12 * pt);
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

namespace {

// A document of `count` paragraphs of Lorem ipsum, a few lines each.
TXFile loremDocument(int count)
{
    TXFile file;
    file.settings = DocumentSettings::standard();
    QStringList paragraphs;
    for (int i = 0; i < count; ++i)
        paragraphs.append(QString("Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod "
                                  "tempor incididunt ut labore et dolore magna aliqua. ")
                              .repeated(1 + i % 4)
                              .trimmed());
    file.text = paragraphs.join('\n');
    return file;
}

}  // namespace

void TestDocument::pages()
{
    TXFile file = loremDocument(60);
    Typesetter t;
    t.setFile(file);
    QVERIFY(t.pageCount() > 2);
    const Scaled height = t.textHeight(0);
    const auto &lines = t.lines();
    for (int i = 0; i < lines.size(); ++i) {
        const Typesetter::PlacedLine &l = lines[i];
        QVERIFY(l.depthOnPage <= height);                         // never below the text area
        QCOMPARE(l.left, file.settings.marginLeft);
        if (i == 0 || l.page == lines[i - 1].page)
            continue;
        // A page break: no orphan (a paragraph's first line alone at the foot of the
        // page before) and no widow (its last line alone at the top of this one).
        const Typesetter::PlacedLine &before = lines[i - 1];
        QVERIFY2(!(before.paragraph == l.paragraph && l.lineInParagraph == 1), "orphan");
        QVERIFY2(!(before.paragraph == l.paragraph && l.lineInParagraph == l.paragraphLineCount - 1), "widow");
        // A full page's last line is at its foot (\\flushbottom).
        QCOMPARE(before.depthOnPage, height);
        QCOMPARE(l.depthOnPage, file.settings.lineSpacing);       // the next starts at the top
    }

    // A page with margins of its own: its lines are set to its own measure.
    PageMargins wide{2, {36 * pt, 36 * pt, 36 * pt, 36 * pt}};
    file.settings.pageMargins = {wide};
    t.setFile(file);
    for (const Typesetter::PlacedLine &l : t.lines()) {
        if (l.page == 1) {
            QCOMPARE(l.left, 36 * pt);
            QCOMPARE(l.measure, file.settings.pageWidth - 72 * pt);
            QVERIFY(l.line.width <= l.measure + 1);
        } else {
            QCOMPARE(l.measure, file.settings.pageWidth - file.settings.marginLeft - file.settings.marginRight);
        }
    }

    // Mirrored margins: left pages swap their left and right margins.
    file.settings.pageMargins.clear();
    file.settings.marginLeft = 90 * pt;
    file.settings.marginRight = 50 * pt;
    file.settings.mirrorMargins = true;
    t.setFile(file);
    QCOMPARE(t.margins(0).left, 90 * pt);
    QCOMPARE(t.margins(1).left, 50 * pt);
}

void TestDocument::pageBreaksAndColumns()
{
    TXFile file = loremDocument(6);
    ParagraphOverrides breakBefore;
    breakBefore.pageBreakBefore = PageBreak::LeaveSpace;
    file.paragraphs = {std::nullopt, std::nullopt, breakBefore};
    Typesetter t;
    t.setFile(file);
    QCOMPARE(t.pageCount(), 2);
    for (const Typesetter::PlacedLine &l : t.lines())
        QCOMPARE(l.page, l.paragraph >= 2 ? 1 : 0);

    // Two columns: the last page's columns are balanced.
    file = loremDocument(8);
    file.settings.columns.count = 2;
    t.setFile(file);
    QCOMPARE(t.pageCount(), 1);
    int left = 0, right = 0;
    Scaled leftDepth = 0, rightDepth = 0;
    for (const Typesetter::PlacedLine &l : t.lines()) {
        if (l.column == 0) {
            ++left;
            leftDepth = l.depthOnPage;
            QCOMPARE(l.left, file.settings.marginLeft);
        } else {
            ++right;
            rightDepth = l.depthOnPage;
            QCOMPARE(l.left, file.settings.marginLeft + t.columnWidth(0) + file.settings.columns.gap);
        }
    }
    QVERIFY(left > 0 && right > 0);
    QVERIFY(rightDepth <= leftDepth);                     // the last column no taller
    QVERIFY(leftDepth - rightDepth <= 3 * file.settings.lineSpacing);
}

void TestDocument::headersAndFooters()
{
    TXFile file = loremDocument(40);
    // A chapter, then a section and body text.
    file.text = "Beginnings\nFirst Steps\n" + file.text;
    ParagraphOverrides chapter, section;
    chapter.heading = HeadingStyle::firstSection;
    section.heading = HeadingStyle::firstSection + 1;
    file.paragraphs = {chapter, section};
    file.settings.headers.parts[1] = HeadersFooters::leftMark;        // header, center
    file.settings.headers.parts[2] = HeadersFooters::rightMark;       // header, right
    file.settings.headers.parts[4] = HeadersFooters::pageNumberMark;  // footer, center
    file.settings.headers.roman = true;

    Typesetter t;
    t.setFile(file);
    QVERIFY(t.pageCount() >= 2);
    QCOMPARE(t.headingNumbers({"a", "b", "c"}), QStringList({"1", "1.1", ""}));
    {
        // Books are numbered apart from chapters; a book's sections take its number.
        TXFile books;
        books.text = "A\nB\nC\nD\nE";
        ParagraphOverrides book;
        book.heading = HeadingStyle::firstSection;
        book.book = true;
        books.paragraphs = {book, chapter, section, book, chapter};
        Typesetter bt;
        bt.setFile(books);
        QCOMPARE(bt.headingNumbers({"A", "B", "C", "D", "E"}),
                 QStringList({"1", "1", "1.1", "2", "2"}));
    }

    // The chapter's page: the page number alone, centered at the foot.
    QList<Typesetter::RunningPart> first = t.headersAndFooters(0);
    QCOMPARE(first.size(), 1);
    QCOMPARE(first[0].text, QString("i"));
    const Margins m = t.margins(0);
    QVERIFY(first[0].baseline > file.settings.pageHeight - m.bottom);
    const Scaled center = m.left + t.textWidth(0) / 2;
    QVERIFY(qAbs(first[0].x + first[0].builder->width("i") / 2 - center) <= 1);

    // The next: the chapter and section marks above, the number below.
    QList<Typesetter::RunningPart> second = t.headersAndFooters(1);
    QStringList texts;
    for (const Typesetter::RunningPart &part : second)
        texts.append(part.text);
    QCOMPARE(texts, QStringList({"Chapter 1. Beginnings", "1.1. First Steps", "ii"}));
    QVERIFY(second[0].baseline < m.top);
    QCOMPARE(second[1].x + second[1].builder->width(second[1].text), m.left + t.textWidth(1));   // flush right

    // A page with no header or footer.
    file.settings.plainPages = {2};
    t.setFile(file);
    QVERIFY(t.headersAndFooters(1).isEmpty());
}

void TestDocument::headings()
{
    TXFile file;
    file.settings = DocumentSettings::standard();
    file.text = "Beginnings\nFirst Steps\nBody text.\nA Plain Heading";
    ParagraphOverrides chapter, section, heading1;
    chapter.heading = HeadingStyle::firstSection;
    section.heading = HeadingStyle::firstSection + 1;
    heading1.heading = 1;
    file.paragraphs = {chapter, section, std::nullopt, heading1};
    Typesetter t;
    t.setFile(file);
    const auto &lines = t.lines();

    // The chapter: "Chapter 1" on a line of its own above the title, both bold, twice
    // the document's size, centered.
    QCOMPARE(lines[0].paragraph, 0);
    QCOMPARE(lines[0].builder->spec().size, 2 * file.settings.fontSize);
    QVERIFY(lines[0].builder->spec().bold);
    QString first;
    for (const LineItem &item : lines[0].line.items)
        first += item.text;
    QVERIFY(first.contains("Chapter"));
    QVERIFY(first.contains("1"));
    QCOMPARE(lines[1].paragraph, 0);

    // The section: its number before its title, in the section's size.
    const Typesetter::PlacedLine *sectionLine = nullptr;
    for (const Typesetter::PlacedLine &l : lines)
        if (l.paragraph == 1)
            sectionLine = &l;
    QVERIFY(sectionLine);
    QCOMPARE(sectionLine->builder->spec().size, HeadingStyle::defaultSize(5, file.settings.fontSize));
    QCOMPARE(sectionLine->line.items.first().kind, LineItem::Kind::Label);
    QCOMPARE(sectionLine->line.items.first().text, QString("1.1"));

    // The body text after it: the section's space below, not the usual \\parskip.
    const Typesetter::PlacedLine &body = lines[lines.size() - 2];
    QCOMPARE(body.paragraph, 2);
    QCOMPARE(body.spaceAbove, HeadingStyle::autoSpaceBelow(5, file.settings.lineSpacing));
    QVERIFY(!body.builder->spec().bold);

    // A heading (not a section) has no number.
    QCOMPARE(lines.last().paragraph, 3);
    QVERIFY(lines.last().line.items.first().kind != LineItem::Kind::Label);
    QVERIFY(lines.last().builder->spec().bold);
}

// TX's automatic spaces around a heading: more above than below, the whole taking
// whole lines of text, so that with no space between paragraphs the text after a
// heading stays on the lines; and a heading that starts a page keeps its space above.
void TestDocument::headingSpaces()
{
    TXFile file;
    file.settings = DocumentSettings::standard();
    file.settings.paragraphSpacing = 0;
    file.text = "A Section At the Top\nBody text.\nMore body text.\nA Section\nBody again.";
    ParagraphOverrides section;
    section.heading = HeadingStyle::firstSection + 1;
    file.paragraphs = {section, std::nullopt, std::nullopt, section, std::nullopt};
    Typesetter t;
    t.setFile(file);
    const auto &lines = t.lines();
    QCOMPARE(lines.size(), 5);
    const Scaled lead = file.settings.lineSpacing;

    // Every level, with headings of one and of two lines.
    for (int level = 1; level <= HeadingStyle::levels; ++level) {
        const Scaled size = HeadingStyle::defaultSize(level, file.settings.fontSize);
        const Scaled own = HeadingStyle::lineSpacing(size, file.settings.fontSize, lead);
        const Scaled below = HeadingStyle::autoSpaceBelow(level, lead);
        for (int count = 1; count <= 2; ++count) {
            const Scaled above = HeadingStyle::autoSpaceAbove(level, lead, count * own, below);
            QVERIFY(above >= below);
            QVERIFY(std::abs((above + count * own + below) % lead) <= 1);   // whole lines (to rounding)
        }
    }

    // The section that ends the page's first lines: the body after it is on the lines.
    const Scaled before = lines[2].depthOnPage, after = lines[4].depthOnPage;
    QCOMPARE(lines[3].paragraph, 3);
    QVERIFY(std::abs((after - before) % lead) <= 1);
    QVERIFY(lines[3].depthOnPage - before > lines[4].depthOnPage - lines[3].depthOnPage);   // more above

    // The section at the top of the page keeps its space above, and the body under it
    // is on the lines too.
    QVERIFY(lines[0].keepsSpaceAbove);
    QCOMPARE(lines[0].depthOnPage, lines[0].spaceAbove + std::max(lines[0].lineSpacing, lines[0].line.height));
    QVERIFY(std::abs((lines[1].depthOnPage - lead) % lead) <= 1);

    // After a section, a paragraph's own space above wins over the section's space below.
    file.paragraphs[4] = ParagraphOverrides();
    file.paragraphs[4]->paragraphSpacing = 0;
    t.setFile(file);
    QCOMPARE(t.lines()[4].spaceAbove, 0);
    file.paragraphs[4].reset();

    // A space of the style's own wins.
    file.settings.headings[4].spaceAbove = 3 * kSpPerPoint;
    t.setFile(file);
    QCOMPARE(t.lines()[3].spaceAbove, 3 * kSpPerPoint);
}

QTEST_MAIN(TestDocument)
void TestDocument::lookAlikes()
{
    // Mac fonts that Linux and Windows lack, each set in the TeX Gyre font most like it.
    const QList<std::pair<QString, QString>> cases = {
        {"Optima-Regular", "TeX Gyre Heros"},  {"GillSans", "TeX Gyre Heros"},
        {"Avenir-Book", "TeX Gyre Heros"},     {"Baskerville", "TeX Gyre Pagella"},
        {"HoeflerText-Regular", "TeX Gyre Pagella"},
    };
    for (const auto &[font, standIn] : cases) {
        // A Mac has these fonts, and then there is nothing to stand in for.
        const QString family = font.section('-', 0, 0);
        bool installed = false;
        for (const QString &f : QFontDatabase::families())
            installed = installed || QString(f).remove(' ').compare(family, Qt::CaseInsensitive) == 0;
        if (installed)
            continue;
        TXFile file;
        file.settings = DocumentSettings::standard();
        file.settings.fontName = font;
        file.text = "Text.";
        file.styles = CharStyles(file.text.size());
        Typesetter t;
        t.setFile(file);
        QCOMPARE(t.substitutions(), QStringList({font + " → " + standIn}));
        QCOMPARE(t.lines()[0].builder->spec().family, standIn);
    }
}

#include "test_document.moc"

// A run of changes that ends where it began (Cancel in Paragraph Settings) leaves
// nothing to undo, and the document unmodified.
void TestDocument::changeAndChangeBack()
{
    Document document;
    TXFile file = document.file();
    file.text = "One";
    document.change("Typing", file);
    QVERIFY(document.undoStack()->count() == 1);
    document.undoStack()->setClean();
    document.endTyping();
    TXFile changed = document.file();
    changed.paragraphs = {ParagraphOverrides{}};
    changed.paragraphs[0]->fontSize = 20 * pt;
    document.change("Paragraph Settings", changed, true);
    QVERIFY(document.isModified());
    document.change("Paragraph Settings", file, true);
    QCOMPARE(document.undoStack()->count(), 1);
    QVERIFY(!document.isModified());
}

// A document whose text area is 200pt wide and 100pt tall, with a footnote at each
// footnote mark, the notes given in order.
static TXFile footed(const QString &text, const QStringList &notes)
{
    TXFile file;
    file.settings = DocumentSettings::standard();
    file.settings.marginLeft = file.settings.marginRight = 72 * pt;
    file.settings.marginTop = file.settings.marginBottom = 72 * pt;
    file.settings.pageWidth = 344 * pt;
    file.settings.pageHeight = 244 * pt;
    file.settings.fontSize = 10 * pt;
    file.settings.lineSpacing = 12 * pt;
    file.text = text;
    file.styles = CharStyles(text.size());
    int k = 0;
    for (int c = 0; c < text.size() && k < notes.size(); ++c) {
        if (text[c] != QChar(LineBuilder::footnoteMark))
            continue;
        CharacterOverrides style;
        Footnote note;
        note.text = notes[k++];
        style.footnote = std::make_shared<const Footnote>(note);
        file.styles[c] = style;
    }
    return file;
}

void TestDocument::footnotes()
{
    const QString mark{QChar(LineBuilder::footnoteMark)};    // braces: with parentheses clang reads a function declaration
    // Marks numbered in order, each as wide as its number; the footnotes at the foot
    // of the page, and a long one split, its rest continued on the next pages.
    TXFile file = footed("One" + mark + " two" + mark + " three.",
                         {"A short note.", QString("A long note that goes on and on. ").repeated(40)});
    Typesetter t;
    t.setFile(file);
    QCOMPARE(t.textHeight(0), 100 * pt);
    QCOMPARE(t.footnoteNumbers().value(3), 1);
    QCOMPARE(t.footnoteNumbers().value(8), 2);
    QList<int> firstPage;
    for (const Typesetter::NoteLine &foot : t.footnoteLines())
        if (foot.line.page == 0 && foot.number > 0)
            firstPage.append(foot.number);
    QCOMPARE(firstPage, QList<int>({1, 2}));
    QVERIFY(t.pageCount() >= 3);
    bool atFoot = false;
    for (const Typesetter::NoteLine &foot : t.footnoteLines()) {
        QVERIFY(foot.line.depthOnPage <= t.textHeight(0));
        atFoot = atFoot || foot.line.depthOnPage == t.textHeight(0);
    }
    QVERIFY(atFoot);
    QCOMPARE(t.footnoteRules().first().page, 0);

    // A mark takes the room of its number.
    TXFile plain = footed("One two three.", {});
    Typesetter unfooted;
    unfooted.setFile(plain);
    QVERIFY(t.lines().first().line.width > unfooted.lines().first().line.width);

    // The text above the footnotes ends higher, and the rest goes to the next page.
    file = footed("Words" + mark + QString(" and words").repeated(60), {QString("A note of some length. ").repeated(6)});
    t.setFile(file);
    int feet = 0;
    for (const Typesetter::NoteLine &foot : t.footnoteLines())
        feet += foot.line.page == 0 ? 1 : 0;
    QVERIFY(feet >= 2);
    const Scaled room = t.textHeight(0) - (12 * pt + feet * t.footnoteSpacing());
    bool secondPage = false;
    for (const Typesetter::PlacedLine &l : t.lines()) {
        if (l.page == 0)
            QVERIFY(l.depthOnPage <= room);
        secondPage = secondPage || l.page == 1;
    }
    QVERIFY(secondPage);

    // In a document with chapters, the numbers start again at each chapter.
    file = footed("Alpha\nText" + mark + "\nBeta\nText" + mark, {"First.", "Second."});
    ParagraphOverrides chapter;
    chapter.heading = HeadingStyle::firstSection;
    file.paragraphs = {chapter, std::nullopt, chapter, std::nullopt};
    t.setFile(file);
    QList<int> numbers = t.footnoteNumbers().values();
    QCOMPARE(numbers, QList<int>({1, 1}));

    // A marginal note: in the right margin, level with its mark's line.
    file = footed("Text" + QString(QChar(LineBuilder::marginMark)) + " here.", {});
    CharacterOverrides margin;
    Footnote note;
    note.text = "In the margin.";
    margin.marginNote = std::make_shared<const Footnote>(note);
    file.styles[4] = margin;
    t.setFile(file);
    QVERIFY(!t.marginLines().isEmpty());
    QCOMPARE(t.marginLines().first().line.depthOnPage, t.lines().first().depthOnPage);
    QVERIFY(t.marginLines().first().line.left > 72 * pt + 200 * pt);
}

// A table of contents lists the chapters and sections with their pages; an index
// lists its entries with the pages their markers fall on, in two columns.
void TestDocument::contentsAndIndex()
{
    TXFile file = loremDocument(30);
    QStringList paragraphs = file.text.split('\n');
    const QString marker{QChar(LineBuilder::indexMark)};
    paragraphs.insert(0, "");                    // the table of contents
    paragraphs.insert(1, "Beginnings");
    paragraphs.insert(10, "Middles");
    paragraphs[3] += marker;                     // "apple" on the chapter's first page
    paragraphs[25] += marker;                    // "banana" later
    paragraphs[20] += marker;                    // "Aaron Zed", sorted as "Zed"
    paragraphs.append("");                       // the index
    file.text = paragraphs.join('\n');
    file.paragraphs = QList<ParagraphStyle>(paragraphs.size());
    ParagraphOverrides contents, chapter, index;
    contents.contents = true;
    chapter.heading = HeadingStyle::firstSection;
    index.printIndex = true;
    file.paragraphs[0] = contents;
    file.paragraphs[1] = chapter;
    file.paragraphs[10] = chapter;
    file.paragraphs.last() = index;
    file.styles = CharStyles(file.text.size());
    auto mark = [&](int paragraph, const QString &entry, const QString &sortAs = QString()) {
        int c = 0;
        for (int p = 0; p < paragraph; ++p)
            c += int(paragraphs[p].size()) + 1;
        c += int(paragraphs[paragraph].size()) - 1;
        CharacterOverrides style;
        style.indexEntry = QStringList{entry};
        if (!sortAs.isEmpty())
            style.indexSortAs = sortAs;
        file.styles[c] = style;
    };
    mark(3, "apple");
    mark(25, "banana");
    mark(20, "Aaron Zed", "Zed");

    Typesetter t;
    t.setFile(file);
    // The contents: each chapter's title and page number.
    QStringList labels;
    int indexPage = -1;
    QStringList indexWords;
    for (const Typesetter::PlacedLine &l : t.lines()) {
        if (l.paragraph == 0)
            for (const LineItem &item : l.line.items)
                if (item.kind == LineItem::Kind::Label && !item.text.isEmpty())
                    labels.append(item.text);
        if (l.paragraph == paragraphs.size() - 1) {
            if (indexPage < 0)
                indexPage = l.page;
            for (const LineItem &item : l.line.items)
                if (item.kind == LineItem::Kind::Label && !item.text.isEmpty())
                    indexWords.append(item.text);
        }
    }
    int chapterTwoPage = -1;
    for (const Typesetter::PlacedLine &l : t.lines())
        if (l.paragraph == 10 && l.isFirstOfParagraph)
            chapterTwoPage = l.page;
    QVERIFY2(labels.contains("Beginnings") && labels.contains("Middles"), qPrintable(labels.join(" ")));
    QVERIFY2(labels.contains("Index"), qPrintable(labels.join(" ")));      // the index is listed too
    QVERIFY(labels.contains(QString::number(chapterTwoPage + 1)));
    QVERIFY(!labels.contains("?"));
    // The index: a page of its own, its entries with their pages, in one column of
    // the page (it makes its own two).
    QVERIFY(indexPage > chapterTwoPage);
    QCOMPARE(t.columns(indexPage).count, 1);
    QVERIFY2(indexWords.contains("Index") && indexWords.contains("apple,") && indexWords.contains("banana,"),
             qPrintable(indexWords.join(" ")));
    // "Aaron Zed", sorted as "Zed": after banana, under Z.
    QVERIFY2(indexWords.indexOf("Aaron") > indexWords.indexOf("banana,")
                 && indexWords.indexOf("Z") >= 0 && indexWords.indexOf("Z") < indexWords.indexOf("Aaron"),
             qPrintable(indexWords.join(" ")));
}

// A logo in a chapter's title keeps its shape in the table of contents and in the
// running heads (its letters raised, lowered and kerned); LaTeX's small A is 70% of
// the type around it wherever that is. An unnumbered chapter is listed in the
// contents and sets the running head to its title.
void TestDocument::logosInTitles()
{
    TXFile file = loremDocument(80);
    const QString title = "The LATEX Way";                   // the logo's letters at 4..8
    file.text = "\n" + QString("Preface\n") + file.text.section('\n', 0, 29) + "\n" + title + "\n"
                + file.text.section('\n', 30);
    QStringList paragraphs = file.text.split('\n');
    file.paragraphs = QList<ParagraphStyle>(paragraphs.size());
    ParagraphOverrides contents, preface, chapter;
    contents.contents = true;
    preface.heading = HeadingStyle::firstSection;
    preface.unnumbered = true;
    chapter.heading = HeadingStyle::firstSection;
    file.paragraphs[0] = contents;
    file.paragraphs[1] = preface;
    const int chapterParagraph = 32;
    QCOMPARE(paragraphs[chapterParagraph], title);
    file.paragraphs[chapterParagraph] = chapter;
    file.settings.headers.parts[0] = HeadersFooters::leftMark;          // header, left
    file.styles = CharStyles(file.text.size());
    int start = 0;
    for (int p = 0; p < chapterParagraph; ++p)
        start += int(paragraphs[p].size()) + 1;
    CharacterOverrides small, lowered;
    small.relativeSize = 45875;                                     // 70%
    small.raise = 19408;
    lowered.raise = -15663;
    file.styles[start + 5] = small;                                 // the A
    file.styles[start + 7] = lowered;                               // the E

    Typesetter t;
    t.setFile(file);
    // The contents: the preface without a number, the chapter with its A small.
    QStringList words;
    bool smallA = false, loweredE = false;
    for (const Typesetter::PlacedLine &l : t.lines()) {
        if (l.paragraph != 0)
            continue;
        for (const LineItem &item : l.line.items) {
            words.append(item.text);
            if (item.text == "A" && item.builder && item.builder->spec().raise > 0)
                smallA = item.builder->spec().size < l.builder->spec().size;
            if (item.text == "E" && item.builder && item.builder->spec().raise < 0)
                loweredE = true;
        }
    }
    QVERIFY2(words.contains("Preface") && !words.contains("Preface1"), qPrintable(words.join("|")));
    QVERIFY2(smallA && loweredE, qPrintable(words.join("|")));
    // The running head on a page of the chapter after its first: its letters as items,
    // the A smaller and raised.
    int chapterPage = -1, prefacePage = -1;
    for (const Typesetter::PlacedLine &l : t.lines()) {
        if (l.paragraph == chapterParagraph && l.isFirstOfParagraph)
            chapterPage = l.page;
        if (l.paragraph == 1 && l.isFirstOfParagraph)
            prefacePage = l.page;
    }
    QVERIFY(chapterPage > 0 && t.pageCount() > chapterPage + 1);
    const QList<Typesetter::RunningPart> head = t.headersAndFooters(chapterPage + 1);
    QVERIFY(!head.isEmpty());
    QCOMPARE(head[0].text, QString("Chapter 1. ") + title);
    bool headA = false;
    for (const LineItem &item : head[0].items)
        if (item.text == "A" && item.builder)
            headA = item.builder->spec().raise > 0 && item.builder->spec().size < head[0].builder->spec().size;
    QVERIFY(headA);
    // The preface's pages: its title as the running head.
    const QList<Typesetter::RunningPart> prefaceHead = t.headersAndFooters(prefacePage + 1);
    QVERIFY(!prefaceHead.isEmpty());
    QCOMPARE(prefaceHead[0].text, QString("Preface"));

    // Bigger keeps the A at 70% of the size around it: sizeIn scales whatever size
    // the letter has.
    // (45875/65536 is 70% to within 0.0003%, a few sp at these sizes.)
    QVERIFY(qAbs(small.sizeIn(20 * 65536) - 14 * 65536) <= 8);
    small.fontSize = 10 * 65536;
    QVERIFY(qAbs(small.sizeIn(20 * 65536) - 7 * 65536) <= 8);
}

// A book's files each start a new page, as LaTeX's \include clears the page; only a
// chapter opens on a right page. So the back of a title page falls on page 2 (a left
// page), and the chapter after it on page 3.
void TestDocument::includedFiles()
{
    TXFile file;
    file.settings = DocumentSettings::standard();
    file.settings.mirrorMargins = true;
    file.settings.headers.twoSided = true;
    file.text = "Title\nPrinted in TX.\nBeginnings\nText.";
    ParagraphOverrides title, back, chapter;
    title.include = QString("title");
    back.include = QString("colophon");
    chapter.include = QString("chapter");
    chapter.heading = HeadingStyle::firstSection;
    file.paragraphs = {title, back, chapter, std::nullopt};
    Typesetter t;
    t.setFile(file);
    QHash<int, int> pageOf;
    for (const Typesetter::PlacedLine &l : t.lines())
        if (l.isFirstOfParagraph)
            pageOf.insert(l.paragraph, l.page);
    QCOMPARE(pageOf.value(0), 0);
    QCOMPARE(pageOf.value(1), 1);           // the left page beside the title
    QCOMPARE(pageOf.value(2), 2);           // the chapter: a right page
}

// File > Export as LaTeX: a chapter, a logo, LaTeX's special characters, a tie, a
// footnote, an index entry with a place in alphabetical order, and a displayed formula
// joined to the text around it.
void TestDocument::latexExport()
{
    QCOMPARE(LaTeXExport::escaped("a\\b{}^~#"), QString("a\\textbackslash{}b\\{\\}\\textasciicircum{}\\textasciitilde{}\\#"));
    QCOMPARE(LaTeXExport::points(12 * kSpPerPoint), QString("12pt"));
    QCOMPARE(LaTeXExport::points(943718), QString("14.4pt"));

    TXFile file;
    file.settings = DocumentSettings::standard();
    const QString display = QString(QChar(0xE007));
    file.text = "Intro\nThe TEX way costs $5 & 10% of_it." + QString(QChar(0x00A0)) + "Done"
                + QChar(0xE005) + QChar(0xE004) + "\n" + display + "\nAfter.";
    file.styles = CharStyles(file.text.size());
    const int t = int(file.text.indexOf("TEX"));
    CharacterOverrides tee, ee;
    tee.kern = -10924;
    ee.raise = -15663;
    ee.kern = -8192;
    file.styles[t] = tee;
    file.styles[t + 1] = ee;
    CharacterOverrides note, entry, math;
    note.footnote = std::make_shared<const Footnote>(Footnote{"A note.", {}});
    file.styles[file.text.indexOf(QChar(0xE005))] = note;
    entry.indexEntry = QStringList{"John Doe"};
    entry.indexSortAs = QString("Doe");
    file.styles[file.text.indexOf(QChar(0xE004))] = entry;
    const MathFormula formula = MathFormula::fromTeX("x^{2}", true);
    math.math = std::make_shared<const MathFormula>(formula);
    file.styles[file.text.indexOf(display)] = math;
    ParagraphOverrides chapter;
    chapter.heading = HeadingStyle::firstSection;
    file.paragraphs = {chapter};

    const QString tex = LaTeXExport::write(file);
    QVERIFY(tex.contains("]{report}"));
    QVERIFY(tex.contains("\\usepackage{imakeidx}"));
    QVERIFY(tex.contains("\\chapter{Intro}"));
    QVERIFY2(tex.contains("The \\TeX{} way costs \\$5 \\& 10\\% of\\_it.~Done\\footnote{A note.}\\index{Doe@John Doe}"),
             qPrintable(tex));
    QVERIFY(tex.contains("Done\\footnote{A note.}\\index{Doe@John Doe}\n\\[ " + formula.toTeX() + " \\]\nAfter."));
    QVERIFY(tex.endsWith("\\end{document}\n"));
}

// A paragraph marked plainPage (\thispagestyle{empty}) leaves the page it starts on
// without a header or footer, wherever that page falls; the export says so too.
void TestDocument::plainPageParagraph()
{
    TXFile file = loremDocument(2);
    file.settings.headers.parts[4] = HeadersFooters::pageNumberMark;  // footer, center
    ParagraphOverrides bare;
    bare.plainPage = true;
    bare.pageBreakBefore = PageBreak::LeaveSpace;
    file.paragraphs = {std::nullopt, bare};
    Typesetter t;
    t.setFile(file);
    QCOMPARE(t.pageCount(), 2);
    QVERIFY(!t.headersAndFooters(0).isEmpty());
    QVERIFY(t.headersAndFooters(1).isEmpty());
    QVERIFY(LaTeXExport::write(file).contains("\\newpage\n\\thispagestyle{empty}\nLorem"));
}

// A drop cap: the first letter large, sunk a line, the second line indented past it,
// and the rest of the first word in small capitals.
void TestDocument::dropCap()
{
    TXFile file = loremDocument(1);
    file.text = QString(file.text + " ").repeated(3).trimmed();
    ParagraphOverrides o;
    o.dropCapLines = 2;
    file.paragraphs = {o};
    Typesetter t;
    t.setFile(file);
    const auto &lines = t.lines();
    QVERIFY(lines.size() > 2);
    const LineItem &initial = lines[0].line.items.first();
    QCOMPARE(initial.kind, LineItem::Kind::DropCap);
    QCOMPARE(initial.text, QString("L"));
    QCOMPARE(initial.drop, file.settings.lineSpacing);
    QVERIFY(initial.builder->spec().size > file.settings.fontSize);
    QVERIFY(lines[0].line.items[1].builder && lines[0].line.items[1].builder->imitatesSmallCaps());   // "orem"
    QVERIFY(lines[1].line.items.first().x >= initial.width);       // the second line clears it
    QCOMPARE(lines[2].line.items.first().x, 0);                    // the third doesn't
}
