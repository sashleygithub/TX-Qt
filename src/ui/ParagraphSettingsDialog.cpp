#include "ui/ParagraphSettingsDialog.h"

#include "layout/FontCatalog.h"
#include "ui/DialogParts.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include <cstdlib>

using namespace DialogParts;

namespace {

const QList<double> kLineSpacingFactors = {1, 1.1, 1.15, 1.2, 1.25, 1.3, 1.4, 1.5, 1.75, 2};
const QList<double> kSpaceAboveFactors = {0, 0.25, 0.5, 0.75, 1, 1.5, 2};

// What a paragraph keeps when its settings go back to the document's: the things it
// is or has (a page break, a drop cap, a heading level...), which aren't settings.
ParagraphOverrides thingsOnly(const ParagraphOverrides &o)
{
    ParagraphOverrides kept;
    kept.pageBreakBefore = o.pageBreakBefore;
    kept.dropCapLines = o.dropCapLines;
    kept.vfillBefore = o.vfillBefore;
    kept.vboxBefore = o.vboxBefore;
    kept.contents = o.contents;
    kept.printIndex = o.printIndex;
    kept.include = o.include;
    kept.included = o.included;
    kept.mainMatter = o.mainMatter;
    kept.plainPage = o.plainPage;
    kept.heading = o.heading;
    kept.unnumbered = o.unnumbered;
    kept.book = o.book;
    return kept;
}

// A value of the paragraph's own only where it differs from the document's.
// C++ idiom: a template is a function written once for any type T (Scaled, QString,
// bool, Alignment), where Objective-C would need one method per type, or id.
template <typename T>
std::optional<T> own(const T &value, const T &documentValue)
{
    if (value == documentValue)
        return std::nullopt;
    return value;
}

}  // namespace

ParagraphSettingsDialog::ParagraphSettingsDialog(const DocumentSettings &document, const ParagraphStyle &overrides,
                                                 const QString &paragraphText, Scaled hsize, QWidget *parent)
    : QDialog(parent), m_document(document), m_overrides(overrides.value_or(ParagraphOverrides())),
      m_original(m_overrides), m_text(paragraphText), m_hsize(hsize)
{
    setWindowTitle(tr("Paragraph Settings"));
    build();
    refresh();
}

ParagraphStyle ParagraphSettingsDialog::style() const
{
    if (m_overrides.isEmpty())
        return std::nullopt;
    return m_overrides;
}

DocumentSettings ParagraphSettingsDialog::effective() const
{
    return m_document.applying(style());
}

void ParagraphSettingsDialog::build()
{
    // Body Text, Heading 1-3, Book, Chapter ... Subsubsection: Book (a chapter that
    // reads "Book") is entry 4, so the levels from Chapter on are one entry down.
    QStringList names = HeadingStyle::names();
    names.insert(HeadingStyle::firstSection - 1, tr("Book"));
    m_level = popup("level", QStringList{tr("Body Text")} + names);
    connect(m_level, &QComboBox::activated, this, [this](int n) {
        const int book = HeadingStyle::firstSection;           // Book's entry
        const int level = n > book ? n - 1 : n;
        m_overrides.heading = level >= 1 ? std::optional<int>(level) : std::nullopt;
        m_overrides.book = n == book ? std::optional<bool>(true) : std::nullopt;
        if (!(level >= 1 && HeadingStyle::isSection(level)))
            m_overrides.unnumbered.reset();        // reset(): back to nothing (nil)
        apply();
    });
    m_unnumbered = new QCheckBox(tr("Unnumbered"));
    m_unnumbered->setObjectName("unnumbered");
    connect(m_unnumbered, &QCheckBox::clicked, this, [this](bool on) {
        m_overrides.unnumbered = on ? std::optional<bool>(true) : std::nullopt;
        apply();
    });

    m_fontName = new QLabel;
    m_fontName->setObjectName("fontName");
    auto *choose = new QPushButton(tr("Choose…"));
    choose->setAutoDefault(false);
    connect(choose, &QPushButton::clicked, this, [this] { chooseFont(); });

    m_fontSize = comboBox("fontSize");
    for (double size : fontSizes())
        m_fontSize->addItem(Length::formatNumber(size));
    connect(m_fontSize, &QComboBox::activated, this, [this](int index) {
        // (A box that matches an item of its list reports it as chosen when the
        // dialog closes: by then the choice no longer counts.)
        if (m_closing || index < 0)
            return;
        const Scaled size = Length::toSp(fontSizes()[index], Unit::pt);
        setFontSize(own(size, m_document.fontSize));
        apply();
    });
    m_lineSpacing = comboBox("lineSpacing");
    connect(m_lineSpacing, &QComboBox::activated, this, [this](int index) {
        if (m_closing || index < 0 || index >= m_lineSpacingChoices.size())
            return;
        m_overrides.lineSpacing = own(m_lineSpacingChoices[index], m_document.lineSpacing);
        apply();
    });
    m_spaceAbove = comboBox("spaceAbove");
    connect(m_spaceAbove, &QComboBox::activated, this, [this](int index) {
        if (m_closing || index < 0 || index >= m_spaceAboveChoices.size())
            return;
        m_overrides.paragraphSpacing = own(m_spaceAboveChoices[index], m_document.paragraphSpacing);
        apply();
    });

    m_alignment = popup("alignment", {});
    connect(m_alignment, &QComboBox::activated, this, [this](int n) {
        m_overrides.alignment = n >= 1 ? std::optional<Alignment>(allAlignments()[n - 1]) : std::nullopt;
        apply();
    });
    m_leftIndent = numberBox("leftIndent");
    m_rightIndent = numberBox("rightIndent");
    m_firstLineIndent = numberBox("firstLineIndent");
    m_hangingIndent = numberBox("hangingIndent");
    for (QLineEdit *box : {m_leftIndent, m_rightIndent, m_firstLineIndent, m_hangingIndent}) {
        connect(box, &QLineEdit::textEdited, this, [this] {
            const Indents typed = typedIndents();
            checkIndents(&typed);
        });
    }
    m_sentences = popup("sentences", {});
    connect(m_sentences, &QComboBox::activated, this, [this](int n) {
        if (n == 1)
            m_overrides.frenchSpacing = true;
        else if (n == 2)
            m_overrides.frenchSpacing = false;
        else
            m_overrides.frenchSpacing.reset();
        apply();
    });
    m_hfuzz = numberBox("hfuzz");
    m_pageBreak = popup("pageBreak", {tr("None"), tr("Leave space at the bottom of the page"),
                                      tr("Fill the page"), tr("Column break")});
    connect(m_pageBreak, &QComboBox::activated, this, [this](int n) {
        switch (n) {
        case 1:  m_overrides.pageBreakBefore = PageBreak::LeaveSpace; break;
        case 2:  m_overrides.pageBreakBefore = PageBreak::FillPage; break;
        case 3:  m_overrides.pageBreakBefore = PageBreak::Column; break;
        default: m_overrides.pageBreakBefore.reset(); break;
        }
        apply();
    });
    m_dropCap = popup("dropCap", {tr("None"), tr("2 lines"), tr("3 lines"), tr("4 lines"), tr("5 lines")});
    connect(m_dropCap, &QComboBox::activated, this, [this](int n) {
        m_overrides.dropCapLines = n >= 1 ? std::optional<int>(n + 1) : std::nullopt;
        apply();
    });

    // Every box is read back when the user leaves it (Tab, Return, a click elsewhere).
    for (QLineEdit *box : {m_leftIndent, m_rightIndent, m_firstLineIndent, m_hangingIndent, m_hfuzz,
                           m_fontSize->lineEdit(), m_lineSpacing->lineEdit(), m_spaceAbove->lineEdit()}) {
        connect(box, &QLineEdit::editingFinished, this, [this] {
            if (m_refreshing || m_closing)
                return;
            readBoxes();
            apply();
        });
    }

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(8);
    grid->setColumnStretch(3, 1);
    int row = 0;
    auto addRow = [&](const QString &title, QWidget *control, const QString &unit = {}) {
        if (!title.isEmpty())
            grid->addWidget(label(title), row, 0);
        if (!unit.isEmpty()) {
            grid->addWidget(control, row, 1);
            grid->addWidget(new QLabel(unit), row, 2);
        } else {
            grid->addWidget(control, row, 1, 1, 3, Qt::AlignLeft);
        }
        ++row;
    };
    const QString points = tr("points");
    addRow(tr("Style:"), m_level);
    addRow({}, m_unnumbered);
    auto *fontRow = new QHBoxLayout;
    fontRow->addWidget(m_fontName);
    fontRow->addWidget(choose);
    fontRow->addStretch();
    grid->addWidget(label(tr("Font:")), row, 0);
    grid->addLayout(fontRow, row++, 1, 1, 3);
    addRow(tr("Font size:"), m_fontSize, points);
    addRow(tr("Line spacing:"), m_lineSpacing, points);
    addRow(tr("Space above:"), m_spaceAbove, points);
    addRow(tr("Alignment:"), m_alignment);
    addRow(tr("Left indent:"), m_leftIndent, points);
    addRow(tr("Right indent:"), m_rightIndent, points);
    addRow(tr("First line indent:"), m_firstLineIndent, points);
    addRow(tr("Hanging indent:"), m_hangingIndent, points);
    addRow(tr("Sentences:"), m_sentences);
    addRow(tr("Ignore overfull:"), m_hfuzz, tr("points or less"));
    addRow(tr("Break before:"), m_pageBreak);
    addRow(tr("Drop cap:"), m_dropCap);

    auto *title = new QLabel(tr("This Paragraph"));
    setBold(title, true);
    m_warning = new QLabel;
    m_warning->setWordWrap(true);
    setRed(m_warning, true);
    // How the boxes work. In the dialog's own type (not small or gray), to be read.
    auto *hint = new QLabel(tr("Values in bold are this paragraph's own; the others come from "
                               "Document Settings. Type a new value to change it for this paragraph "
                               "only; empty a box to go back to the document's value."));
    hint->setWordWrap(true);
    hint->setMaximumWidth(380);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_reset = buttons->addButton(tr("Use Document Settings"), QDialogButtonBox::ResetRole);
    QPushButton *defaults = buttons->addButton(tr("Restore TX Defaults"), QDialogButtonBox::ResetRole);
    for (QPushButton *b : {m_reset, defaults})
        b->setAutoDefault(false);
    connect(m_reset, &QPushButton::clicked, this, [this] { useDocumentSettings(); });
    connect(defaults, &QPushButton::clicked, this, [this] { restoreDefaults(); });
    connect(buttons, &QDialogButtonBox::accepted, this, &ParagraphSettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &ParagraphSettingsDialog::reject);

    auto *stack = new QVBoxLayout(this);
    stack->setContentsMargins(24, 16, 24, 16);
    stack->setSpacing(12);
    stack->addWidget(title);
    stack->addLayout(grid);
    stack->addWidget(m_warning);
    stack->addWidget(hint);
    stack->addWidget(buttons);
}

void ParagraphSettingsDialog::showValue(QLineEdit *box, std::optional<Scaled> own, Scaled documentValue)
{
    box->setText(pt(own.value_or(documentValue)));
    setBold(box, own.has_value());
}

void ParagraphSettingsDialog::refresh()
{
    m_refreshing = true;
    const DocumentSettings e = effective();
    m_fontName->setText(displayName(e.fontName));
    setBold(m_fontName, m_overrides.fontName.has_value());

    showValue(m_fontSize->lineEdit(), m_overrides.fontSize, m_document.fontSize);
    // The lists: multiples of this paragraph's font size, and of its line spacing.
    m_lineSpacingChoices.clear();
    m_lineSpacing->clear();
    for (double factor : kLineSpacingFactors) {
        m_lineSpacingChoices.append(timesRounded(e.fontSize, factor));
        m_lineSpacing->addItem(pt(m_lineSpacingChoices.last()));
    }
    showValue(m_lineSpacing->lineEdit(), m_overrides.lineSpacing, m_document.lineSpacing);
    m_spaceAboveChoices.clear();
    m_spaceAbove->clear();
    for (double factor : kSpaceAboveFactors) {
        m_spaceAboveChoices.append(timesRounded(e.lineSpacing, factor));
        m_spaceAbove->addItem(pt(m_spaceAboveChoices.last()));
    }
    showValue(m_spaceAbove->lineEdit(), m_overrides.paragraphSpacing, m_document.paragraphSpacing);
    showValue(m_leftIndent, m_overrides.leftIndent, m_document.leftIndent);
    showValue(m_rightIndent, m_overrides.rightIndent, m_document.rightIndent);
    showValue(m_firstLineIndent, m_overrides.firstLineIndent, m_document.firstLineIndent);
    showValue(m_hangingIndent, m_overrides.hangingIndent, m_document.hangingIndent);
    showValue(m_hfuzz, m_overrides.hfuzz, m_document.hfuzz);

    // Alignment: the document's first, then each choice.
    m_alignment->clear();
    m_alignment->addItem(tr("Document’s: %1").arg(alignmentTitle(m_document.alignment)));
    for (Alignment a : allAlignments())
        m_alignment->addItem(alignmentTitle(a));
    m_alignment->setCurrentIndex(m_overrides.alignment ? int(allAlignments().indexOf(*m_overrides.alignment)) + 1 : 0);
    setBold(m_alignment, m_overrides.alignment.has_value());

    m_sentences->clear();
    m_sentences->addItems({m_document.frenchSpacing ? tr("Document’s: French spacing") : tr("Document’s: extra space"),
                           tr("French spacing"), tr("Extra space after sentences")});
    m_sentences->setCurrentIndex(m_overrides.frenchSpacing ? (*m_overrides.frenchSpacing ? 1 : 2) : 0);
    setBold(m_sentences, m_overrides.frenchSpacing.has_value());

    int pageBreak = 0;
    if (m_overrides.pageBreakBefore) {
        switch (*m_overrides.pageBreakBefore) {
        case PageBreak::LeaveSpace: pageBreak = 1; break;
        case PageBreak::FillPage:   pageBreak = 2; break;
        case PageBreak::Column:     pageBreak = 3; break;
        }
    }
    m_pageBreak->setCurrentIndex(pageBreak);
    m_dropCap->setCurrentIndex(std::max(0, m_overrides.dropCapLines.value_or(1) - 1));
    const int level = m_overrides.heading.value_or(0);
    const bool book = level == HeadingStyle::firstSection && m_overrides.book == true;
    m_level->setCurrentIndex(book || level < HeadingStyle::firstSection ? level : level + 1);
    const bool isSection = level > 0 && HeadingStyle::isSection(level);
    m_unnumbered->setEnabled(isSection);
    m_unnumbered->setChecked(isSection && m_overrides.unnumbered.value_or(false));
    m_reset->setEnabled(!(thingsOnly(m_overrides) == m_overrides));
    m_refreshing = false;
    checkIndents();
}

Indents ParagraphSettingsDialog::typedIndents() const
{
    const DocumentSettings e = effective();
    const double em = e.fontSize;
    auto typed = [em](QLineEdit *box, Scaled current) {
        return Length::parseSigned(box->text(), Unit::pt, em).value_or(current);
    };
    Indents indents;
    indents.left = typed(m_leftIndent, e.leftIndent);
    indents.right = typed(m_rightIndent, e.rightIndent);
    indents.firstLine = typed(m_firstLineIndent, e.firstLineIndent);
    indents.hanging = typed(m_hangingIndent, e.hangingIndent);
    return indents;
}

void ParagraphSettingsDialog::checkIndents(const Indents *typed)
{
    const DocumentSettings e = effective();
    Indents indents;
    if (typed) {
        indents = *typed;
    } else {
        indents.left = e.leftIndent;
        indents.right = e.rightIndent;
        indents.firstLine = e.firstLineIndent;
        indents.hanging = e.hangingIndent;
    }
    FontSpec spec;
    const FontFace face = FontCatalog::resolve(e.fontName);
    spec.family = face.family;
    spec.bold = face.bold;
    spec.italic = face.italic;
    spec.size = e.fontSize;
    spec.frenchSpacing = e.frenchSpacing;
    const LineBuilder::Widest words = LineBuilder(spec).widestUnbreakable(m_text);
    const Indents::TooNarrow trouble = indents.tooNarrow(m_hsize, words.any, words.first);
    setRed(m_leftIndent, trouble.sides);
    setRed(m_rightIndent, trouble.sides);
    setRed(m_firstLineIndent, trouble.firstLine);
    setRed(m_hangingIndent, trouble.hanging);
    const bool any = trouble.sides || trouble.firstLine || trouble.hanging;
    m_warning->setText(any ? indentWarning() : QString());
    m_warning->setVisible(any);
}

std::optional<Scaled> ParagraphSettingsDialog::read(QLineEdit *box, std::optional<Scaled> own, Scaled documentValue,
                                                    bool isIndent, bool mayBeZero, bool &bad) const
{
    const QString text = box->text().trimmed();
    if (text.isEmpty())
        return std::nullopt;                       // emptied: the document's value
    if (text == pt(own.value_or(documentValue)))
        return own;                                // unchanged: keep the exact value
    std::optional<Scaled> parsed;
    if (isIndent) {
        // Indents may have a unit (em is this paragraph's font size) and a minus sign.
        parsed = Length::parseSigned(text, Unit::pt, effective().fontSize);
        if (parsed && std::abs(*parsed) >= m_document.pageWidth)
            parsed.reset();
    } else if (const std::optional<double> points = parsePoints(text)) {
        if (*points >= 0 && *points < 2048 && (*points > 0 || mayBeZero))
            parsed = Length::toSp(*points, Unit::pt);
    }
    if (!parsed) {
        bad = true;
        return own;
    }
    return *parsed == documentValue ? std::nullopt : parsed;
}

void ParagraphSettingsDialog::readBoxes()
{
    bool bad = false;
    m_overrides.lineSpacing = read(m_lineSpacing->lineEdit(), m_overrides.lineSpacing, m_document.lineSpacing,
                                   false, false, bad);
    m_overrides.paragraphSpacing = read(m_spaceAbove->lineEdit(), m_overrides.paragraphSpacing,
                                        m_document.paragraphSpacing, false, true, bad);
    m_overrides.leftIndent = read(m_leftIndent, m_overrides.leftIndent, m_document.leftIndent, true, true, bad);
    m_overrides.rightIndent = read(m_rightIndent, m_overrides.rightIndent, m_document.rightIndent, true, true, bad);
    m_overrides.firstLineIndent = read(m_firstLineIndent, m_overrides.firstLineIndent, m_document.firstLineIndent,
                                       true, true, bad);
    m_overrides.hangingIndent = read(m_hangingIndent, m_overrides.hangingIndent, m_document.hangingIndent,
                                     true, true, bad);
    m_overrides.hfuzz = read(m_hfuzz, m_overrides.hfuzz, m_document.hfuzz, false, true, bad);
    // The font size last, so that it can bring a new default line spacing.
    setFontSize(read(m_fontSize->lineEdit(), m_overrides.fontSize, m_document.fontSize, false, false, bad));
    if (bad)
        QApplication::beep();
}

void ParagraphSettingsDialog::apply()
{
    refresh();
    emit changed(style());
}

// As in Document Settings: a line spacing still at its default (1.2 times the font
// size) follows a new size, so a large heading doesn't run into the line above.
void ParagraphSettingsDialog::setFontSize(std::optional<Scaled> size)
{
    if (m_overrides.fontSize == size)
        return;
    const DocumentSettings e = effective();
    if (e.lineSpacing == DocumentSettings::defaultLineSpacing(e.fontSize)) {
        const Scaled spacing = DocumentSettings::defaultLineSpacing(size.value_or(m_document.fontSize));
        m_overrides.lineSpacing = own(spacing, m_document.lineSpacing);
    }
    m_overrides.fontSize = size;
}

void ParagraphSettingsDialog::chooseFont()
{
    readBoxes();
    const DocumentSettings e = effective();
    QString name = e.fontName;
    Scaled size = e.fontSize;
    if (DialogParts::chooseFont(this, name, size)) {
        m_overrides.fontName = own(name, m_document.fontName);
        setFontSize(own(size, m_document.fontSize));
    }
    apply();
}

void ParagraphSettingsDialog::useDocumentSettings()
{
    m_overrides = thingsOnly(m_overrides);
    apply();
}

// TX's own defaults for this paragraph, whatever the document's: each setting where
// TX's default differs from the document's becomes the paragraph's own.
void ParagraphSettingsDialog::restoreDefaults()
{
    const DocumentSettings tx = DocumentSettings::standard();
    ParagraphOverrides o = thingsOnly(m_overrides);
    o.fontName = own(tx.fontName, m_document.fontName);
    o.fontSize = own(tx.fontSize, m_document.fontSize);
    o.lineSpacing = own(tx.lineSpacing, m_document.lineSpacing);
    o.paragraphSpacing = own(tx.paragraphSpacing, m_document.paragraphSpacing);
    o.frenchSpacing = own(tx.frenchSpacing, m_document.frenchSpacing);
    o.leftIndent = own(tx.leftIndent, m_document.leftIndent);
    o.rightIndent = own(tx.rightIndent, m_document.rightIndent);
    o.firstLineIndent = own(tx.firstLineIndent, m_document.firstLineIndent);
    o.hangingIndent = own(tx.hangingIndent, m_document.hangingIndent);
    o.alignment = own(tx.alignment, m_document.alignment);
    o.hfuzz = own(tx.hfuzz, m_document.hfuzz);
    m_overrides = o;
    apply();
}

void ParagraphSettingsDialog::accept()
{
    readBoxes();                       // a value still being typed counts
    m_closing = true;
    emit changed(style());
    QDialog::accept();
}

void ParagraphSettingsDialog::reject()
{
    m_closing = true;                  // closing mustn't read a half-typed value
    m_overrides = m_original;
    emit changed(style());
    QDialog::reject();
}
