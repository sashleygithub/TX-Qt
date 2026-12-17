// The Edit and Format menus' smaller commands: page and column breaks, fills, line
// breaks, vertical and horizontal spaces, the main matter's start, the logos, and
// raising, lowering and spacing letters. (PageCanvasView.swift's insert... and
// shiftCharacters.)

#include "ui/PageCanvas.h"

#include "engine/Units.h"
#include "model/TextEditor.h"
#include "ui/Document.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

// Something before the paragraph at the insertion point (a break, a fill, a space),
// splitting the paragraph there first, as TeX's \eject between two paragraphs.
void PageCanvas::paragraphCommand(const QString &title, const std::function<void(ParagraphOverrides &)> &change)
{
    edit(title, false, [&](TextEditor &e) {
        e.startParagraphHere(change);
        return true;
    });
}

void PageCanvas::insertPageBreak(PageBreak kind)
{
    paragraphCommand(kind == PageBreak::Column ? tr("Insert Column Break") : tr("Insert Page Break"),
                     [kind](ParagraphOverrides &o) { o.pageBreakBefore = kind; });
}

// Edit > Insert Vertical Fill: TeX's \vfill before the paragraph. The fill takes all
// the room left in the column; with two, the text between them is centered up and
// down, as on a title page.
void PageCanvas::insertVerticalFill()
{
    paragraphCommand(tr("Insert Vertical Fill"), [](ParagraphOverrides &o) { o.vfillBefore = true; });
}

// A special character typed at the insertion point: a fill (\hfill), a line break
// (\\), or a stretched one (\linebreak).
void PageCanvas::insertSpecial(char16_t character, const QString &title)
{
    edit(title, false, [character](TextEditor &e) {
        e.type(QString(QChar(character)));
        return true;
    });
}

// Ask for a length (points, or with a unit, as 1in or 2cm); false if cancelled.
bool PageCanvas::askLength(const QString &title, const QString &message, const QString &label, bool offerUnderline,
                           Scaled &length, bool &underline)
{
    QDialog dialog(window());
    dialog.setWindowTitle(title);
    auto *heading = new QLabel(title);
    QFont bold = heading->font();
    bold.setBold(true);
    heading->setFont(bold);
    auto *about = new QLabel(message);
    about->setWordWrap(true);
    about->setMinimumWidth(360);
    auto *field = new QLineEdit;
    field->setPlaceholderText("72");
    const bool changing = length > 0;              // a length already there, to change
    if (changing)
        field->setText(Length::format(length, Unit::pt));
    field->setAlignment(Qt::AlignRight);
    field->setMaximumWidth(100);
    QPalette palette = field->palette();        // a placeholder dark enough to read
    palette.setColor(QPalette::PlaceholderText, QColor(90, 90, 90));
    field->setPalette(palette);
    auto *row = new QHBoxLayout;
    row->addWidget(new QLabel(label));
    row->addWidget(field);
    row->addWidget(new QLabel(tr("points")));
    row->addStretch();
    auto *check = new QCheckBox(tr("Underline"));
    auto *buttons = new QDialogButtonBox;
    buttons->addButton(changing ? tr("Change") : tr("Insert"), QDialogButtonBox::AcceptRole)->setDefault(true);
    buttons->addButton(QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(heading);
    layout->addWidget(about);
    layout->addLayout(row);
    if (offerUnderline)
        layout->addWidget(check);
    else
        check->hide();
    layout->addWidget(buttons);
    field->setFocus();
    field->selectAll();
    if (dialog.exec() != QDialog::Accepted)
        return false;
    const QString text = field->text().trimmed();
    const std::optional<Scaled> sp = Length::parse(text.isEmpty() ? QStringLiteral("72") : text, Unit::pt);
    if (!sp || *sp <= 0) {
        QApplication::beep();
        return false;
    }
    length = *sp;
    underline = check->isChecked();
    return true;
}

// Edit > Insert Vertical Space…: TeX's \vbox to <height>{} before the paragraph: a
// fixed space that, being a box, stays at the top of a page, where glue would go.
// At the start of a paragraph that has one, it shows its height, to change.
void PageCanvas::insertVerticalSpace()
{
    Scaled height = 0;
    const int start = std::min(m_caret, m_anchor);
    if (m_caret == m_anchor && (start == 0 || m_file.text[start - 1] == '\n')) {
        const int paragraph = int(m_file.text.left(start).count('\n'));
        const ParagraphStyle o = m_file.paragraphs.value(paragraph);
        if (o && o->vboxBefore)
            height = *o->vboxBefore;
    }
    bool underline = false;
    if (!askLength(height > 0 ? tr("Change Vertical Space") : tr("Insert Vertical Space"),
                   tr("An empty box of a fixed height before the paragraph, as TeX’s \\vbox to 1in{}. It stays "
                      "even at the top of a page. Delete at the start of the paragraph removes it."),
                   tr("Height:"), false, height, underline))
        return;
    paragraphCommand(tr("Vertical Space"), [height](ParagraphOverrides &o) {
        o.vboxBefore = height;
        o.vfillBefore.reset();                     // a space where a fill was takes its place
    });
}

// Edit > Insert Horizontal Space…: TeX's \hbox to <width>{} at the insertion point,
// underlined if asked (a blank to write on, as in a form).
void PageCanvas::insertHorizontalSpace()
{
    Scaled width = 0;
    bool underline = false;
    if (!askLength(tr("Insert Horizontal Space"),
                   tr("An empty box of a fixed width in the line, as TeX’s \\hbox to 1in{}. The line never "
                      "stretches or shrinks it."),
                   tr("Width:"), true, width, underline))
        return;
    edit(tr("Insert Horizontal Space"), false, [&](TextEditor &e) {
        CharacterOverrides style = e.typingStyle().value_or(CharacterOverrides());
        style.boxWidth = width;
        if (underline)
            style.underline = true;
        e.setTypingStyle(style);
        e.type(QString(QChar(LineBuilder::hbox)));
        return true;
    });
}

// Edit > Start Main Matter Here: LaTeX's \mainmatter before the paragraph at the
// insertion point (or taken away again, if it has one). Only one paragraph has it.
void PageCanvas::toggleMainMatter()
{
    const int p = caretParagraph();
    const bool had = p < m_file.paragraphs.size() && m_file.paragraphs[p] && m_file.paragraphs[p]->mainMatter == true;
    edit(had ? tr("Remove Main Matter Start") : tr("Start Main Matter Here"), false,
         [had](TextEditor &e) { return e.setMainMatter(!had); });
}

// Edit > No Header or Footer on This Page: LaTeX's \thispagestyle{empty} on the
// paragraph at the insertion point, so the page it starts on prints bare wherever it
// falls (a colophon's page); or taken off again.
bool PageCanvas::isPlainPageHere() const
{
    const int p = caretParagraph();
    return p < m_file.paragraphs.size() && m_file.paragraphs[p] && m_file.paragraphs[p]->plainPage == true;
}

void PageCanvas::togglePlainPage()
{
    const bool had = isPlainPageHere();
    edit(had ? tr("Restore Header and Footer") : tr("No Header or Footer on This Page"), false,
         [had](TextEditor &e) {
             e.setPlainPage(!had);
             return true;
         });
}

// Format > Position: TeX's \raise, \lower and \kern for the selected characters (or
// what is typed next), a twentieth of an em at a time; and Reset.
void PageCanvas::shiftCharacters(int raise, int kern)
{
    const QString title = raise > 0 ? tr("Raise") : raise < 0 ? tr("Lower") : kern < 0 ? tr("Tighten") : tr("Loosen");
    changeStyles(title, [raise, kern](CharacterOverrides &o, int) {
        const Scaled step = 65536 / 20;          // a twentieth of an em
        if (raise != 0)
            o.raise = o.raise.value_or(0) + raise * step;
        if (kern != 0)
            o.kern = o.kern.value_or(0) + kern * step;
        if (o.raise == 0)
            o.raise.reset();
        if (o.kern == 0)
            o.kern.reset();
    });
}

void PageCanvas::resetPosition()
{
    changeStyles(tr("Reset Position and Spacing"), [](CharacterOverrides &o, int) {
        o.raise.reset();
        o.kern.reset();
    });
}

// Edit > Insert Logo: TeX, LaTeX and TX, as LaTeX's \TeX and \LaTeX macros set them,
// in the type at the insertion point:
//   \TeX    T\kern-.1667em\lower.5ex\hbox{E}\kern-.125emX
//   \LaTeX  L\kern-.36em, a small A raised to the top of the capitals, \kern-.15em\TeX
//   TX      T\kern-.1667em\lower.5ex\hbox{X}, as on TX's icon
QList<LogoLetter> PageCanvas::logoLetters(const QString &logo)
{
    const int at = std::max(m_caret, m_anchor);
    const LineBuilder *b = builderAt(std::max(0, at - 1));
    if (!b && !m_typesetter.lines().isEmpty())
        b = m_typesetter.lines()[lineOf(at)].builder.get();
    if (!b)
        return {};
    const Scaled size = b->spec().size;
    const Scaled em = 65536;
    auto ems = [size](Scaled sp) { return Scaled(qint64(sp) * 65536 / std::max(1, size)); };
    const Scaled ex = ems(b->shaper().xHeight());
    struct Letter {
        QChar ch;
        Scaled raise, kern;
        std::optional<Scaled> relativeSize;     // the small A: 70% of the letters around it
    };
    QList<Letter> letters;
    if (logo == "LaTeX") {
        const Scaled small = size * 7 / 10;          // LaTeX's \sf@size
        FontSpec smallSpec = b->spec();
        smallSpec.size = small;
        smallSpec.raise = smallSpec.kern = smallSpec.boxWidth = 0;
        const LineBuilderPtr smallBuilder = m_typesetter.builder(smallSpec);
        // The small A's top level with the capitals' (in ems of the small A).
        const Scaled lift = Scaled(qint64(b->shaper().capHeight() - smallBuilder->shaper().capHeight()) * 65536
                                   / std::max(1, small));
        letters.append({'L', 0, -em * 36 / 100, std::nullopt});
        letters.append({'A', lift, -em * 15 / 100 * 10 / 7, Scaled(em * 7 / 10)});
    }
    if (logo == "TX")
        letters += {{'T', 0, -em * 1667 / 10000, std::nullopt}, {'X', -ex / 2, 0, std::nullopt}};
    else
        letters += {{'T', 0, -em * 1667 / 10000, std::nullopt}, {'E', -ex / 2, -em * 125 / 1000, std::nullopt},
                    {'X', 0, 0, std::nullopt}};
    QList<LogoLetter> result;
    for (const Letter &letter : letters) {
        LogoLetter l;
        l.letter = letter.ch;
        if (letter.raise)
            l.style.raise = letter.raise;
        if (letter.kern)
            l.style.kern = letter.kern;
        l.style.relativeSize = letter.relativeSize;
        result.append(l);
    }
    return result;
}

void PageCanvas::insertLogo(const QString &logo)
{
    m_caret = m_anchor = std::max(m_caret, m_anchor);
    const QList<LogoLetter> letters = logoLetters(logo);
    if (letters.isEmpty())
        return;
    CharStyle before;                                // the settings typing had before the logo
    edit(tr("Insert Logo"), false, [&](TextEditor &e) {
        before = e.typingStyle();
        const CharacterOverrides base = before.value_or(CharacterOverrides());
        for (const LogoLetter &letter : letters) {
            CharacterOverrides style = base;
            style.raise = letter.style.raise;
            style.kern = letter.style.kern;
            if (letter.style.relativeSize)
                style.relativeSize = letter.style.relativeSize;
            e.setTypingStyle(style.isEmpty() ? CharStyle() : CharStyle(style));
            e.type(QString(letter.letter));
        }
        return true;
    });
    // What is typed next is not part of the logo: it has the settings typing had
    // before it, not its last letter's (the TX logo's X is lowered, and the text after
    // would be too). The insertion point stands outside the logo's closing brace.
    if (atClosingBrace()) {
        m_outsideBrace = true;
        m_typingStyle.emplace(before);           // set, even to "no settings"
    }
}

// Edit > Include Chapter File: the files' names as lines of a book's list.
void PageCanvas::insertLines(const QStringList &lines, const QString &title)
{
    edit(title, false, [&lines](TextEditor &e) {
        e.insertLines(lines);
        return true;
    });
}

// Format > Alignment: the paragraphs the selection touches (or the insertion point's).
void PageCanvas::setAlignment(Alignment alignment, const QString &title)
{
    edit(title, false, [alignment](TextEditor &e) { return e.setAlignment(alignment); });
}
