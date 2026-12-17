#include "ui/FootnoteDialog.h"

#include "layout/FontCatalog.h"
#include "model/TeXQuotes.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QShortcut>
#include <QTextBlock>
#include <QTextEdit>
#include <QVBoxLayout>

namespace {

// Where a format keeps a logo letter's settings (Qt leaves UserProperty and above to
// programs, as Cocoa lets you add your own attribute names).
enum { RaiseProperty = QTextFormat::UserProperty + 1, KernProperty, SizeProperty };

}  // namespace

FootnoteDialog::FootnoteDialog(const QString &title, const Footnote *note, const QString &fontName, Kind kind,
                               QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(title);
    const bool editing = note != nullptr;
    const QString ok = editing ? tr("OK") : tr("Insert");
    QString explanation = kind == Kind::Footnote
        ? tr("As LaTeX\u2019s \\footnote{\u2026}: the footnote goes at the foot of the column where its "
             "number falls, and a long one is continued at the foot of the next column or page.")
        : tr("As LaTeX\u2019s \\marginpar{\u2026}: the note goes in the margin beside the line where its mark "
             "falls (the outer margin in a two-sided document), in the footnote size.");
    // QKeySequence(...).toString(NativeText) spells the shortcut as this system does:
    // "⌘Return" on the Mac, "Ctrl+Return" elsewhere.
    const QString okKey = QKeySequence(Qt::CTRL | Qt::Key_Return).toString(QKeySequence::NativeText);
    explanation += " " + tr("Return starts a new paragraph; %1 is %2.").arg(okKey, ok);

    auto *heading = new QLabel(title);
    QFont bigger = heading->font();
    bigger.setBold(true);
    heading->setFont(bigger);
    auto *about = new QLabel(explanation);
    about->setWordWrap(true);

    m_text = new QTextEdit;
    m_text->setObjectName("noteText");
    m_text->setAcceptRichText(false);         // pasted text comes in plain; Bold and Italic are set here
    m_text->setTabChangesFocus(true);
    QFont font(FontCatalog::resolve(fontName).family);
    font.setPointSizeF(m_size);
    m_text->setFont(font);
    m_text->setMinimumSize(460, 170);
    if (note) {
        // The note, a run of characters at a time with the same bold and italic.
        QTextCursor cursor(m_text->document());
        for (int i = 0; i < note->text.size(); ++i) {
            const QChar c = note->text[i];
            if (c == '\n') {
                cursor.insertBlock();
                continue;
            }
            cursor.insertText(QString(c), formatFor(note->styles.value(i)));
        }
        m_text->moveCursor(QTextCursor::End);
        plainTyping();
    }
    connect(m_text, &QTextEdit::cursorPositionChanged, this, &FootnoteDialog::plainTyping);

    auto *bold = new QPushButton(tr("Bold"));
    QFont boldFont = bold->font();
    boldFont.setBold(true);
    bold->setFont(boldFont);
    bold->setAutoDefault(false);              // Return types a new paragraph, not this button
    auto *italic = new QPushButton(tr("Italic"));
    QFont italicFont = italic->font();
    italicFont.setItalic(true);
    italic->setFont(italicFont);
    italic->setAutoDefault(false);
    connect(bold, &QPushButton::clicked, this, &FootnoteDialog::toggleBold);
    connect(italic, &QPushButton::clicked, this, &FootnoteDialog::toggleItalic);
    // Ctrl+B and Ctrl+I in the dialog (Command on the Mac).
    // C++ idiom: `new QShortcut(..., this)` makes the dialog its parent, which frees it.
    connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_B), this), &QShortcut::activated, this,
            &FootnoteDialog::toggleBold);
    connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_I), this), &QShortcut::activated, this,
            &FootnoteDialog::toggleItalic);
    connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), this), &QShortcut::activated, this,
            &QDialog::accept);
    connect(new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Enter), this), &QShortcut::activated, this,
            &QDialog::accept);

    auto *buttons = new QDialogButtonBox;
    QPushButton *okButton = buttons->addButton(ok, QDialogButtonBox::AcceptRole);
    okButton->setAutoDefault(false);
    buttons->addButton(QDialogButtonBox::Cancel)->setAutoDefault(false);
    if (editing) {
        QPushButton *remove = buttons->addButton(kind == Kind::Footnote ? tr("Remove Footnote") : tr("Remove Note"),
                                                 QDialogButtonBox::DestructiveRole);
        remove->setAutoDefault(false);
        // C++ idiom: a lambda ([this] { ... }) is a block that captures `this`.
        connect(remove, &QPushButton::clicked, this, [this] { done(Removed); });
    }
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    // The logos (their keys come with setLogoLetters).
    m_logos = new QWidget;
    auto *logoRow = new QHBoxLayout(m_logos);
    logoRow->setContentsMargins(0, 0, 0, 0);
    for (const QString &name : {QString("TeX"), QString("LaTeX"), QString("TX")}) {
        auto *button = new QPushButton(name);
        button->setObjectName(name);
        button->setAutoDefault(false);
        connect(button, &QPushButton::clicked, this, [this, name] { insertLogo(name); });
        logoRow->addWidget(button);
    }
    m_logos->setVisible(false);

    auto *styleRow = new QHBoxLayout;
    styleRow->addWidget(bold);
    styleRow->addWidget(italic);
    styleRow->addSpacing(16);
    styleRow->addWidget(m_logos);
    styleRow->addStretch();
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(heading);
    layout->addWidget(about);
    layout->addWidget(m_text, 1);
    layout->addLayout(styleRow);
    layout->addWidget(buttons);
    m_text->setFocus();
}

void FootnoteDialog::setLogoLetters(const LogoMaker &maker, Qt::KeyboardModifiers keys)
{
    m_logoLetters = maker;
    m_logos->setVisible(bool(maker));
    if (!maker || keys == Qt::NoModifier)
        return;
    const QList<std::pair<QString, Qt::Key>> logos = {{"TeX", Qt::Key_T}, {"LaTeX", Qt::Key_L}, {"TX", Qt::Key_X}};
    for (const auto &[name, key] : logos) {   // C++17: the pair's two halves, named
        const QKeySequence sequence(keys | key);
        if (auto *button = m_logos->findChild<QPushButton *>(name))
            button->setToolTip(tr("The %1 logo (%2)").arg(name, sequence.toString(QKeySequence::NativeText)));
        connect(new QShortcut(sequence, this), &QShortcut::activated, this, [this, name] { insertLogo(name); });
    }
}

void FootnoteDialog::insertLogo(const QString &logo)
{
    if (!m_logoLetters)
        return;
    QTextCursor cursor = m_text->textCursor();
    const QTextCharFormat around = cursor.charFormat();     // the bold and italic it takes
    cursor.beginEditBlock();                                 // one step for Undo
    for (const LogoLetter &letter : m_logoLetters(logo)) {
        CharacterOverrides style = letter.style;
        if (around.fontWeight() >= QFont::Bold)
            style.bold = true;
        if (around.fontItalic())
            style.italic = true;
        cursor.insertText(QString(letter.letter), formatFor(style));
    }
    cursor.endEditBlock();
    m_text->setTextCursor(cursor);
    plainTyping();
    m_text->setFocus();
}

QTextCharFormat FootnoteDialog::formatFor(const CharStyle &style) const
{
    QTextCharFormat format;
    format.setFontWeight(style && style->bold.value_or(false) ? QFont::Bold : QFont::Normal);
    format.setFontItalic(style && style->italic.value_or(false));
    if (!style)
        return format;
    qreal size = m_size;
    if (style->relativeSize) {
        format.setProperty(SizeProperty, int(*style->relativeSize));
        size = m_size * *style->relativeSize / 65536.0;
        format.setFontPointSize(size);
    }
    if (style->raise) {
        format.setProperty(RaiseProperty, int(*style->raise));
        format.setBaselineOffset(*style->raise * 100.0 / 65536);       // in % of the type's height, near an em
    }
    if (style->kern) {
        format.setProperty(KernProperty, int(*style->kern));
        format.setFontLetterSpacingType(QFont::AbsoluteSpacing);
        format.setFontLetterSpacing(size * *style->kern / 65536.0);
    }
    return format;
}

void FootnoteDialog::plainTyping()
{
    // With a selection, setCurrentCharFormat would change the selected letters.
    if (m_text->textCursor().hasSelection())
        return;
    const QTextCharFormat current = m_text->currentCharFormat();
    if (!current.hasProperty(RaiseProperty) && !current.hasProperty(KernProperty) && !current.hasProperty(SizeProperty))
        return;
    CharacterOverrides style;
    if (current.fontWeight() >= QFont::Bold)
        style.bold = true;
    if (current.fontItalic())
        style.italic = true;
    m_text->setCurrentCharFormat(formatFor(style));
}

void FootnoteDialog::toggleBold()
{
    toggle(true);
}

void FootnoteDialog::toggleItalic()
{
    toggle(false);
}

// Bold (or italic) on for the selected words, or off if the first of them has it
// already; with nothing selected, for what is typed next.
void FootnoteDialog::toggle(bool bold)
{
    QTextCursor cursor = m_text->textCursor();
    QTextCharFormat first = cursor.charFormat();          // the character before the cursor
    if (cursor.hasSelection()) {
        QTextCursor start(m_text->document());
        start.setPosition(cursor.selectionStart() + 1);
        first = start.charFormat();
    }
    const bool on = bold ? first.fontWeight() < QFont::Bold : !first.fontItalic();
    QTextCharFormat change;
    if (bold)
        change.setFontWeight(on ? QFont::Bold : QFont::Normal);
    else
        change.setFontItalic(on);
    // mergeCurrentCharFormat changes the selection, or with none the typing.
    m_text->mergeCurrentCharFormat(change);
    m_text->setFocus();
}

std::optional<Footnote> FootnoteDialog::footnote() const
{
    QString text;
    CharStyles styles;
    // A QTextDocument is a list of blocks (paragraphs), each a list of fragments (runs
    // of characters with the same format), as an NSTextStorage's attribute runs.
    for (QTextBlock block = m_text->document()->begin(); block.isValid(); block = block.next()) {
        if (block != m_text->document()->begin()) {
            text += '\n';
            styles.append(std::nullopt);
        }
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            const QTextCharFormat format = fragment.charFormat();
            CharacterOverrides s;
            if (format.fontWeight() >= QFont::Bold)
                s.bold = true;
            if (format.fontItalic())
                s.italic = true;
            if (format.hasProperty(RaiseProperty))
                s.raise = format.intProperty(RaiseProperty);
            if (format.hasProperty(KernProperty))
                s.kern = format.intProperty(KernProperty);
            if (format.hasProperty(SizeProperty))
                s.relativeSize = format.intProperty(SizeProperty);
            const CharStyle style = s.isEmpty() ? CharStyle() : CharStyle(s);
            for (QChar c : fragment.text()) {
                // TX's own marks can't go in a note; a line separator is a new paragraph.
                if (c.unicode() >= 0xE000 && c.unicode() <= 0xE0FF)
                    continue;
                if (c == QChar(0x2028) || c == QChar(0x2029) || c == '\r')
                    c = '\n';
                text += c;
                styles.append(style);
            }
        }
    }
    // No blank lines or spaces at either end.
    auto blank = [](QChar c) { return c == '\n' || c == ' ' || c == '\t'; };
    while (!text.isEmpty() && blank(text.back())) {
        text.chop(1);
        styles.removeLast();
    }
    while (!text.isEmpty() && blank(text.front())) {
        text.remove(0, 1);
        styles.removeFirst();
    }
    if (text.isEmpty())
        return std::nullopt;
    TeXQuotes::convert(text, styles);
    bool any = false;
    for (const CharStyle &s : std::as_const(styles))
        any = any || s.has_value();
    Footnote note;
    note.text = text;
    if (any)
        note.styles = styles;
    return note;
}
