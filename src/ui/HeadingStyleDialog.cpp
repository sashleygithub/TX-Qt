#include "ui/HeadingStyleDialog.h"

#include "layout/FontCatalog.h"
#include "ui/CharacterSettingsDialog.h"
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

using namespace DialogParts;

namespace {

QString automaticHint()
{
    return HeadingStyleDialog::tr(
        "An empty box keeps TX's automatic space: about twice as much above as below, with the "
        "heading and its spaces taking a whole number of lines of text, so the text after it stays "
        "on its lines. A heading that starts a page or column keeps its space above.");
}

// The alignment menu's choices; the first (nothing) is the level's default.
const QList<std::optional<Alignment>> kAlignments = {
    std::nullopt, Alignment::CenteredEqual, Alignment::Centered,
    Alignment::RaggedRight, Alignment::RaggedLeft, Alignment::Justified};

}  // namespace

HeadingStyleDialog::HeadingStyleDialog(const QList<HeadingStyle> &headings, int level, const QString &fontName,
                                       Scaled fontSize, Scaled lineSpacing, QWidget *parent)
    : QDialog(parent), m_headings(HeadingStyle::complete(headings)), m_i(level - 1),
      m_documentFont(fontName), m_documentSize(fontSize), m_documentSpacing(lineSpacing)
{
    const QString name = HeadingStyle::names().value(m_i);
    setWindowTitle(tr("%1 Style").arg(name));
    const bool section = HeadingStyle::isSection(level);

    m_type = new QLabel;
    m_type->setObjectName("type");
    auto *formatButton = new QPushButton(tr("Format…"));
    formatButton->setAutoDefault(false);
    connect(formatButton, &QPushButton::clicked, this, [this] { format(); });

    m_alignment = popup("alignment", {HeadingStyle::defaultAlignment(level) == Alignment::CenteredEqual
                                          ? tr("Default (balanced)") : tr("Default (flush left)"),
                                      tr("Balanced (centered, equal lines)"), tr("Centered"),
                                      tr("Flush left"), tr("Flush right"), tr("Justified")});
    m_above = numberBox("above");
    m_below = numberBox("below");
    // Empty boxes show TX's spaces (showAutomatic); typing a space below changes the
    // automatic space above, which keeps the text on its lines.
    readablePlaceholder(m_above);
    readablePlaceholder(m_below);
    connect(m_below, &QLineEdit::textEdited, this, [this] { showAutomatic(); });
    m_numbered = new QCheckBox(tr("Numbered"));
    m_numbered->setObjectName("numbered");
    m_numbered->setVisible(section);

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(8);
    grid->setColumnStretch(3, 1);
    auto *typeRow = new QHBoxLayout;
    typeRow->addWidget(m_type);
    typeRow->addWidget(formatButton);
    typeRow->addStretch();
    grid->addWidget(label(tr("Type:")), 0, 0);
    grid->addLayout(typeRow, 0, 1, 1, 3);
    grid->addWidget(label(tr("Alignment:")), 1, 0);
    grid->addWidget(m_alignment, 1, 1, 1, 3, Qt::AlignLeft);
    grid->addWidget(label(tr("Space above:")), 2, 0);
    grid->addWidget(m_above, 2, 1);
    grid->addWidget(new QLabel(tr("points")), 2, 2);
    grid->addWidget(label(tr("Space below:")), 3, 0);
    grid->addWidget(m_below, 3, 1);
    grid->addWidget(new QLabel(tr("points")), 3, 2);
    if (section)
        grid->addWidget(m_numbered, 4, 1, 1, 3);

    auto *heading = new QLabel(tr("%1 Style").arg(name));
    setBold(heading, true);
    auto *hint = new QLabel(section
        ? tr("For every %1 in the document. Sections are numbered as LaTeX numbers them (1, 1.1, 1.1.1, "
             "the chapter first when there are chapters). %2").arg(name.toLower(), automaticHint())
        : tr("For every %1 in the document. Headings are display lines, such as a title, and are never "
             "numbered. %2").arg(name.toLower(), automaticHint()));
    hint->setWordWrap(true);
    hint->setMaximumWidth(360);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QPushButton *defaults = buttons->addButton(tr("Restore Defaults"), QDialogButtonBox::ResetRole);
    defaults->setAutoDefault(false);
    connect(defaults, &QPushButton::clicked, this, [this] {
        m_headings[m_i] = HeadingStyle();
        showValues();
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &HeadingStyleDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &HeadingStyleDialog::reject);

    auto *stack = new QVBoxLayout(this);
    stack->setContentsMargins(24, 18, 24, 18);
    stack->setSpacing(14);
    stack->addWidget(heading);
    stack->addLayout(grid);
    stack->addWidget(hint);
    stack->addWidget(buttons);
    showValues();
}

void HeadingStyleDialog::showValues()
{
    const HeadingStyle &h = m_headings[m_i];
    m_alignment->setCurrentIndex(std::max(0, int(kAlignments.indexOf(h.alignment))));
    m_above->setText(h.spaceAbove ? pt(*h.spaceAbove) : QString());
    m_below->setText(h.spaceBelow ? pt(*h.spaceBelow) : QString());
    m_numbered->setChecked(h.numbered != false);
    showType();
}

// The level's face: its own font or the document's, bold unless it says otherwise.
QString HeadingStyleDialog::fontName() const
{
    const CharacterOverrides style = m_headings[m_i].font.value_or(CharacterOverrides());
    const FontFace face = FontCatalog::resolve(style.fontName.value_or(m_documentFont));
    const QString name = FontCatalog::postScriptName(face.family, style.bold.value_or(true),
                                                     style.italic.value_or(face.italic));
    return name.isEmpty() ? style.fontName.value_or(m_documentFont) : name;
}

Scaled HeadingStyleDialog::fontSize() const
{
    const CharStyle &style = m_headings[m_i].font;
    return style && style->fontSize ? *style->fontSize : HeadingStyle::defaultSize(m_i + 1, m_documentSize);
}

// The type in words, such as "TeX Gyre Termes Bold, 14.4 points".
void HeadingStyleDialog::showType()
{
    m_type->setText(tr("%1, %2 points").arg(displayName(fontName()), pt(fontSize())));
    showAutomatic();                   // they follow the size
}

// TX's spaces for a heading of one line in this level's size, with the space below
// typed so far, if any.
void HeadingStyleDialog::showAutomatic()
{
    const int level = m_i + 1;
    const Scaled automaticBelow = HeadingStyle::autoSpaceBelow(level, m_documentSpacing);
    const Scaled below = Length::parse(m_below->text().trimmed(), Unit::pt).value_or(automaticBelow);
    const Scaled height = HeadingStyle::lineSpacing(fontSize(), m_documentSize, m_documentSpacing);
    const Scaled above = HeadingStyle::autoSpaceAbove(level, m_documentSpacing, height, below);
    m_above->setPlaceholderText(tr("Automatic: %1").arg(pt(above)));
    m_below->setPlaceholderText(tr("Automatic: %1").arg(pt(automaticBelow)));
}

// Change the level's type; settings that say nothing are dropped.
void HeadingStyleDialog::change(const std::function<void(CharacterOverrides &)> &body)
{
    CharacterOverrides style = m_headings[m_i].font.value_or(CharacterOverrides());
    body(style);
    if (style.bold == true)
        style.bold.reset();                      // bold is the default
    if (style.italic == false && !FontCatalog::resolve(style.fontName.value_or(m_documentFont)).italic)
        style.italic.reset();
    if (style.caps == Caps::Normal)
        style.caps.reset();
    if (style.underline == false)
        style.underline.reset();
    if (style.strikethrough == false)
        style.strikethrough.reset();
    m_headings[m_i].font = style.isEmpty() ? CharStyle() : CharStyle(style);
    showType();
}

// Format…: the Character Settings dialog, working on this level's type.
void HeadingStyleDialog::format()
{
    const QList<HeadingStyle> saved = m_headings;
    auto now = [this] {
        const CharacterOverrides style = m_headings[m_i].font.value_or(CharacterOverrides());
        CharacterInfo info;
        info.fontName = fontName();
        info.size = fontSize();
        const FontFace face = FontCatalog::resolve(info.fontName);
        info.bold = face.bold;
        info.italic = face.italic;
        info.ownName = style.fontName || style.bold || style.italic;
        info.ownSize = style.fontSize.has_value();
        info.caps = style.caps.value_or(Caps::Normal);
        info.underline = style.underline.value_or(false);
        info.strikethrough = style.strikethrough.value_or(false);
        return info;
    };
    CharacterSettingsDialog dialog(HeadingStyle::names().value(m_i), tr("default"), now, this);
    connect(&dialog, &CharacterSettingsDialog::fontChanged, this,
            [this](const std::optional<QString> &name, std::optional<Scaled> size) {
                change([&](CharacterOverrides &style) {
                    if (name) {
                        // A typeface chosen in the font dialog: exactly that one.
                        const FontFace face = FontCatalog::resolve(*name);
                        style.fontName = *name;
                        style.bold = face.bold;
                        style.italic = face.italic;
                    }
                    if (size) {
                        const Scaled standard = HeadingStyle::defaultSize(m_i + 1, m_documentSize);
                        style.fontSize = *size == standard ? std::optional<Scaled>() : std::optional<Scaled>(*size);
                    }
                });
            });
    connect(&dialog, &CharacterSettingsDialog::styleChanged, this, [this](bool bold, bool italic) {
        change([&](CharacterOverrides &style) {
            style.bold = bold;
            style.italic = italic;
        });
    });
    connect(&dialog, &CharacterSettingsDialog::decorationsChanged, this, [this](Caps caps, bool u, bool s) {
        change([&](CharacterOverrides &style) {
            style.caps = caps;
            style.underline = u;
            style.strikethrough = s;
        });
    });
    connect(&dialog, &CharacterSettingsDialog::removeRequested, this, [this] {
        m_headings[m_i].font.reset();
        showType();
    });
    if (dialog.exec() != QDialog::Accepted) {
        m_headings = saved;
        showType();
    }
}

void HeadingStyleDialog::accept()
{
    // A space: empty for the default; points, or a length with a unit.
    bool ok = true;
    auto space = [&ok](QLineEdit *box) -> std::optional<Scaled> {
        const QString text = box->text().trimmed();
        if (text.isEmpty())
            return std::nullopt;
        const std::optional<Scaled> sp = Length::parse(text, Unit::pt);
        if (!sp)
            ok = false;
        return sp;
    };
    const std::optional<Scaled> above = space(m_above), below = space(m_below);
    if (!ok) {
        QApplication::beep();
        return;
    }
    HeadingStyle &h = m_headings[m_i];
    h.spaceAbove = above;
    h.spaceBelow = below;
    h.alignment = kAlignments.value(std::max(0, m_alignment->currentIndex()));
    if (HeadingStyle::isSection(m_i + 1))
        h.numbered = m_numbered->isChecked() ? std::optional<bool>() : std::optional<bool>(false);
    QDialog::accept();
}
