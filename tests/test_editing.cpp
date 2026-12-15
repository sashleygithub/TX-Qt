// Tests of editing: typing with TeX's rules, deleting, paragraphs and their settings.

#include "model/TextEditor.h"

#include <QTest>

class TestEditing : public QObject
{
    Q_OBJECT

private slots:
    void typing();
    void spaces();
    void spaceBeforeSpace();
    void dashesAndQuotes();
    void deleting();
    void paragraphs();
    void closingBrace();
    void styles();
    void paste();
    void pasteClipping();
    void headings();
    void characterSettings();
    void contents();
    void breaksAndMainMatter();
    void includeLines();
    void alignment();
};

namespace {

// Type `keys` into an empty document and return its text.
QString typed(const QString &keys)
{
    TXFile file;
    TextEditor e(file, 0, 0);
    e.type(keys);
    return file.text;
}

}  // namespace

void TestEditing::typing()
{
    TXFile file;
    file.text = "Hello world";
    TextEditor e(file, 5, 5);
    e.type(",");
    QCOMPARE(file.text, QString("Hello, world"));
    QCOMPARE(e.caret(), 6);
    // Typing replaces the selection.
    TextEditor f(file, 7, 12);
    f.type("there");
    QCOMPARE(file.text, QString("Hello, there"));
    QCOMPARE(f.caret(), 12);
    QVERIFY(!f.hasSelection());
}

void TestEditing::spaces()
{
    QCOMPARE(typed(" a  b"), QString("a b"));                   // no space first, none doubled
    QCOMPARE(typed("Mr.  Smith"), QString("Mr. Smith")); // a tie replaces the space
    QCOMPARE(typed("a\n b"), QString("a\nb"));                  // nor at a paragraph's start
    // Replacing a word keeps one space on each side.
    TXFile file;
    file.text = "one two three";
    TextEditor e(file, 4, 7);
    e.type("2");
    QCOMPARE(file.text, QString("one 2 three"));
    TextEditor d(file, 4, 6);
    d.deleteSelection();
    QCOMPARE(file.text, QString("one three"));
}

void TestEditing::spaceBeforeSpace()
{
    // " new word" typed at the end of "one", a keystroke at a time (the canvas keeps
    // spaceTyped between them, as here).
    TXFile file;
    file.text = "one two";
    int caret = 3;
    bool spaceTyped = false;
    for (QChar c : QString(" new word")) {
        TextEditor e(file, caret, caret);
        e.setSpaceTyped(spaceTyped);
        e.type(QString(c));
        caret = e.caret();
        spaceTyped = e.spaceTyped();
    }
    QCOMPARE(file.text, QString("one new word two"));
    QCOMPARE(caret, 12);

    // A space there and Delete: nothing changed, the insertion point back after "one".
    TXFile back;
    back.text = "one two";
    TextEditor e(back, 3, 3);
    e.type(" ");
    QCOMPARE(e.caret(), 4);
    QVERIFY(e.deleteBackward());
    QCOMPARE(back.text, QString("one two"));
    QCOMPARE(e.caret(), 3);
    e.type("x");
    QCOMPARE(back.text, QString("onex two"));
}

void TestEditing::dashesAndQuotes()
{
    QCOMPARE(typed("pages 1--9"), QString("pages 1–9"));
    QCOMPARE(typed("so---then"), QString("so—then"));
    QCOMPARE(typed("``Don't,'' `no'"), QString("“Don’t,” ‘no’"));
}

void TestEditing::deleting()
{
    TXFile file;
    file.text = "ab́c";                       // b with a combining accent
    TextEditor e(file, 3, 3);
    QVERIFY(e.deleteBackward());                   // the accent goes with its letter
    QCOMPARE(file.text, QString("ac"));
    QCOMPARE(e.caret(), 1);
    QVERIFY(e.deleteForward());
    QCOMPARE(file.text, QString("a"));
    QVERIFY(!e.deleteForward());
    TextEditor start(file, 0, 0);
    QVERIFY(!start.deleteBackward());
    // Deleting the word between two spaces leaves one.
    file.text = "one two three";
    TextEditor w(file, 7, 7);
    for (int i = 0; i < 3; ++i)
        w.deleteBackward();
    QCOMPARE(file.text, QString("one three"));
}

void TestEditing::paragraphs()
{
    TXFile file;
    file.text = "First paragraph";
    ParagraphOverrides big;
    big.fontSize = 20 * kSpPerPoint;
    big.pageBreakBefore = PageBreak::LeaveSpace;
    file.paragraphs = {big};
    TextEditor e(file, 5, 5);
    e.newParagraph();
    QCOMPARE(file.text, QString("First\nparagraph"));         // the space went
    QCOMPARE(file.paragraphs.size(), 2);
    QCOMPARE(file.paragraphs[1]->fontSize, 20 * kSpPerPoint);   // the new one has the size
    QVERIFY(!file.paragraphs[1]->pageBreakBefore);              // but not the page break
    QVERIFY(file.paragraphs[0]->pageBreakBefore);

    // Delete at the start of the second: its page break goes first, then the paragraphs join.
    file.paragraphs[1]->pageBreakBefore = PageBreak::Column;
    TextEditor d(file, 6, 6);
    QVERIFY(d.deleteBackward());
    QCOMPARE(file.text, QString("First\nparagraph"));
    QVERIFY(!file.paragraphs[1]->pageBreakBefore);
    QVERIFY(d.deleteBackward());
    QCOMPARE(file.text, QString("Firstparagraph"));
    QCOMPARE(file.paragraphs.size(), 1);

    // A vertical space goes before the page break, and one before the document's first
    // paragraph can be deleted too.
    file.text = "First\nparagraph";
    ParagraphOverrides spaced;
    spaced.pageBreakBefore = PageBreak::LeaveSpace;
    spaced.vboxBefore = 36 * kSpPerPoint;
    ParagraphOverrides filled;
    filled.vfillBefore = true;
    file.paragraphs = {filled, spaced};
    TextEditor v(file, 6, 6);
    QVERIFY(v.deleteBackward());
    QVERIFY(!file.paragraphs[1]->vboxBefore);
    QVERIFY(file.paragraphs[1]->pageBreakBefore);
    QCOMPARE(file.text, QString("First\nparagraph"));
    TextEditor top(file, 0, 0);
    QVERIFY(top.deleteBackward());
    QVERIFY(!file.paragraphs[0]);                    // nothing else: no settings left
    QVERIFY(!top.deleteBackward());                  // and then nothing to delete
}

// The end of an italic run has a closing brace: inside it, typing is italic; outside
// it (Right arrow, which sets no typing settings), typing is roman.
void TestEditing::closingBrace()
{
    TXFile file;
    file.text = "one two\nnext";
    CharacterOverrides italic;
    italic.italic = true;
    file.styles = {std::nullopt, std::nullopt, std::nullopt, std::nullopt, italic, italic, italic,
                   std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt};
    QVERIFY(TextEditor(file, 7, 7).atClosingBrace());     // after "two", at the paragraph's end
    QVERIFY(!TextEditor(file, 6, 6).atClosingBrace());    // inside the run
    QVERIFY(!TextEditor(file, 3, 3).atClosingBrace());    // before it: no settings before
    QVERIFY(!TextEditor(file, 4, 7).atClosingBrace());    // something selected
    TextEditor inside(file, 7, 7);
    inside.type("s");
    QVERIFY(file.styles[7] && file.styles[7]->italic == true);
    TextEditor outside(file, 8, 8);
    outside.setTypingStyle(std::nullopt);
    outside.type(" three");
    QCOMPARE(file.text, QString("one twos three\nnext"));
    for (int c = 8; c < 14; ++c)
        QVERIFY(!file.styles[c]);
    QVERIFY(!TextEditor(file, 14, 14).atClosingBrace());   // roman before: no brace
}

void TestEditing::styles()
{
    TXFile file;
    file.text = "ab";
    CharacterOverrides bold;
    bold.bold = true;
    file.styles = {bold, std::nullopt};
    TextEditor e(file, 1, 1);
    e.type("xy");                                  // after a bold letter: bold
    QCOMPARE(file.text, QString("axyb"));
    QCOMPARE(file.styles.size(), 4);
    QVERIFY(file.styles[1]->bold == true && file.styles[2]->bold == true);
    QVERIFY(!file.styles[3]);
    TextEditor d(file, 1, 3);
    d.deleteSelection();
    QCOMPARE(file.styles.size(), 2);
}

void TestEditing::paste()
{
    TXFile file;
    file.text = "ab";
    TextEditor e(file, 1, 1);
    e.paste("one\r\ntwo ``quoted''\n");
    QCOMPARE(file.text, QString("aone\ntwo “quoted”b"));
    QCOMPARE(e.caret(), int(file.text.size()) - 1);
    TextEditor s(file, 1, 4);
    QCOMPARE(s.selectedText(), QString("one"));
}

void TestEditing::pasteClipping()
{
    // A heading, then a paragraph with an italic word and a footnote.
    TXFile source;
    source.text = QString("Head\nan word") + QChar(0xE005) + " end";
    source.paragraphs = {ParagraphOverrides{}, std::nullopt};
    source.paragraphs[0]->heading = 4;
    source.styles.resize(source.text.size());
    CharacterOverrides italic;
    italic.italic = true;
    for (int k = 8; k < 12; ++k)                      // "word"
        source.styles[k] = italic;
    CharacterOverrides note;
    note.footnote = std::make_shared<const Footnote>();
    source.styles[12] = note;

    // Copied whole, the heading and the next paragraph through the footnote.
    const TextEditor copier(source, 0, 13);
    const TextEditor::Clipping clipping = copier.selectedClipping();
    QVERIFY(clipping.startsParagraph);
    const std::optional<TextEditor::Clipping> read = TextEditor::Clipping::fromBytes(clipping.toBytes());
    QVERIFY(read);
    QCOMPARE(read->piece.text, source.text.left(13));

    // Pasted at the start of a body paragraph: the heading stays a heading, the italic
    // italic and the footnote a footnote; the paragraph pasted into keeps its settings.
    TXFile target;
    target.text = "Body";
    target.paragraphs = {ParagraphOverrides{}};
    target.paragraphs[0]->alignment = Alignment::Centered;
    TextEditor e(target, 0, 0);
    e.pasteClipping(*read, false);
    QCOMPARE(target.text, QString("Head\nan word") + QChar(0xE005) + "Body");
    QCOMPARE(target.paragraphs.size(), 2);
    QCOMPARE(target.paragraphs[0]->heading, 4);
    QVERIFY(target.paragraphs[1]->alignment == Alignment::Centered);
    QVERIFY(target.styles[8] && target.styles[8]->italic == true);
    QVERIFY(target.styles[12] && target.styles[12]->footnote);
    QVERIFY(!target.styles[13]);                       // "Body" as it was

    // Part of a paragraph pasted into the middle of another: the words keep their
    // settings, the paragraph its own.
    TXFile middle;
    middle.text = "one two";
    TextEditor part(source, 8, 13);                    // "word" and the footnote
    TextEditor m(middle, 4, 4);
    m.pasteClipping(part.selectedClipping(), false);
    QCOMPARE(middle.text, QString("one word") + QChar(0xE005) + "two");
    QVERIFY(middle.paragraphs.isEmpty() || !middle.paragraphs[0]);
    QVERIFY(middle.styles[4]->italic == true && middle.styles[8]->footnote);

    // Matching the style: the words in the settings around them, the footnote kept,
    // and no heading made.
    TXFile bold;
    bold.text = "AB";
    CharacterOverrides b;
    b.bold = true;
    bold.styles = {b, b};
    TextEditor match(bold, 1, 1);
    match.pasteClipping(*read, true);
    QCOMPARE(bold.text, QString("AHead\nan word") + QChar(0xE005) + "B");
    QVERIFY(!bold.paragraphs[0] && !bold.paragraphs[1]);
    QVERIFY(bold.styles[9]->bold == true && !bold.styles[9]->italic);
    QVERIFY(bold.styles[13]->bold == true && bold.styles[13]->footnote);

    // Not TX's: no clipping.
    QVERIFY(!TextEditor::Clipping::fromBytes("plain words"));
}

void TestEditing::headings()
{
    TXFile file;
    file.text = "Title\nBody\nMore";
    TextEditor e(file, 2, 2);
    QCOMPARE(e.setHeading(4), QString("Chapter"));
    QCOMPARE(file.paragraphs.size(), 3);
    QCOMPARE(file.paragraphs[0]->heading, 4);
    QVERIFY(!file.paragraphs[1]);
    QVERIFY(e.toggleUnnumbered());
    QVERIFY(file.paragraphs[0]->unnumbered == true);
    QCOMPARE(e.setHeading(4), QString("Body Text"));     // again: back to body text
    QVERIFY(!file.paragraphs[0]);
    TextEditor both(file, 7, 12);                        // a selection over two paragraphs
    both.setHeading(5);
    QCOMPARE(file.paragraphs[1]->heading, 5);
    QCOMPARE(file.paragraphs[2]->heading, 5);
    TextEditor body(file, 0, 0);
    QVERIFY(!body.toggleUnnumbered());                   // not a section

    // Book: a chapter-rank heading that says "Book"; Chapter over it drops the flag.
    TextEditor book(file, 0, 0);
    QCOMPARE(book.setHeading(HeadingStyle::bookLevel), QString("Book"));
    QCOMPARE(file.paragraphs[0]->heading, HeadingStyle::firstSection);
    QVERIFY(file.paragraphs[0]->book == true);
    QCOMPARE(book.setHeading(4), QString("Chapter"));
    QVERIFY(!file.paragraphs[0]->book);
    book.setHeading(HeadingStyle::bookLevel);
    QCOMPARE(book.setHeading(HeadingStyle::bookLevel), QString("Body Text"));  // again
    QVERIFY(!file.paragraphs[0]);
}

void TestEditing::characterSettings()
{
    TXFile file;
    file.text = "one two\nthree";
    TextEditor none(file, 2, 2);
    QVERIFY(!none.changeStyles([](CharacterOverrides &, int) {}));
    TextEditor e(file, 4, 11);                   // "two\nthr"
    QVERIFY(e.changeStyles([](CharacterOverrides &o, int) { o.bold = true; }));
    QCOMPARE(file.styles.size(), file.text.size());
    QVERIFY(!file.styles[3]);
    QVERIFY(file.styles[4]->bold == true);
    QVERIFY(!file.styles[7]);                    // the end of the paragraph has none
    QVERIFY(file.styles[10]->bold == true);
    // Taken off again: no styles left at all.
    e.changeStyles([](CharacterOverrides &o, int) { o.bold.reset(); });
    QVERIFY(file.styles.isEmpty());
    // A typing style set with nothing selected goes on what is typed.
    CharacterOverrides italic;
    italic.italic = true;
    TextEditor t(file, 3, 3);
    t.setTypingStyle(italic);
    t.type("x");
    QCOMPARE(file.text, QString("onex two\nthree"));
    QVERIFY(file.styles[3]->italic == true);
    QVERIFY(!file.styles[2]);
}

// Insert Table of Contents: an empty paragraph of its own; typing there goes into a
// new paragraph above it; Delete after it takes it out.
void TestEditing::contents()
{
    TXFile file;
    file.text = "Title\nBody";
    ParagraphOverrides chapter;
    chapter.heading = HeadingStyle::firstSection;
    file.paragraphs = {std::nullopt, chapter};
    TextEditor e(file, 6, 6);                   // at the start of "Body"
    QVERIFY(e.insertContents(false));
    QCOMPARE(file.text, QString("Title\n\nBody"));
    QVERIFY(e.isContents(1));
    QCOMPARE(file.paragraphs[2], ParagraphStyle(chapter));     // the chapter stays a chapter
    QCOMPARE(e.caret(), 7);
    QVERIFY(!e.insertContents(false));          // only one
    e.select(6, 6);                             // in the table of contents
    e.type("X");
    QCOMPARE(file.text, QString("Title\nX\n\nBody"));
    QVERIFY(!e.isContents(1) && e.isContents(2));
    e.select(9, 9);                             // after it
    QVERIFY(e.deleteBackward());
    QCOMPARE(file.text, QString("Title\nX\nBody"));
    QCOMPARE(file.paragraphs[2], ParagraphStyle(chapter));
}

QTEST_MAIN(TestEditing)
#include "test_editing.moc"

// Edit > Insert Page Break and Start Main Matter Here.
void TestEditing::breaksAndMainMatter()
{
    TXFile file;
    file.text = "One two";
    TextEditor e(file, 3, 3);                   // after "One"
    e.startParagraphHere([](ParagraphOverrides &o) { o.pageBreakBefore = PageBreak::LeaveSpace; });
    QCOMPARE(file.text, QString("One\ntwo"));
    QCOMPARE(file.paragraphs.size(), 2);
    QVERIFY(file.paragraphs[1] && file.paragraphs[1]->pageBreakBefore == PageBreak::LeaveSpace);
    // At a paragraph's start, nothing is split.
    TextEditor f(file, 4, 4);
    f.startParagraphHere([](ParagraphOverrides &o) { o.vfillBefore = true; });
    QCOMPARE(file.text, QString("One\ntwo"));
    QVERIFY(file.paragraphs[1]->vfillBefore == true);
    // Main matter: on one paragraph only.
    TextEditor g(file, 0, 0);
    QVERIFY(g.setMainMatter(true));
    TextEditor h(file, 5, 5);
    QVERIFY(h.setMainMatter(true));
    QVERIFY(!file.paragraphs[0]);
    QVERIFY(file.paragraphs[1]->mainMatter == true);
}

// Edit > Include Chapter File: names as lines of the list, typed as they are.
void TestEditing::includeLines()
{
    TXFile file;
    file.text = "\\tableofcontents\nintro";
    TextEditor e(file, 19, 19);                 // in the middle of "intro", after "in"
    e.insertLines({"don't--stop.tx", "two.tx"});
    QCOMPARE(file.text, QString("\\tableofcontents\nin\ndon't--stop.tx\ntwo.tx\ntro"));
}

// Format > Alignment: the paragraphs the selection touches; the document's own
// alignment takes the override away.
void TestEditing::alignment()
{
    TXFile file;
    file.text = "One\nTwo\nThree";
    file.settings.alignment = Alignment::Justified;
    TextEditor e(file, 1, 5);                   // from "One" into "Two"
    QVERIFY(e.setAlignment(Alignment::Centered));
    QVERIFY(file.paragraphs[0]->alignment == Alignment::Centered);
    QVERIFY(file.paragraphs[1]->alignment == Alignment::Centered);
    QVERIFY(!file.paragraphs.value(2));
    QVERIFY(!e.setAlignment(Alignment::Centered));         // nothing more to change
    QVERIFY(e.setAlignment(Alignment::Justified));
    QVERIFY(!file.paragraphs[0] && !file.paragraphs[1]);
}
