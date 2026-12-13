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
#include <QSpinBox>
#include <QVBoxLayout>

using namespace DialogParts;

namespace {
const QList<Caps> kCaps = {Caps::Normal, Caps::SmallCaps, Caps::AllSmallCaps};
}

CharacterSettingsDialog::CharacterSettingsDialog(const QString &title, const QString &basis,
                                                 std::function<CharacterInfo()> now, QWidget *parent)
    : QDialog(parent), m_now(std::move(now))     // std::move: hand the function over, not copy it
{
    setWindowTitle(tr("Character Settings"));

    m_fontName = new QLabel;
    m_fontName->setObjectName("fontName");
    auto *choose = new QPushButton(tr("Choose…"));
    choose->setAutoDefault(false);
    connect(choose, &QPushButton::clicked, this, [this] { chooseFont(); });

    m_fontSize = comboBox("fontSize");
    for (double size : fontSizes())
        m_fontSize->addItem(Length::formatNumber(size));
    connect(m_fontSize, &QComboBox::activated, this, [this](int index) {
        if (m_closing || index < 0)
            return;
        const Scaled size = Length::toSp(fontSizes()[index], Unit::pt);
        if (size != m_info.size)
            emit fontChanged(std::nullopt, size);
        refresh();
    });
    connect(m_fontSize->lineEdit(), &QLineEdit::editingFinished, this, [this] { sizeTyped(); });

    m_style = popup("style", {tr("Roman"), tr("Italic"), tr("Bold"), tr("Bold Italic")});
    connect(m_style, &QComboBox::activated, this, [this](int index) {
        emit styleChanged(index >= 2, index % 2 == 1);      // 0 roman, 1 italic, 2 bold, 3 both
        refresh();
    });
    m_caps = popup("caps", {tr("Normal"), tr("Small Caps"), tr("All Small Caps")});
    connect(m_caps, &QComboBox::activated, this, [this] { decorations(); });
    m_underline = new QCheckBox(tr("Underline"));
    m_underline->setObjectName("underline");
    m_strikethrough = new QCheckBox(tr("Strikethrough"));
    m_strikethrough->setObjectName("strikethrough");
    for (QCheckBox *box : {m_underline, m_strikethrough})
        connect(box, &QCheckBox::clicked, this, [this] { decorations(); });

    // Kerning: a percentage, whose lowest setting is the font's own kerning. Qt idiom:
    // a spin box's "special value text" is shown in place of its minimum value.
    m_kerning = new QSpinBox;
    m_kerning->setObjectName("kerning");
    m_kerning->setRange(-1, 100);
    m_kerning->setSingleStep(5);
    m_kerning->setSpecialValueText(tr("Font's own"));
    m_kerning->setKeyboardTracking(false);     // one change when typing is done, not per key
    m_kerning->setToolTip(tr("How far each pair of letters closes toward the narrowest gap TX allows: "
                             "0% is the font's spacing without its kerning, 100% is as tight as letters "
                             "can go without touching."));
    connect(m_kerning, &QSpinBox::valueChanged, this, [this](int value) {
        if (m_closing || value == m_info.kerning)
            return;
        emit kerningChanged(value);
        refresh();
    });
    m_kerningLabel = label(tr("Kerning:"));
    m_kerningUnit = new QLabel(tr("percent"));

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(8);
    grid->setColumnStretch(3, 1);
    auto *fontRow = new QHBoxLayout;
    fontRow->addWidget(m_fontName);
    fontRow->addWidget(choose);
    fontRow->addStretch();
    grid->addWidget(label(tr("Font:")), 0, 0);
    grid->addLayout(fontRow, 0, 1, 1, 3);
    grid->addWidget(label(tr("Font size:")), 1, 0);
    grid->addWidget(m_fontSize, 1, 1);
    grid->addWidget(new QLabel(tr("points")), 1, 2);
    grid->addWidget(label(tr("Style:")), 2, 0);
    grid->addWidget(m_style, 2, 1, 1, 3, Qt::AlignLeft);
    grid->addWidget(label(tr("Capitals:")), 3, 0);
    grid->addWidget(m_caps, 3, 1, 1, 3, Qt::AlignLeft);
    auto *boxes = new QHBoxLayout;
    boxes->addWidget(m_underline);
    boxes->addWidget(m_strikethrough);
    boxes->addStretch();
    grid->addLayout(boxes, 4, 1, 1, 3);
    grid->addWidget(m_kerningLabel, 5, 0);
    grid->addWidget(m_kerning, 5, 1);
    grid->addWidget(m_kerningUnit, 5, 2);
    setKerningShown(false);

    auto *heading = new QLabel(title);
    setBold(heading, true);
    auto *hint = new QLabel(tr("Values in bold are the characters' own; the others come from the %1. "
                               "Style keeps the font's family, as LaTeX's \\textit and \\textbf do: change the "
                               "%1's font and italic stays italic.").arg(basis));
    hint->setWordWrap(true);
    hint->setMaximumWidth(360);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    // "Use Paragraph Settings": the basis with a capital, as a button's title.
    const QString Basis = basis.left(1).toUpper() + basis.mid(1);
    QPushButton *remove = buttons->addButton(tr("Use %1 Settings").arg(Basis), QDialogButtonBox::ResetRole);
    remove->setAutoDefault(false);
    connect(remove, &QPushButton::clicked, this, [this] {
        emit removeRequested();
        refresh();
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &CharacterSettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &CharacterSettingsDialog::reject);

    auto *stack = new QVBoxLayout(this);
    stack->setContentsMargins(24, 16, 24, 16);
    stack->setSpacing(12);
    stack->addWidget(heading);
    stack->addLayout(grid);
    stack->addWidget(hint);
    stack->addWidget(buttons);
    refresh();
    m_fontSize->setFocus();              // ready to type a size
}

void CharacterSettingsDialog::refresh()
{
    m_info = m_now();
    m_fontName->setText(displayName(m_info.fontName));
    setBold(m_fontName, m_info.ownName);
    m_fontSize->setEditText(pt(m_info.size));
    setBold(m_fontSize->lineEdit(), m_info.ownSize);
    m_style->setCurrentIndex((m_info.bold ? 2 : 0) + (m_info.italic ? 1 : 0));
    m_caps->setCurrentIndex(std::max(0, int(kCaps.indexOf(m_info.caps))));
    m_underline->setChecked(m_info.underline);
    m_strikethrough->setChecked(m_info.strikethrough);
    // C++ idiom: QSignalBlocker turns the box's signals off until the end of the block,
    // so showing the value doesn't send it back as a change.
    const QSignalBlocker quiet(m_kerning);
    m_kerning->setValue(m_info.kerning);
    setBold(m_kerning->findChild<QLineEdit *>(), m_info.kerning >= 0);
}

void CharacterSettingsDialog::setKerningShown(bool shown)
{
    m_kerningLabel->setVisible(shown);
    m_kerning->setVisible(shown);
    m_kerningUnit->setVisible(shown);
}

void CharacterSettingsDialog::sizeTyped()
{
    if (m_closing)
        return;
    const QString text = m_fontSize->currentText().trimmed();
    if (text == pt(m_info.size))
        return;                                    // unchanged
    const std::optional<double> points = parsePoints(text);
    if (points && *points > 0 && *points < 2048)
        emit fontChanged(std::nullopt, Length::toSp(*points, Unit::pt));
    else
        QApplication::beep();
    refresh();
}

void CharacterSettingsDialog::decorations()
{
    emit decorationsChanged(kCaps[std::max(0, m_caps->currentIndex())], m_underline->isChecked(),
                            m_strikethrough->isChecked());
    refresh();
}

void CharacterSettingsDialog::chooseFont()
{
    sizeTyped();
    QString name = m_info.fontName;
    Scaled size = m_info.size;
    if (!DialogParts::chooseFont(this, name, size))
        return;
    const std::optional<QString> newName = name == m_info.fontName ? std::nullopt : std::optional<QString>(name);
    const std::optional<Scaled> newSize = size == m_info.size ? std::nullopt : std::optional<Scaled>(size);
    if (newName || newSize)
        emit fontChanged(newName, newSize);
    refresh();
}

void CharacterSettingsDialog::accept()
{
    sizeTyped();                         // a size still being typed counts
    m_closing = true;
    QDialog::accept();
}

void CharacterSettingsDialog::reject()
{
    m_closing = true;
    QDialog::reject();
}
