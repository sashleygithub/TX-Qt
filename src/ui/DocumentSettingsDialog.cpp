#include "ui/DocumentSettingsDialog.h"

#include "layout/FontCatalog.h"
#include "model/PaperSize.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardItemModel>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

const QList<double> kLineSpacingFactors = {1, 1.1, 1.15, 1.2, 1.25, 1.3, 1.4, 1.5, 1.75, 2};
const QList<double> kParagraphSpacingFactors = {0, 0.25, 0.5, 0.75, 1};
const Scaled kLargest = 2048 * kSpPerPoint;       // TeX refuses fonts of 2048pt or more

const QString kIndentWarning = QObject::tr(
    "Some words won't fit between these indents: those lines will stick out past the right margin.");

QString pt(Scaled value)
{
    return Length::format(value, Unit::pt);
}

// A multiple of a length in points, rounded to 0.01pt (for the lists of choices).
Scaled timesRounded(Scaled length, double factor)
{
    const double points = std::round(Length::fromSp(length, Unit::pt) * factor * 100) / 100;
    return Length::toSp(points, Unit::pt);
}

// Which item of a widows/orphans/hyphens menu a penalty is: 0 Allow, 1 Discourage,
// 2 Prevent.
int choiceFor(int penalty)
{
    if (penalty <= 0)
        return 0;
    return penalty >= DocumentSettings::preventPenalty ? 2 : 1;
}

// The penalty for a menu item, with TeX's own value for Discourage.
int penaltyFor(int choice, int tex)
{
    switch (choice) {
    case 0:  return 0;
    case 2:  return DocumentSettings::preventPenalty;
    default: return tex;
    }
}

// How a font's PostScript name is shown: "TeX Gyre Termes Bold". A font this
// computer doesn't have says which look-alike stands in for it.
QString fontDisplayName(const QString &postScriptName)
{
    const FontFace face = FontCatalog::resolve(postScriptName);
    QString name = face.family;
    if (face.bold)
        name += QObject::tr(" Bold");
    if (face.italic)
        name += QObject::tr(" Italic");
    if (face.substituted)
        return QObject::tr("%1 (not installed: %2 is used)").arg(postScriptName, name);
    return name;
}

// A number box: right-aligned, as wide as the Swift TX's (90 points).
QLineEdit *numberBox(const QString &name)
{
    auto *box = new QLineEdit;     // `auto` lets the compiler write the type (QLineEdit *)
    box->setObjectName(name);      // tests and accessibility find a control by its name
    box->setAlignment(Qt::AlignRight);
    box->setFixedWidth(100);
    return box;
}

// A box with a drop-down list of suggestions that also takes any number typed
// (NSComboBox in the Swift TX).
QComboBox *comboBox(const QString &name)
{
    auto *box = new QComboBox;
    box->setObjectName(name);
    box->setEditable(true);
    box->setInsertPolicy(QComboBox::NoInsert);     // typing doesn't add to the list
    box->lineEdit()->setAlignment(Qt::AlignRight);
    box->setFixedWidth(100);
    return box;
}

QComboBox *popup(const QString &name, const QStringList &items)
{
    auto *box = new QComboBox;
    box->setObjectName(name);
    box->addItems(items);
    return box;
}

// A row's label, right-aligned against its control as in Mac dialogs.
QLabel *label(const QString &text)
{
    auto *l = new QLabel(text);
    l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return l;
}

}  // namespace

const QList<double> &DocumentSettingsDialog::standardFontSizes()
{
    // C++ idiom: a `static` local is made once, the first time through (like a C
    // static, but it may be built by code).
    static const QList<double> sizes = {6, 7, 8, 9, 10, 11, 12, 13, 14, 16, 18, 20, 24, 28, 32, 36, 48, 60, 72};
    return sizes;
}

std::optional<double> DocumentSettingsDialog::parsePoints(const QString &text)
{
    QString s = text.trimmed();
    s.replace(',', '.');
    bool ok = false;
    const double value = s.toDouble(&ok);    // ok is false for "12pt" or "": no units here
    if (!ok || !std::isfinite(value))
        return std::nullopt;
    return value;
}

DocumentSettingsDialog::DocumentSettingsDialog(const DocumentSettings &settings, const QString &text,
                                               QWidget *parent)
    : QDialog(parent), m_settings(settings), m_text(text)
{
    setWindowTitle(tr("Document Settings"));
    build();
    loadControls();
    m_paper->setFocus();
}

void DocumentSettingsDialog::build()
{
    // Paper: a heading, then the sizes, for each region; then Custom. A heading is an
    // item that can't be chosen. Each size carries its name as the item's data (as
    // representedObject does in Cocoa).
    m_paper = popup("paper", {});
    auto *model = qobject_cast<QStandardItemModel *>(m_paper->model());
    auto addHeading = [&](const QString &title) {
        m_paper->addItem(title);
        model->item(m_paper->count() - 1)->setFlags(Qt::NoItemFlags);
    };
    auto addSizes = [&](const QList<PaperSize> &sizes) {
        for (const PaperSize &size : sizes) {
            const QString title = QString("%1  (%2 × %3 mm)")
                                      .arg(size.name, Length::format(size.width, Unit::mm),
                                           Length::format(size.height, Unit::mm));
            m_paper->addItem(title, size.name);
        }
    };
    addHeading(tr("European"));
    addSizes(PaperSize::european());
    m_paper->insertSeparator(m_paper->count());
    addHeading(tr("American"));
    addSizes(PaperSize::american());
    m_paper->insertSeparator(m_paper->count());
    m_paper->addItem(tr("Custom"), PaperSize::customName);
    // Qt idiom: connect() ties a signal (activated: the user chose an item) to a
    // lambda; capturing `this` lets it call back into the dialog, as a target and
    // action would in Cocoa.
    connect(m_paper, &QComboBox::activated, this, [this] { paperChanged(); });

    m_orientation = popup("orientation", {tr("Portrait"), tr("Landscape")});
    connect(m_orientation, &QComboBox::activated, this, [this] { orientationChanged(); });

    const char *fieldNames[FieldCount] = {"width", "height", "top", "bottom", "left", "right"};
    for (int f = 0; f < FieldCount; ++f) {
        m_fields[f] = numberBox(fieldNames[f]);
        m_units[f] = new QLabel;
    }

    m_mirror = new QCheckBox(tr("Mirror on left pages (book: left = inner)"));
    m_mirror->setObjectName("mirror");
    connect(m_mirror, &QCheckBox::toggled, this, [this](bool on) { m_settings.mirrorMargins = on; });
    m_openRight = new QCheckBox(tr("Chapters open on right pages (two-sided)"));
    m_openRight->setObjectName("openRight");
    m_openRight->setToolTip(tr("As the Chicago Manual of Style has it: a blank left page before an opening that would fall on one"));
    connect(m_openRight, &QCheckBox::toggled, this, [this](bool on) { m_settings.openAnyPage = !on; });

    m_columns = popup("columns", {"1", "2", "3", "4", "5", "6"});
    connect(m_columns, &QComboBox::activated, this, [this](int index) {
        m_settings.columns.count = index + 1;
        m_columnGap->setEnabled(m_settings.columns.count > 1);
    });
    m_columnGap = numberBox("columnGap");

    // The body font: its name, and Choose… for the system's font dialog.
    m_fontName = new QLabel;
    m_fontName->setObjectName("fontName");
    auto *choose = new QPushButton(tr("Choose…"));
    choose->setAutoDefault(false);     // Return still means OK
    connect(choose, &QPushButton::clicked, this, [this] { chooseFont(); });

    m_fontSize = comboBox("fontSize");
    for (double size : standardFontSizes())
        m_fontSize->addItem(Length::formatNumber(size));
    m_fontSize->setMaxVisibleItems(12);
    connect(m_fontSize, &QComboBox::activated, this, [this](int index) {
        if (index < 0)
            return;
        setFontSize(Length::toSp(standardFontSizes()[index], Unit::pt));
        refreshFields();
    });
    m_lineSpacing = comboBox("lineSpacing");
    connect(m_lineSpacing, &QComboBox::activated, this, [this](int index) {
        if (index < 0 || index >= m_lineSpacingChoices.size())
            return;
        setLineSpacing(m_lineSpacingChoices[index]);
        refreshFields();
    });
    m_paragraphSpacing = comboBox("paragraphSpacing");
    connect(m_paragraphSpacing, &QComboBox::activated, this, [this](int index) {
        if (index < 0 || index >= m_paragraphSpacingChoices.size())
            return;
        m_settings.paragraphSpacing = m_paragraphSpacingChoices[index];
        refreshFields();
    });

    m_alignment = popup("alignment", {});
    for (Alignment a : allAlignments())
        m_alignment->addItem(alignmentTitle(a));
    connect(m_alignment, &QComboBox::activated, this, [this](int index) {
        m_settings.alignment = allAlignments()[index];
    });

    m_leftIndent = numberBox("leftIndent");
    m_rightIndent = numberBox("rightIndent");
    m_firstLineIndent = numberBox("firstLineIndent");
    m_hangingIndent = numberBox("hangingIndent");
    for (QLineEdit *box : {m_leftIndent, m_rightIndent, m_firstLineIndent, m_hangingIndent}) {
        // At each keystroke, check the indents as typed so far.
        connect(box, &QLineEdit::textEdited, this, [this] {
            const Indents typed = typedIndents();
            checkIndents(&typed);
        });
    }

    m_frenchSpacing = new QCheckBox(tr("French spacing (no extra space after sentences)"));
    m_frenchSpacing->setObjectName("frenchSpacing");
    connect(m_frenchSpacing, &QCheckBox::toggled, this, [this](bool on) {
        m_settings.frenchSpacing = on;
        checkIndents();
    });
    m_hangingPunctuation = new QCheckBox(tr("Hang punctuation in the margins"));
    m_hangingPunctuation->setObjectName("hangingPunctuation");
    connect(m_hangingPunctuation, &QCheckBox::toggled, this,
            [this](bool on) { m_settings.hangingPunctuation = on; });

    const QStringList choices = {tr("Allow"), tr("Discourage (as TeX)"), tr("Prevent")};
    m_widows = popup("widows", choices);
    m_widows->setToolTip(tr("A paragraph’s last line alone at the top of a page or column (TeX’s \\widowpenalty)"));
    m_orphans = popup("orphans", choices);
    m_orphans->setToolTip(tr("A paragraph’s first line alone at the foot of a page or column (TeX’s \\clubpenalty)"));
    m_hyphens = popup("hyphens", choices);
    m_hyphens->setToolTip(tr("A word hyphenated across two pages or columns (TeX’s \\brokenpenalty)"));
    for (QComboBox *box : {m_widows, m_orphans, m_hyphens}) {
        connect(box, &QComboBox::activated, this, [this] {
            m_settings.widowPenalty = penaltyFor(m_widows->currentIndex(), DocumentSettings::texWidowPenalty);
            m_settings.clubPenalty = penaltyFor(m_orphans->currentIndex(), DocumentSettings::texClubPenalty);
            m_settings.brokenPenalty = penaltyFor(m_hyphens->currentIndex(), DocumentSettings::texBrokenPenalty);
        });
    }
    m_hfuzz = numberBox("hfuzz");

    // Every number box is read back when the user leaves it (Tab, Return, a click
    // elsewhere): controlTextDidEndEditing: in Cocoa.
    QList<QLineEdit *> boxes = {m_columnGap, m_leftIndent, m_rightIndent, m_firstLineIndent,
                                m_hangingIndent, m_hfuzz, m_fontSize->lineEdit(),
                                m_lineSpacing->lineEdit(), m_paragraphSpacing->lineEdit()};
    for (QLineEdit *field : m_fields)
        boxes.append(field);
    for (QLineEdit *box : boxes) {
        connect(box, &QLineEdit::editingFinished, this, [this] {
            if (m_refreshing)
                return;
            commitAllFields();
            refreshFields();
        });
    }

    // Two grids side by side, the page on the left and the text on the right, so the
    // dialog fits on a laptop's screen. Each grid has three columns: label, box, unit.
    auto *page = new QGridLayout;
    auto *type = new QGridLayout;
    for (QGridLayout *grid : {page, type}) {
        grid->setHorizontalSpacing(8);
        grid->setVerticalSpacing(8);
        grid->setColumnStretch(3, 1);
    }
    int row = 0;
    // C++ idiom: a lambda stored in a variable, used like a small local function.
    auto addRow = [](QGridLayout *grid, int &r, const QString &title, QWidget *control,
                     QWidget *unit = nullptr) {
        grid->addWidget(label(title), r, 0);
        if (unit) {
            grid->addWidget(control, r, 1);
            grid->addWidget(unit, r, 2);
        } else {
            grid->addWidget(control, r, 1, 1, 3, Qt::AlignLeft);   // over the box and unit columns
        }
        ++r;
    };
    addRow(page, row, tr("Paper size:"), m_paper);
    addRow(page, row, tr("Orientation:"), m_orientation);
    const QString fieldTitles[FieldCount] = {tr("Width:"), tr("Height:"), tr("Top margin:"),
                                             tr("Bottom margin:"), tr("Left margin:"), tr("Right margin:")};
    for (int f = 0; f < FieldCount; ++f)
        addRow(page, row, fieldTitles[f], m_fields[f], m_units[f]);
    auto *hint = new QLabel(tr("Width, height and margins: type a number in the unit shown, or a number "
                               "with a unit such as 1.25in, 30mm, 2cm, 6pc or 1em. "
                               "Units: pt bp pc dd cc in cm mm sp em en ex."));
    hint->setWordWrap(true);
    hint->setMaximumWidth(340);
    page->addWidget(hint, row++, 1, 1, 3);
    page->addWidget(label(tr("Margins:")), row, 0, Qt::AlignRight | Qt::AlignTop);
    auto *checks = new QVBoxLayout;
    checks->addWidget(m_mirror);
    checks->addWidget(m_openRight);
    page->addLayout(checks, row++, 1, 1, 3);
    page->setRowMinimumHeight(row++, 6);              // a little space before the columns
    addRow(page, row, tr("Columns:"), m_columns);
    addRow(page, row, tr("Column gap:"), m_columnGap, new QLabel(tr("points")));
    page->setRowStretch(row, 1);

    row = 0;
    auto *fontRow = new QHBoxLayout;
    fontRow->addWidget(m_fontName);
    fontRow->addWidget(choose);
    fontRow->addStretch();
    type->addWidget(label(tr("Font:")), row, 0);
    type->addLayout(fontRow, row++, 1, 1, 3);
    addRow(type, row, tr("Font size:"), m_fontSize, new QLabel(tr("points")));
    addRow(type, row, tr("Line spacing:"), m_lineSpacing, new QLabel(tr("points")));
    addRow(type, row, tr("Between paragraphs:"), m_paragraphSpacing, new QLabel(tr("points")));
    type->setRowMinimumHeight(row++, 6);
    addRow(type, row, tr("Alignment:"), m_alignment);
    addRow(type, row, tr("Left indent:"), m_leftIndent, new QLabel(tr("points")));
    addRow(type, row, tr("Right indent:"), m_rightIndent, new QLabel(tr("points")));
    addRow(type, row, tr("First line indent:"), m_firstLineIndent, new QLabel(tr("points")));
    addRow(type, row, tr("Hanging indent:"), m_hangingIndent, new QLabel(tr("points")));
    addRow(type, row, tr("Sentences:"), m_frenchSpacing);
    addRow(type, row, tr("Punctuation:"), m_hangingPunctuation);
    type->setRowMinimumHeight(row++, 6);
    addRow(type, row, tr("Widows:"), m_widows);
    addRow(type, row, tr("Orphans:"), m_orphans);
    addRow(type, row, tr("Hyphen at page foot:"), m_hyphens);
    addRow(type, row, tr("Ignore overfull:"), m_hfuzz, new QLabel(tr("points or less")));
    type->setRowStretch(row, 1);

    auto *grids = new QHBoxLayout;
    grids->addLayout(page);
    grids->addSpacing(32);
    grids->addLayout(type);

    // Messages in red, in the dialog's own size of type.
    m_indentWarning = new QLabel;
    m_indentWarning->setWordWrap(true);
    m_error = new QLabel;
    m_error->setObjectName("error");
    m_error->setWordWrap(true);
    for (QLabel *l : {m_indentWarning, m_error}) {
        QPalette p = l->palette();
        p.setColor(QPalette::WindowText, QColor(0xd0, 0x20, 0x20));
        l->setPalette(p);
    }

    // Restore TX Defaults on the left; Cancel and OK on the right (QDialogButtonBox
    // puts them in each system's order).
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QPushButton *defaults = buttons->addButton(tr("Restore TX Defaults"), QDialogButtonBox::ResetRole);
    defaults->setAutoDefault(false);
    connect(defaults, &QPushButton::clicked, this, [this] { restoreDefaults(); });
    connect(buttons, &QDialogButtonBox::accepted, this, &DocumentSettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &DocumentSettingsDialog::reject);

    auto *stack = new QVBoxLayout(this);
    stack->setContentsMargins(24, 20, 24, 20);
    stack->setSpacing(14);
    stack->addLayout(grids);
    stack->addWidget(m_indentWarning);
    stack->addWidget(m_error);
    stack->addWidget(buttons);
}

void DocumentSettingsDialog::loadControls()
{
    m_refreshing = true;
    selectPaper(m_settings.paperName);
    m_orientation->setCurrentIndex(m_settings.pageWidth > m_settings.pageHeight ? 1 : 0);
    m_frenchSpacing->setChecked(m_settings.frenchSpacing);
    m_hangingPunctuation->setChecked(m_settings.hangingPunctuation);
    m_mirror->setChecked(m_settings.mirrorMargins);
    m_openRight->setChecked(!m_settings.openAnyPage);
    m_widows->setCurrentIndex(choiceFor(m_settings.widowPenalty));
    m_orphans->setCurrentIndex(choiceFor(m_settings.clubPenalty));
    m_hyphens->setCurrentIndex(choiceFor(m_settings.brokenPenalty));
    m_alignment->setCurrentIndex(std::max(0, int(allAlignments().indexOf(m_settings.alignment))));
    m_refreshing = false;
    refreshFields();
}

void DocumentSettingsDialog::refreshFields()
{
    m_refreshing = true;       // setting a box's text must not read the boxes back
    const Unit unit = m_settings.displayUnit();
    for (QLabel *l : m_units)
        l->setText(Units::symbol(unit));
    const Scaled values[FieldCount] = {m_settings.pageWidth, m_settings.pageHeight, m_settings.marginTop,
                                       m_settings.marginBottom, m_settings.marginLeft, m_settings.marginRight};
    for (int f = 0; f < FieldCount; ++f)
        m_fields[f]->setText(Length::format(values[f], unit));
    m_fontName->setText(fontDisplayName(m_settings.fontName));
    m_fontSize->setEditText(pt(m_settings.fontSize));

    // The line spacing list: multiples of the font size. The space between paragraphs:
    // fractions of the line spacing. Both are remade with what they follow.
    m_lineSpacingChoices.clear();
    m_lineSpacing->clear();
    for (double factor : kLineSpacingFactors) {
        m_lineSpacingChoices.append(timesRounded(m_settings.fontSize, factor));
        m_lineSpacing->addItem(pt(m_lineSpacingChoices.last()));
    }
    m_lineSpacing->setEditText(pt(m_settings.lineSpacing));
    m_paragraphSpacingChoices.clear();
    m_paragraphSpacing->clear();
    for (double factor : kParagraphSpacingFactors) {
        m_paragraphSpacingChoices.append(timesRounded(m_settings.lineSpacing, factor));
        m_paragraphSpacing->addItem(pt(m_paragraphSpacingChoices.last()));
    }
    m_paragraphSpacing->setEditText(pt(m_settings.paragraphSpacing));

    m_leftIndent->setText(pt(m_settings.leftIndent));
    m_rightIndent->setText(pt(m_settings.rightIndent));
    m_firstLineIndent->setText(pt(m_settings.firstLineIndent));
    m_hangingIndent->setText(pt(m_settings.hangingIndent));
    m_hfuzz->setText(pt(m_settings.hfuzz));
    m_columns->setCurrentIndex(std::clamp(m_settings.columns.count, 1, 6) - 1);
    m_columnGap->setText(pt(m_settings.columns.gap));
    m_columnGap->setEnabled(m_settings.columns.count > 1);
    m_error->clear();
    m_refreshing = false;
    checkIndents();
}

Indents DocumentSettingsDialog::typedIndents() const
{
    const double em = m_settings.fontSize;
    auto typed = [em](QLineEdit *box, Scaled current) {
        return Length::parseSigned(box->text(), Unit::pt, em).value_or(current);
    };
    Indents indents;
    indents.left = typed(m_leftIndent, m_settings.leftIndent);
    indents.right = typed(m_rightIndent, m_settings.rightIndent);
    indents.firstLine = typed(m_firstLineIndent, m_settings.firstLineIndent);
    indents.hanging = typed(m_hangingIndent, m_settings.hangingIndent);
    return indents;
}

void DocumentSettingsDialog::checkIndents(const Indents *typed)
{
    Indents indents;
    if (typed) {
        indents = *typed;
    } else {
        indents.left = m_settings.leftIndent;
        indents.right = m_settings.rightIndent;
        indents.firstLine = m_settings.firstLineIndent;
        indents.hanging = m_settings.hangingIndent;
    }
    // Measure the document's widest words once for each font.
    const QString font = QString("%1 %2 %3").arg(m_settings.fontName).arg(m_settings.fontSize)
                             .arg(m_settings.frenchSpacing);
    if (font != m_measuredFont) {
        FontSpec spec;
        const FontFace face = FontCatalog::resolve(m_settings.fontName);
        spec.family = face.family;
        spec.bold = face.bold;
        spec.italic = face.italic;
        spec.size = m_settings.fontSize;
        spec.frenchSpacing = m_settings.frenchSpacing;
        const LineBuilder::Widest widest = LineBuilder(spec).widestUnbreakable(m_text);
        m_widestAny = widest.any;
        m_widestFirst = widest.first;
        m_measuredFont = font;
    }
    const Scaled hsize = m_settings.pageWidth - m_settings.marginLeft - m_settings.marginRight;
    const Indents::TooNarrow trouble = indents.tooNarrow(hsize, m_widestAny, m_widestFirst);
    auto color = [](QLineEdit *box, bool red) {
        // A style sheet is the simplest way to color a box's text on every system.
        box->setStyleSheet(red ? "color: #d02020;" : "");
    };
    color(m_leftIndent, trouble.sides);
    color(m_rightIndent, trouble.sides);
    color(m_firstLineIndent, trouble.firstLine);
    color(m_hangingIndent, trouble.hanging);
    const bool any = trouble.sides || trouble.firstLine || trouble.hanging;
    m_indentWarning->setText(any ? kIndentWarning : QString());
    m_indentWarning->setVisible(any);
}

void DocumentSettingsDialog::selectPaper(const QString &name)
{
    const int index = m_paper->findData(name);
    if (index >= 0)
        m_paper->setCurrentIndex(index);
}

void DocumentSettingsDialog::paperChanged()
{
    const QString name = m_paper->currentData().toString();
    if (name.isEmpty())
        return;
    m_settings.paperName = name;
    if (const std::optional<PaperSize> size = PaperSize::named(name)) {
        const bool landscape = m_orientation->currentIndex() == 1;
        m_settings.pageWidth = landscape ? size->height : size->width;
        m_settings.pageHeight = landscape ? size->width : size->height;
    }
    refreshFields();
    if (name == PaperSize::customName) {
        m_fields[Width]->setFocus();              // ready to type the width
        m_fields[Width]->selectAll();
    }
}

void DocumentSettingsDialog::orientationChanged()
{
    const bool wantLandscape = m_orientation->currentIndex() == 1;
    if ((m_settings.pageWidth > m_settings.pageHeight) != wantLandscape)
        std::swap(m_settings.pageWidth, m_settings.pageHeight);
    refreshFields();
}

// Read every box. A box that doesn't parse keeps its old value (and TX beeps). Boxes
// in points are read only if the user changed their text, so that rounding in the
// display can't alter a value.
void DocumentSettingsDialog::commitAllFields()
{
    bool bad = false;
    const Unit unit = m_settings.displayUnit();
    // C++ idiom: `Scaled &value` is a reference, a pointer that is used without `*`
    // (as Swift's inout): assigning to `value` sets the setting itself.
    auto read = [&](Field f, Scaled &value) {
        if (std::optional<Scaled> sp = Length::parse(m_fields[f]->text(), unit))
            value = *sp;
        else
            bad = true;
    };
    const Scaled oldWidth = m_settings.pageWidth, oldHeight = m_settings.pageHeight;
    read(Width, m_settings.pageWidth);
    read(Height, m_settings.pageHeight);
    if (m_settings.pageWidth != oldWidth || m_settings.pageHeight != oldHeight) {
        m_settings.paperName = PaperSize::customName;     // a size of one's own
        selectPaper(PaperSize::customName);
    }
    m_orientation->setCurrentIndex(m_settings.pageWidth > m_settings.pageHeight ? 1 : 0);
    read(Top, m_settings.marginTop);
    read(Bottom, m_settings.marginBottom);
    read(Left, m_settings.marginLeft);
    read(Right, m_settings.marginRight);

    // The space between paragraphs, then the line spacing, then the font size: each is
    // read before the setting it may follow, so a new font size can move a default
    // line spacing along, and a new line spacing a default paragraph space.
    const QString paragraphText = m_paragraphSpacing->currentText();
    if (paragraphText != pt(m_settings.paragraphSpacing)) {
        const std::optional<double> points = parsePoints(paragraphText);
        if (points && *points >= 0)
            m_settings.paragraphSpacing = Length::toSp(*points, Unit::pt);
        else
            bad = true;
    }
    // Indents: points, or any unit (em is the font size); they may be negative.
    const double em = m_settings.fontSize;
    auto readIndent = [&](QLineEdit *box, Scaled &value) {
        if (box->text() == pt(value))
            return;
        if (std::optional<Scaled> sp = Length::parseSigned(box->text(), Unit::pt, em))
            value = *sp;
        else
            bad = true;
    };
    readIndent(m_leftIndent, m_settings.leftIndent);
    readIndent(m_rightIndent, m_settings.rightIndent);
    readIndent(m_firstLineIndent, m_settings.firstLineIndent);
    readIndent(m_hangingIndent, m_settings.hangingIndent);
    if (m_columnGap->text() != pt(m_settings.columns.gap)) {
        if (std::optional<Scaled> sp = Length::parse(m_columnGap->text(), Unit::pt))
            m_settings.columns.gap = *sp;
        else
            bad = true;
    }
    if (m_hfuzz->text() != pt(m_settings.hfuzz)) {
        const std::optional<double> points = parsePoints(m_hfuzz->text());
        if (points && *points >= 0)
            m_settings.hfuzz = Length::toSp(*points, Unit::pt);
        else
            bad = true;
    }
    const QString spacingText = m_lineSpacing->currentText();
    if (spacingText != pt(m_settings.lineSpacing)) {
        if (const std::optional<double> points = parsePoints(spacingText))
            setLineSpacing(Length::toSp(*points, Unit::pt));
        else
            bad = true;
    }
    // The font size: a number of points, and nothing else (no units).
    if (const std::optional<double> points = parsePoints(m_fontSize->currentText()))
        setFontSize(Length::toSp(*points, Unit::pt));
    else
        bad = true;
    if (bad)
        QApplication::beep();
}

// A line spacing still at its default (1.2 times the font size) follows a new size;
// one the user chose stays put.
void DocumentSettingsDialog::setFontSize(Scaled size)
{
    if (m_settings.lineSpacing == DocumentSettings::defaultLineSpacing(m_settings.fontSize))
        setLineSpacing(DocumentSettings::defaultLineSpacing(size));
    m_settings.fontSize = size;
}

// In the same way, a space between paragraphs still at its default (half the line
// spacing) follows a new line spacing.
void DocumentSettingsDialog::setLineSpacing(Scaled spacing)
{
    if (m_settings.paragraphSpacing == DocumentSettings::defaultParagraphSpacing(m_settings.lineSpacing))
        m_settings.paragraphSpacing = DocumentSettings::defaultParagraphSpacing(spacing);
    m_settings.lineSpacing = spacing;
}

// The system's font dialog chooses the family, typeface and size: the Mac's Fonts
// panel there, Qt's own dialog on Linux and Windows. Its size is read as TeX points:
// 12 there means 12pt, as \documentclass[12pt] does in LaTeX.
void DocumentSettingsDialog::chooseFont()
{
    commitAllFields();                 // first keep a size the user may have typed
    refreshFields();
    const FontFace face = FontCatalog::resolve(m_settings.fontName);
    QFont current(face.family);
    current.setPointSizeF(Length::fromSp(m_settings.fontSize, Unit::pt));
    current.setBold(face.bold);
    current.setItalic(face.italic);
    bool ok = false;
    const QFont chosen = QFontDialog::getFont(&ok, current, this, tr("Font"));
    if (!ok)
        return;
    const QString name = FontCatalog::postScriptName(chosen.family(), chosen.bold(), chosen.italic());
    if (name.isEmpty()) {
        QApplication::beep();          // a font TX can't read (a bitmap font, say)
        return;
    }
    m_settings.fontName = name;
    setFontSize(Length::toSp(chosen.pointSizeF(), Unit::pt));
    refreshFields();
}

// Put the settings in this dialog back to TX's own (A4 or Letter by the region,
// Termes 10pt, justified, and so on). Nothing changes until OK. What this dialog
// doesn't show stays: pages' own margins and columns, headers and footers, headings.
void DocumentSettingsDialog::restoreDefaults()
{
    DocumentSettings fresh = DocumentSettings::standard();
    fresh.pageMargins = m_settings.pageMargins;
    fresh.pageColumns = m_settings.pageColumns;
    fresh.plainPages = m_settings.plainPages;
    fresh.headers = m_settings.headers;
    fresh.headings = m_settings.headings;
    m_settings = fresh;
    loadControls();
}

void DocumentSettingsDialog::accept()
{
    commitAllFields();                 // finish any edit in progress
    const QString message = problem(m_settings);
    if (!message.isEmpty()) {
        refreshFields();
        m_error->setText(message);
        QApplication::beep();
        return;
    }
    QDialog::accept();
}

QString DocumentSettingsDialog::problem(const DocumentSettings &s)
{
    if (s.pageWidth <= 0 || s.pageHeight <= 0)
        return tr("The page size must be greater than zero.");
    if (s.marginLeft + s.marginRight >= s.pageWidth)
        return tr("The left and right margins leave no room for text.");
    if (s.marginTop + s.marginBottom >= s.pageHeight)
        return tr("The top and bottom margins leave no room for text.");
    if (s.fontSize <= 0 || s.fontSize >= kLargest)
        return tr("The font size must be more than 0pt and less than 2048pt.");
    if (s.lineSpacing <= 0 || s.lineSpacing >= kLargest)
        return tr("The line spacing must be more than 0pt and less than 2048pt.");
    if (s.paragraphSpacing < 0 || s.paragraphSpacing >= kLargest)
        return tr("The space between paragraphs must be at least 0pt and less than 2048pt.");
    if (s.hfuzz < 0 || s.hfuzz >= kLargest)
        return tr("Overfull lines can be ignored by at least 0pt and less than 2048pt.");
    for (Scaled indent : {s.leftIndent, s.rightIndent, s.firstLineIndent, s.hangingIndent}) {
        if (std::abs(indent) >= s.pageWidth)
            return tr("An indent can't be wider than the page.");
    }
    return {};
}
