// The settings dialogs, driven as a user would, without showing them (the Swift TX's
// selfTestCustomSize).

#include "layout/Fonts.h"
#include "layout/LineLength.h"
#include "model/PaperSize.h"
#include "ui/DialogParts.h"
#include "ui/DocumentSettingsDialog.h"
#include "ui/ParagraphSettingsDialog.h"
#include "ui/CharacterSettingsDialog.h"
#include "ui/MagnificationPopup.h"
#include "ui/PageSettingsDialog.h"
#include "ui/HeadersFootersDialog.h"
#include "ui/HeadingStyleDialog.h"
#include "ui/FootnoteDialog.h"
#include "ui/HyphenationDialog.h"
#include "ui/ShortcutsPanel.h"
#include "ui/LicensesDialog.h"
#include <QListWidget>
#include <QTextBrowser>
#include <QMenu>
#include <QMenuBar>
#include <QTabBar>
#include "engine/Hyphenator.h"
#include <QTemporaryDir>
#include <QTextEdit>
#include <QCheckBox>
#include <QCheckBox>

#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSlider>
#include <QSpinBox>
#include <QTest>

class TestDialogs : public QObject
{
    Q_OBJECT

private:
    // Type into a box and leave it (Tab): what editingFinished reports.
    static void type(QLineEdit *box, const QString &text)
    {
        box->setText(text);
        emit box->editingFinished();
    }
    // Choose an item from a menu or list.
    static void choose(QComboBox *box, int index)
    {
        box->setCurrentIndex(index);
        emit box->activated(index);
    }

private slots:
    // TX's own fonts (TeX Gyre, Latin Modern), as the program loads them at launch.
    void initTestCase() { Fonts::registerBuiltIn(); }

    // In a region that uses inches (Letter paper) and one that uses millimetres (A4).
    void documentSettings_data()
    {
        QTest::addColumn<QString>("locale");
        QTest::newRow("inches") << "en_US";
        QTest::newRow("millimetres") << "de_DE";
    }

    void documentSettings()
    {
        QFETCH(QString, locale);           // Qt Test idiom: this row's value
        QLocale::setDefault(QLocale(locale));
        DocumentSettingsDialog dialog(DocumentSettings::standard(), "Words and more words");
        auto box = [&](const char *name) { return dialog.findChild<QLineEdit *>(name); };
        auto combo = [&](const char *name) { return dialog.findChild<QComboBox *>(name); };
        auto radio = [&](const char *name) { return dialog.findChild<DialogParts::RadioChoice *>(name); };
        const Unit unit = dialog.settings().displayUnit();

        // Typing a width while a standard paper is chosen switches to Custom.
        // (In millimetres, whatever the region: a bare 100 would be 100 inches where
        // the region uses inches, a page wider than tall.)
        type(box("width"), "100mm");
        QCOMPARE(dialog.settings().paperName, PaperSize::customName);
        QCOMPARE(combo("paper")->currentData().toString(), PaperSize::customName);
        QCOMPARE(dialog.settings().pageWidth, Length::toSp(100, Unit::mm));
        QCOMPARE(radio("orientation")->currentIndex(), 0);

        // Choosing A5 sets its size; Landscape swaps width and height.
        choose(combo("paper"), combo("paper")->findData("A5"));
        QCOMPARE(dialog.settings().pageWidth, PaperSize::named("A5")->width);
        radio("orientation")->button(1)->click();
        QCOMPARE(dialog.settings().pageWidth, PaperSize::named("A5")->height);
        QCOMPARE(dialog.settings().paperName, QString("A5"));

        // A custom size, then the font size, with and without a unit.
        choose(combo("paper"), combo("paper")->findData(PaperSize::customName));
        type(box("width"), "120");
        type(box("height"), "200");
        QCOMPARE(dialog.settings().pageWidth, Length::toSp(120, unit));
        QCOMPARE(box("width")->text(), QString("120"));
        QCOMPARE(radio("orientation")->currentIndex(), 0);     // taller than wide: portrait
        QVERIFY(DocumentSettingsDialog::problem(dialog.settings()).isEmpty());

        QLineEdit *size = combo("fontSize")->lineEdit();
        type(size, "12");
        QCOMPARE(dialog.settings().fontSize, Length::toSp(12, Unit::pt));
        type(size, "1pc");                                      // units are refused
        QCOMPARE(dialog.settings().fontSize, Length::toSp(12, Unit::pt));
        QCOMPARE(size->text(), QString("12"));
        type(size, "10,5");
        QCOMPARE(dialog.settings().fontSize, Length::toSp(10.5, Unit::pt));
        choose(combo("fontSize"), DialogParts::fontSizes().indexOf(24));
        QCOMPARE(dialog.settings().fontSize, Length::toSp(24, Unit::pt));

        // The line spacing follows the size at 1.2 times until it is chosen.
        QLineEdit *spacing = combo("lineSpacing")->lineEdit();
        QCOMPARE(spacing->text(), QString("28.8"));
        type(spacing, "30");
        type(size, "10");
        QCOMPARE(dialog.settings().lineSpacing, Length::toSp(30, Unit::pt));
        // The list offers multiples of the 10pt size: 1.5 times is 15pt (item 7).
        QCOMPARE(combo("lineSpacing")->itemText(7), QString("15"));
        choose(combo("lineSpacing"), 7);
        QCOMPARE(dialog.settings().lineSpacing, Length::toSp(15, Unit::pt));

        // The space between paragraphs: half the line spacing until chosen.
        QLineEdit *between = combo("paragraphSpacing")->lineEdit();
        type(between, "7.5");
        type(spacing, "20");
        QCOMPARE(dialog.settings().paragraphSpacing, Length::toSp(10, Unit::pt));
        type(between, "4");
        type(spacing, "12");
        QCOMPARE(dialog.settings().paragraphSpacing, Length::toSp(4, Unit::pt));
        type(between, "-1");
        QCOMPARE(dialog.settings().paragraphSpacing, Length::toSp(4, Unit::pt));

        // Indents: points, other units, and minus signs.
        type(box("firstLineIndent"), "20");
        type(box("hangingIndent"), "-1em");
        QCOMPARE(dialog.settings().firstLineIndent, Length::toSp(20, Unit::pt));
        QCOMPARE(dialog.settings().hangingIndent, -dialog.settings().fontSize);
        QCOMPARE(box("hangingIndent")->text(), "-" + Length::format(dialog.settings().fontSize, Unit::pt));

        // Columns, penalties and checkboxes.
        QVERIFY(!box("columnGap")->isEnabled());
        choose(combo("columns"), 1);
        QCOMPARE(dialog.settings().columns.count, 2);
        QVERIFY(box("columnGap")->isEnabled());
        choose(combo("widows"), 1);
        QCOMPARE(dialog.settings().widowPenalty, DocumentSettings::texWidowPenalty);

        // OK refuses margins that leave no room.
        type(box("left"), "70");
        type(box("right"), "70");
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Rejected));
        QVERIFY(!dialog.findChild<QLabel *>("error")->text().isEmpty());

        DocumentSettings zero = DocumentSettings::standard();
        zero.fontSize = 0;
        QVERIFY(!DocumentSettingsDialog::problem(zero).isEmpty());
        QCOMPARE(DialogParts::parsePoints(" 10,5 "), std::optional<double>(10.5));
        QVERIFY(!DialogParts::parsePoints("12pt"));
        QLocale::setDefault(QLocale::system());
    }

    void paragraphSettings()
    {
        DocumentSettings document = DocumentSettings::standard();
        document.fontSize = 10 * kSpPerPoint;
        document.lineSpacing = 12 * kSpPerPoint;
        ParagraphOverrides start;
        start.pageBreakBefore = PageBreak::FillPage;
        ParagraphSettingsDialog dialog(document, start, "Some words", 300 * kSpPerPoint);
        auto box = [&](const char *name) { return dialog.findChild<QLineEdit *>(name); };
        auto combo = [&](const char *name) { return dialog.findChild<QComboBox *>(name); };
        int changes = 0;
        ParagraphStyle last;
        connect(&dialog, &ParagraphSettingsDialog::changed, this, [&](const ParagraphStyle &s) {
            ++changes;
            last = s;
        });

        // Boxes start with the document's values, not bold.
        QLineEdit *size = combo("fontSize")->lineEdit();
        QCOMPARE(size->text(), QString("10"));
        QVERIFY(!size->font().bold());

        // A size of its own: bold, and a default line spacing follows it.
        type(size, "20");
        QVERIFY(changes >= 1);       // (the list may report the size too: 20 is in it)
        QCOMPARE(last->fontSize, std::optional<Scaled>(20 * kSpPerPoint));
        QCOMPARE(last->lineSpacing, std::optional<Scaled>(24 * kSpPerPoint));
        QVERIFY(size->font().bold());
        QCOMPARE(last->pageBreakBefore, std::optional<PageBreak>(PageBreak::FillPage));

        // Typing the document's value, or emptying the box, goes back to the document's.
        type(size, "10");
        QVERIFY(!last->fontSize);
        QVERIFY(!last->lineSpacing);
        type(box("leftIndent"), "2em");
        QCOMPARE(last->leftIndent, std::optional<Scaled>(20 * kSpPerPoint));
        type(box("leftIndent"), "");
        QVERIFY(!last->leftIndent);
        type(box("hfuzz"), "-3");                                // refused
        QVERIFY(!last->hfuzz);

        // Menus: alignment, sentences, drop cap, level.
        choose(combo("alignment"), 2);                           // the second choice
        QCOMPARE(last->alignment, std::optional<Alignment>(allAlignments()[1]));
        choose(combo("dropCap"), 2);
        QCOMPARE(last->dropCapLines, std::optional<int>(3));
        choose(combo("level"), 4);                               // Book: a chapter that says "Book"
        QCOMPARE(last->heading, std::optional<int>(4));
        QCOMPARE(last->book, std::optional<bool>(true));
        choose(combo("level"), 6);                               // a section (Book is entry 4)
        QCOMPARE(last->heading, std::optional<int>(5));
        QVERIFY(!last->book);

        // Use Document Settings keeps what the paragraph is (its break, drop cap, level).
        type(box("rightIndent"), "12");
        for (QPushButton *b : dialog.findChildren<QPushButton *>()) {
            if (b->text() == "Use Document Settings")
                b->click();
        }
        QVERIFY(!last->rightIndent && !last->alignment);
        QCOMPARE(last->dropCapLines, std::optional<int>(3));
        QCOMPARE(last->heading, std::optional<int>(5));

        // Cancel puts it back as it was.
        dialog.reject();
        QCOMPARE(last, ParagraphStyle(start));
    }

    void characterSettings()
    {
        // A stand-in for the page: the dialog asks, this changes, the dialog reads back.
        CharacterInfo info;
        info.fontName = "TeXGyreTermes-Regular";
        CharacterSettingsDialog dialog("Selected Characters", "paragraph", [&info] { return info; });
        connect(&dialog, &CharacterSettingsDialog::fontChanged, this,
                [&](const std::optional<QString> &name, std::optional<Scaled> size) {
                    if (name)
                        info.fontName = *name;
                    if (size) {
                        info.size = *size;
                        info.ownSize = true;
                    }
                });
        connect(&dialog, &CharacterSettingsDialog::styleChanged, this, [&](bool bold, bool italic) {
            info.bold = bold;
            info.italic = italic;
        });
        connect(&dialog, &CharacterSettingsDialog::decorationsChanged, this, [&](Caps caps, bool u, bool s) {
            info.caps = caps;
            info.underline = u;
            info.strikethrough = s;
        });
        auto combo = [&](const char *name) { return dialog.findChild<QComboBox *>(name); };

        QLineEdit *size = combo("fontSize")->lineEdit();
        QCOMPARE(size->text(), QString("10"));
        QVERIFY(!size->font().bold());
        type(size, "13.5");
        QCOMPARE(info.size, Length::toSp(13.5, Unit::pt));
        QVERIFY(size->font().bold());                     // its own size now
        type(size, "0");                                  // refused
        QCOMPARE(info.size, Length::toSp(13.5, Unit::pt));
        QCOMPARE(size->text(), QString("13.5"));

        choose(combo("style"), 3);
        QVERIFY(info.bold && info.italic);
        choose(combo("caps"), 1);
        QCOMPARE(info.caps, Caps::SmallCaps);
        dialog.findChild<QCheckBox *>("underline")->click();
        QVERIFY(info.underline && !info.strikethrough);

        // Kerning: shown only where someone listens. First the choice, Font's own or
        // Percentage; the percentage box only for Percentage.
        DialogParts::RadioChoice *kind = dialog.findChild<DialogParts::RadioChoice *>("kerningKind");
        QSpinBox *kerning = dialog.findChild<QSpinBox *>("kerning");
        QVERIFY(kind->isHidden() && kerning->isHidden());
        connect(&dialog, &CharacterSettingsDialog::kerningChanged, this, [&](int percent) { info.kerning = percent; });
        dialog.setKerningShown(true);
        QVERIFY(!kind->isHidden());
        QCOMPARE(kind->currentIndex(), 0);                // Font's own
        QVERIFY(kerning->isHidden());
        kind->button(1)->click();                         // Percentage: starts at 25%
        QCOMPARE(info.kerning, 25);
        QVERIFY(!kerning->isHidden());
        QCOMPARE(kerning->value(), 25);
        kerning->setValue(50);
        QCOMPARE(info.kerning, 50);
        kind->button(0)->click();                         // back to the font's own
        QCOMPARE(info.kerning, -1);
        QVERIFY(kerning->isHidden());
    }

    void magnificationPopup()
    {
        MagnificationPopup popup(0.1, 16);
        QList<double> chosen;
        connect(&popup, &MagnificationPopup::magnificationChosen, this, [&](double times) { chosen << times; });
        QSlider *slider = popup.findChild<QSlider *>("slider");
        QSpinBox *percent = popup.findChild<QSpinBox *>("percent");

        // Showing a size sends nothing back.
        popup.showMagnification(2);
        QVERIFY(chosen.isEmpty());
        QCOMPARE(percent->value(), 200);
        // Logarithmic: 10% at the left, 1600% at the right, each 1000 steps a doubling.
        QCOMPARE(slider->minimum(), 0);
        QCOMPARE(slider->maximum(), 7322);             // log2(160) = 7.322 doublings
        QCOMPARE(slider->value(), 4322);               // 200% is log2(20) = 4.322 doublings above 10%
        slider->setValue(5322);                        // one doubling more: 400%
        QCOMPARE(chosen.size(), 1);
        QCOMPARE(chosen.last(), 4.0);                  // a whole percentage
        QCOMPARE(percent->value(), 400);
        // Near 100% the slider settles on exactly 100%.
        slider->setValue(3340);
        QCOMPARE(chosen.last(), 1.0);
        // A typed percentage moves the slider.
        percent->setValue(800);
        QCOMPARE(chosen.last(), 8.0);
        QCOMPARE(slider->value(), 6322);
        // F3 in the panel: put it away and ask for the next view size.
        bool next = false;
        connect(&popup, &MagnificationPopup::nextViewSizeRequested, this, [&] { next = true; });
        popup.show();
        QTest::keyClick(percent, Qt::Key_F3);
        QVERIFY(next);
        QVERIFY(!popup.isVisible());
    }

    void pageSettings()
    {
        QLocale::setDefault(QLocale("de_DE"));             // millimetres
        DocumentSettings document = DocumentSettings::standard();
        document.pageColumns = {PageColumns{2, Columns{3, 12 * kSpPerPoint}}};
        PageSettingsDialog dialog(document, 2);
        auto box = [&](const char *name) { return dialog.findChild<QLineEdit *>(name); };
        auto combo = [&](const char *name) { return dialog.findChild<QComboBox *>(name); };
        std::optional<Margins> margins;
        std::optional<Columns> columns = Columns{3, 12 * kSpPerPoint};
        connect(&dialog, &PageSettingsDialog::marginsChanged, this, [&](const std::optional<Margins> &m) { margins = m; });
        connect(&dialog, &PageSettingsDialog::columnsChanged, this, [&](const std::optional<Columns> &c) { columns = c; });

        QCOMPARE(box("top")->text(), QString("25"));
        QVERIFY(!box("top")->font().bold());
        QCOMPARE(combo("columns")->currentIndex(), 3);    // its own 3 columns
        QVERIFY(box("gap")->font().bold());

        type(box("top"), "40");
        QVERIFY(margins);
        QCOMPARE(margins->top, Length::toSp(40, Unit::mm));
        QCOMPARE(margins->left, document.marginLeft);
        type(box("left"), "200");                          // no room left: refused
        QCOMPARE(margins->left, document.marginLeft);
        type(box("top"), "25");                            // the document's again
        QVERIFY(!margins);

        choose(combo("columns"), 0);                       // the document's
        QVERIFY(!columns);
        choose(combo("columns"), 2);
        QCOMPARE(columns->count, 2);

        dialog.reject();                                   // back as it was
        QCOMPARE(columns->count, 3);
        QVERIFY(!margins);
        QLocale::setDefault(QLocale::system());
    }

    // Best Line Length: margins for about 66 characters a line in the body font, in
    // the proportion the margins had; a larger font, longer lines.
    void bestLineLength()
    {
        QLocale::setDefault(QLocale("de_DE"));             // millimetres, A4
        DocumentSettings standard = DocumentSettings::standard();
        standard.marginLeft = Length::toSp(30, Unit::mm);  // 3 to 2
        standard.marginRight = Length::toSp(20, Unit::mm);
        DocumentSettingsDialog dialog(standard, "Words");
        auto best = dialog.findChild<QPushButton *>("bestLineLength");
        best->click();
        const DocumentSettings &s = dialog.settings();
        const Scaled average = LineLength::averageCharacter(s.fontName, s.fontSize);
        QVERIFY(average > 4 * kSpPerPoint && average < 5 * kSpPerPoint);   // Termes 10pt: ~4.5pt
        const double chars = LineLength::charactersPerLine(s.pageWidth - s.marginLeft - s.marginRight,
                                                           s.columns, average);
        QVERIFY2(std::abs(chars - 66) < 1, qPrintable(QString::number(chars)));
        QVERIFY(std::abs(double(s.marginLeft) / s.marginRight - 1.5) < 0.02);
        QCOMPARE(dialog.findChild<QLabel *>("lineLength")->text(), QString("About 66 characters a line"));
        const Scaled tenPoint = s.marginLeft;

        type(dialog.findChild<QComboBox *>("fontSize")->lineEdit(), "12");
        best->click();
        QVERIFY(dialog.settings().marginLeft < tenPoint);

        // Page Settings: this page's own margins, for its own two columns.
        DocumentSettings document = DocumentSettings::standard();
        document.pageColumns = {PageColumns{1, Columns{2, 18 * kSpPerPoint}}};
        PageSettingsDialog page(document, 1);
        std::optional<Margins> margins;
        connect(&page, &PageSettingsDialog::marginsChanged, this, [&](const std::optional<Margins> &m) { margins = m; });
        page.findChild<QPushButton *>("bestLineLength")->click();
        QVERIFY(margins);
        QCOMPARE(margins->top, document.marginTop);
        QCOMPARE(margins->left, margins->right);
        const double perColumn = LineLength::charactersPerLine(document.pageWidth - margins->left - margins->right,
                                                               Columns{2, 18 * kSpPerPoint}, average);
        QVERIFY2(std::abs(perColumn - 45) < 1, qPrintable(QString::number(perColumn)));
        QLocale::setDefault(QLocale::system());
    }

    // Help > About TX > Licenses: every entry shows its text, from the files built into TX.
    void licenses()
    {
        LicensesDialog dialog;
        auto *list = dialog.findChild<QListWidget *>("entries");
        auto *text = dialog.findChild<QTextBrowser *>("text");
        QVERIFY(list && text);
        QVERIFY(list->count() >= 6);
        QVERIFY(text->toPlainText().contains("Knuth"));               // the credits first
        const QStringList expected = {"", "GNU GENERAL PUBLIC LICENSE", "GNU LESSER GENERAL PUBLIC LICENSE",
                                      "HarfBuzz", "GUST Font License", "LaTeX Project Public License"};
        for (int row = 1; row < list->count(); ++row) {
            list->setCurrentRow(row);
            QVERIFY2(text->toPlainText().contains(expected.value(row), Qt::CaseInsensitive),
                     qPrintable(list->item(row)->text()));
        }
    }

    void headersAndFooters()
    {
        HeadersFooters start;
        start.parts[1] = "Title";
        HeadersFootersDialog dialog(start, DocumentSettings::defaultFontName, 10 * kSpPerPoint);
        auto box = [&](const char *name) { return dialog.findChild<QLineEdit *>(name); };
        auto combo = [&](const char *name) { return dialog.findChild<QComboBox *>(name); };
        QCOMPARE(box("headerCenter")->text(), QString("Title"));
        box("footerCenter")->setText("- \\thepage -");
        // Two-sided: the left pages start as the right ones, mirrored.
        box("headerRight")->setText("R");
        dialog.findChild<DialogParts::RadioChoice *>("sides")->button(1)->click();
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        const HeadersFooters &h = dialog.headers();
        QVERIFY(h.twoSided);
        QCOMPARE(h.parts[4], QString("- \\thepage -"));
        QCOMPARE(h.leftParts[0], QString("R"));
        QCOMPARE(h.leftParts[1], QString("Title"));

        // A starting page that isn't a number is refused.
        HeadersFootersDialog bad(start, DocumentSettings::defaultFontName, 10 * kSpPerPoint);
        bad.findChild<QLineEdit *>("firstPage")->setText("x");
        bad.accept();
        QCOMPARE(bad.result(), int(QDialog::Rejected));
    }

    void headingStyle()
    {
        // A section (level 5): alignment, spaces, unnumbered.
        HeadingStyleDialog dialog({}, 5, DocumentSettings::defaultFontName, 10 * kSpPerPoint, 12 * kSpPerPoint);
        auto box = [&](const char *name) { return dialog.findChild<QLineEdit *>(name); };
        QVERIFY(dialog.findChild<QLabel *>("type")->text().contains("Bold"));
        dialog.findChild<QComboBox *>("alignment")->setCurrentIndex(2);      // centered
        box("above")->setText("18");
        dialog.findChild<QCheckBox *>("numbered")->setChecked(false);
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Accepted));
        const HeadingStyle &h = dialog.headings()[4];
        QCOMPARE(h.alignment, std::optional<Alignment>(Alignment::Centered));
        QCOMPARE(h.spaceAbove, std::optional<Scaled>(18 * kSpPerPoint));
        QVERIFY(!h.spaceBelow);
        QCOMPARE(h.numbered, std::optional<bool>(false));
        QCOMPARE(dialog.headings().size(), HeadingStyle::levels);
    }

    // The footnote dialog: a note's text and its bold and italic, there and back; Bold
    // on a selection; TeX's quotes made curly; blank lines at the ends dropped.
    void footnoteDialog()
    {
        Footnote note;
        note.text = "A bold\nnote.";
        CharacterOverrides bold;
        bold.bold = true;
        note.styles = CharStyles(note.text.size());
        for (int i = 2; i < 6; ++i)
            note.styles[i] = bold;
        FootnoteDialog dialog("Footnote 1", &note, "TeXGyreTermes-Regular", FootnoteDialog::Kind::Footnote);
        QCOMPARE(dialog.footnote(), std::optional<Footnote>(note));

        // Italic on "note".
        QTextCursor cursor = dialog.textBox()->textCursor();
        cursor.setPosition(7);
        cursor.setPosition(11, QTextCursor::KeepAnchor);
        dialog.textBox()->setTextCursor(cursor);
        dialog.toggleItalic();
        const Footnote changed = *dialog.footnote();
        QCOMPARE(changed.text, note.text);
        QVERIFY(changed.styles[7] && changed.styles[7]->italic == true);
        QVERIFY(!changed.styles[11]);                          // the period
        QVERIFY(changed.styles[2]->bold == true);

        FootnoteDialog fresh("Insert Footnote", nullptr, "TeXGyreTermes-Regular", FootnoteDialog::Kind::Footnote);
        QVERIFY(!fresh.footnote());                            // nothing typed
        fresh.textBox()->setPlainText("\n``Quoted,'' it said. \n\n");
        QCOMPARE(fresh.footnote()->text, QString("“Quoted,” it said."));
        QVERIFY(fresh.footnote()->styles.isEmpty());

        // A logo's letters keep their raise, kern and size, in a note opened again and
        // in one inserted with the logo buttons; what is typed after it is plain.
        Footnote logo;
        logo.text = "In TX.";
        logo.styles = CharStyles(logo.text.size());
        CharacterOverrides tee, ex;
        tee.kern = -10924;
        ex.raise = -15663;
        logo.styles[3] = tee;
        logo.styles[4] = ex;
        FootnoteDialog again("Footnote 2", &logo, "TeXGyreTermes-Regular", FootnoteDialog::Kind::Footnote);
        QCOMPARE(again.footnote(), std::optional<Footnote>(logo));
        again.setLogoLetters([tee](const QString &) {
            CharacterOverrides small;
            small.relativeSize = 45875;
            small.raise = 19408;
            return QList<LogoLetter>{{'T', tee}, {'A', small}};
        });
        again.insertLogo("TX");
        QTest::keyClicks(again.textBox(), "!");
        const Footnote made = *again.footnote();
        QCOMPARE(made.text, QString("In TX.TA!"));
        QCOMPARE(made.styles[6]->kern.value_or(0), -10924);
        QCOMPARE(made.styles[7]->relativeSize.value_or(0), 45875);
        QCOMPARE(made.styles[7]->raise.value_or(0), 19408);
        QVERIFY(!made.styles[8]);                              // the "!" typed after it
    }

    // The Hyphenation dialog: TeX's hyphens shown; a click's hyphen saved as an
    // exception, in the user's file; Use TeX's Hyphenation takes it out again.
    void hyphenationDialog()
    {
        QTemporaryDir dir;
        const QString file = dir.filePath("exceptions.txt");
        Hyphenator hyphenator(Hyphenator::bundledSource(), file);
        QCOMPARE(hyphenator.hyphens("hyphenation"), QList<int>({2, 6}));
        HyphenationDialog dialog("hyphenation", hyphenator);
        QCOMPARE(dialog.picker()->places(), QList<int>({2, 6}));
        dialog.picker()->toggle(6);                         // hy-phenation
        dialog.picker()->toggle(1);                         // too near the start: refused
        dialog.picker()->toggle(9);                         // too near the end
        QCOMPARE(dialog.picker()->places(), QList<int>({2}));
        dialog.save();
        QCOMPARE(hyphenator.hyphens("hyphenation"), QList<int>({2}));
        QVERIFY(QFile::exists(file));
        Hyphenator again(Hyphenator::bundledSource(), file);   // read back from the file
        QCOMPARE(again.hyphens("Hyphenation"), QList<int>({2}));
        dialog.useTeX();
        QCOMPARE(hyphenator.hyphens("hyphenation"), QList<int>({2, 6}));
    }

    // Help > Show TX Shortcuts: the extras and the menus' keys, by tab and by search.
    void shortcutsPanel()
    {
        QMenuBar bar;
        QMenu *edit = bar.addMenu("&Edit");
        QMenu *find = edit->addMenu("Find");
        find->addAction("Find\u2026")->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_F));
        edit->addAction("No key");
        edit->addAction("Insert Footnote")->setShortcuts({QKeySequence(Qt::Key_F7), QKeySequence(Qt::Key_F9)});
        const QList<ShortcutSection> menus = Shortcuts::fromMenus(&bar);
        QCOMPARE(menus.size(), 1);
        QCOMPARE(menus[0].title, QString("Edit"));
        QCOMPARE(menus[0].shortcuts.size(), 2);                 // "No key" is left out
        QCOMPARE(menus[0].shortcuts[0].action, QString("Find > Find"));   // with its submenu's name
        QCOMPARE(menus[0].shortcuts[1].keys, QString("F7 or F9"));         // every key it has
        const ShortcutSection essentials = Shortcuts::essentials(menus);
        QCOMPARE(essentials.shortcuts.size(), 3);               // Find, Insert Footnote, F3
        QCOMPARE(essentials.shortcuts[1].action, QString("Insert Footnote"));

        ShortcutsPanel *panel = ShortcutsPanel::shared();
        panel->showPanel(&bar, Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier, Qt::ControlModifier);
        QCOMPARE(panel->tabs()->tabText(0), QString("Essentials"));
        QCOMPARE(panel->tabs()->tabText(1), QString("Typing"));
        QCOMPARE(panel->tabs()->tabText(panel->tabs()->count() - 1), QString("Edit"));
        QVERIFY(panel->shownText().contains("Insert Footnote"));
        panel->tabs()->setCurrentIndex(1);
        QVERIFY(panel->shownText().contains("En dash"));
        QVERIFY(!panel->shownText().contains("Footnote"));
        panel->searchBox()->setText("footnote");
        QVERIFY(panel->shownText().contains("Insert Footnote"));
        QVERIFY(panel->shownText().contains("Click a footnote"));
        QVERIFY(!panel->shownText().contains("En dash"));
        panel->searchBox()->setText("zzzz");
        QVERIFY(panel->shownText().contains("No shortcut matches."));
        panel->tabs()->setCurrentIndex(2);                      // a tab empties the search
        QVERIFY(panel->searchBox()->text().isEmpty());
        QVERIFY(panel->shownText().contains("Select as you move"));
        panel->hide();
    }
};

QTEST_MAIN(TestDialogs)
#include "test_dialogs.moc"
