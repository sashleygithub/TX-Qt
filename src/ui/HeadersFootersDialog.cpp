#include "ui/HeadersFootersDialog.h"

#include "layout/FontCatalog.h"
#include "ui/CharacterSettingsDialog.h"
#include "ui/DialogParts.h"

#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QVBoxLayout>

using namespace DialogParts;

namespace {

const char *const kPartNames[6] = {
    QT_TRANSLATE_NOOP("HeadersFootersDialog", "Header, Left"),
    QT_TRANSLATE_NOOP("HeadersFootersDialog", "Header, Center"),
    QT_TRANSLATE_NOOP("HeadersFootersDialog", "Header, Right"),
    QT_TRANSLATE_NOOP("HeadersFootersDialog", "Footer, Left"),
    QT_TRANSLATE_NOOP("HeadersFootersDialog", "Footer, Center"),
    QT_TRANSLATE_NOOP("HeadersFootersDialog", "Footer, Right"),
};

// A whole number, or nothing.
std::optional<int> wholeNumber(const QString &text)
{
    bool ok = false;
    const int n = text.trimmed().toInt(&ok);
    return ok ? std::optional<int>(n) : std::nullopt;
}

QLineEdit *smallBox(const QString &name)
{
    QLineEdit *box = numberBox(name);
    box->setFixedWidth(70);
    return box;
}

}  // namespace

HeadersFootersDialog::HeadersFootersDialog(const HeadersFooters &headers, const QString &fontName, Scaled fontSize,
                                           QWidget *parent)
    : QDialog(parent), m_headers(headers), m_documentFont(fontName), m_documentSize(fontSize)
{
    setWindowTitle(tr("Headers and Footers"));
    while (m_headers.styles.size() < 6)
        m_headers.styles.append(std::nullopt);
    while (m_headers.leftStyles.size() < 6)
        m_headers.leftStyles.append(std::nullopt);

    // Which pages: the same on all, or left and right different; and which of the two
    // the boxes show (two buttons, of which one is down, like a segmented control).
    m_sides = new RadioChoice("sides", {tr("The same on every page (article, report)"),
                                        tr("Different on left and right pages (book)")}, Qt::Vertical);
    m_sides->setCurrentIndex(m_headers.twoSided ? 1 : 0);
    connect(m_sides, &RadioChoice::activated, this, [this](int index) { sidesChanged(index); });
    m_sideButtons = new QButtonGroup(this);
    auto *sideRow = new QHBoxLayout;
    sideRow->setSpacing(0);
    const QStringList sideTitles = {tr("Right Pages (odd)"), tr("Left Pages (even)")};
    // Left before right, as the two pages lie in an open book (side 1, then side 0).
    for (int side : {1, 0}) {
        auto *button = new QPushButton(sideTitles[side]);
        button->setCheckable(true);
        button->setAutoDefault(false);
        button->setChecked(side == 0);
        m_sideButtons->addButton(button, side);
        sideRow->addWidget(button);
    }
    sideRow->addStretch();
    connect(m_sideButtons, &QButtonGroup::idClicked, this, [this](int side) { showSide(side); });
    for (QAbstractButton *b : m_sideButtons->buttons())
        b->setEnabled(m_headers.twoSided);

    // The six parts, each with a Format… button under it.
    static const char *names[6] = {"headerLeft", "headerCenter", "headerRight",
                                   "footerLeft", "footerCenter", "footerRight"};
    auto *parts = new QGridLayout;
    parts->setHorizontalSpacing(8);
    parts->setVerticalSpacing(6);
    parts->addWidget(new QLabel(tr("Left")), 0, 1);
    parts->addWidget(new QLabel(tr("Center")), 0, 2);
    parts->addWidget(new QLabel(tr("Right")), 0, 3);
    parts->addWidget(label(tr("Header:")), 1, 0);
    parts->addWidget(label(tr("Footer:")), 3, 0);
    for (int part = 0; part < 6; ++part) {
        m_parts[part] = new QLineEdit(m_headers.parts.value(part));
        m_parts[part]->setObjectName(names[part]);
        m_parts[part]->setMinimumWidth(160);
        QLineEdit *box = m_parts[part];
        connect(box, &QLineEdit::textEdited, this, [this, box] { m_lastPart = box; });
        connect(box, &QLineEdit::cursorPositionChanged, this, [this, box] {
            if (box->hasFocus())
                m_lastPart = box;
        });
        auto *formatButton = new QPushButton(tr("Format…"));
        formatButton->setAutoDefault(false);
        connect(formatButton, &QPushButton::clicked, this, [this, part] { format(part); });
        const int row = part < 3 ? 1 : 3;
        parts->addWidget(box, row, 1 + part % 3);
        parts->addWidget(formatButton, row + 1, 1 + part % 3, Qt::AlignLeft);
    }

    // Where they start and how the pages are numbered.
    m_firstPage = smallBox("firstPage");
    m_firstPage->setText(QString::number(m_headers.firstPage));
    m_firstNumber = smallBox("firstNumber");
    m_firstNumber->setText(QString::number(m_headers.firstNumber));
    m_numbers = new RadioChoice("numbers", {tr("Arabic (1, 2, 3)"), tr("Roman (i, ii, iii)")});
    m_numbers->setCurrentIndex(m_headers.roman ? 1 : 0);
    m_mainPage = smallBox("mainPage");
    m_mainPage->setPlaceholderText(tr("None"));
    readablePlaceholder(m_mainPage);
    if (m_headers.mainMatterPage)
        m_mainPage->setText(QString::number(*m_headers.mainMatterPage));
    m_mainNumber = smallBox("mainNumber");
    m_mainNumber->setText(QString::number(m_headers.mainMatterNumber));
    m_headerDistance = numberBox("headerDistance");
    m_footerDistance = numberBox("footerDistance");
    for (auto [box, value] : {std::pair{m_headerDistance, m_headers.headerDistance},
                              std::pair{m_footerDistance, m_headers.footerDistance}}) {
        box->setPlaceholderText(tr("Mid-margin"));     // empty: halfway into the margin
        readablePlaceholder(box);
        if (value)
            box->setText(pt(*value));
    }
    auto *numbering = new QGridLayout;
    numbering->setHorizontalSpacing(8);
    numbering->setVerticalSpacing(8);
    numbering->setColumnStretch(3, 1);
    int row = 0;
    auto addRow = [&](const QString &title, QWidget *control, const QString &note = {}) {
        numbering->addWidget(label(title), row, 0);
        if (note.isEmpty()) {
            numbering->addWidget(control, row, 1, 1, 3, Qt::AlignLeft);
        } else {
            numbering->addWidget(control, row, 1);
            numbering->addWidget(new QLabel(note), row, 2, 1, 2);
        }
        ++row;
    };
    addRow(tr("Start on page:"), m_firstPage, tr("(1 = the first page)"));
    addRow(tr("Number that page:"), m_firstNumber);
    addRow(tr("Numbers:"), m_numbers);
    addRow(tr("Arabic from page:"), m_mainPage, tr("(main matter; empty: none)"));
    addRow(tr("Number that page:"), m_mainNumber);
    addRow(tr("Header:"), m_headerDistance, tr("points above the text (to its baseline)"));
    addRow(tr("Footer:"), m_footerDistance, tr("points below the text (to its baseline)"));

    auto *heading = new QLabel(tr("Headers and Footers"));
    setBold(heading, true);
    auto *pagesRow = new QHBoxLayout;
    pagesRow->addWidget(new QLabel(tr("Pages:")), 0, Qt::AlignTop);
    pagesRow->addWidget(m_sides);
    pagesRow->addStretch();
    auto *hint = new QLabel(tr("\\thepage is the page number; \\leftmark the chapter and \\rightmark the section, "
                               "as in LaTeX books (the section and subsection without chapters). Insert types "
                               "them. Pages before the starting page have no header or footer. A book's front "
                               "matter usually has roman numbers; from the main matter's first page, numbers "
                               "are arabic, starting again."));
    hint->setWordWrap(true);
    hint->setMaximumWidth(560);

    // Insert: a button with a menu of the codes a part can hold.
    auto *insert = new QPushButton(tr("Insert"));
    insert->setAutoDefault(false);
    auto *codes = new QMenu(insert);
    const QList<std::pair<QString, QString>> items = {
        {tr("Page Number (\\thepage)"), HeadersFooters::pageNumberMark},
        {tr("Chapter, or Section without Chapters (\\leftmark)"), HeadersFooters::leftMark},
        {tr("Section, or Subsection without Chapters (\\rightmark)"), HeadersFooters::rightMark},
    };
    for (const auto &[title, code] : items) {
        // (A copy of `code` goes into the lambda: [this, code].)
        QString c = code;
        codes->addAction(title, this, [this, c] { insertCode(c); });
    }
    insert->setMenu(codes);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->addButton(insert, QDialogButtonBox::ActionRole);
    connect(buttons, &QDialogButtonBox::accepted, this, &HeadersFootersDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &HeadersFootersDialog::reject);

    auto *stack = new QVBoxLayout(this);
    stack->setContentsMargins(24, 18, 24, 18);
    stack->setSpacing(14);
    stack->addWidget(heading);
    stack->addLayout(pagesRow);
    stack->addLayout(sideRow);
    stack->addLayout(parts);
    stack->addLayout(numbering);
    stack->addWidget(hint);
    stack->addWidget(buttons);
    m_parts[0]->setFocus();
}

void HeadersFootersDialog::storeFields()
{
    QStringList values;
    for (QLineEdit *box : m_parts)
        values.append(box->text());
    if (m_side == 1)
        m_headers.leftParts = values;
    else
        m_headers.parts = values;
}

void HeadersFootersDialog::showSide(int side)
{
    storeFields();
    m_side = side;
    m_sideButtons->button(side)->setChecked(true);
    const QStringList values = side == 1 ? m_headers.leftParts : m_headers.parts;
    for (int part = 0; part < 6; ++part)
        m_parts[part]->setText(values.value(part));
    m_lastPart = nullptr;
}

void HeadersFootersDialog::sidesChanged(int index)
{
    const bool two = index == 1;
    if (two && !m_headers.twoSided && m_headers.leftParts.join(QString()).isEmpty()) {
        // A start for the left pages: the right pages' parts, mirrored (what is on the
        // right of a right page goes on the left of a left page), as books have them.
        storeFields();
        const QStringList r = m_headers.parts;
        m_headers.leftParts = {r.value(2), r.value(1), r.value(0), r.value(5), r.value(4), r.value(3)};
        const CharStyles s = m_headers.styles;
        m_headers.leftStyles = {s[2], s[1], s[0], s[5], s[4], s[3]};
    }
    m_headers.twoSided = two;
    for (QAbstractButton *b : m_sideButtons->buttons())
        b->setEnabled(two);
    if (!two && m_side == 1)
        showSide(0);
}

void HeadersFootersDialog::insertCode(const QString &code)
{
    QLineEdit *box = m_lastPart ? m_lastPart : m_parts[2];
    box->setFocus();
    box->insert(code);                 // at the insertion point, replacing a selection
    m_lastPart = box;
}

CharStyle HeadersFootersDialog::partStyle(int part) const
{
    return m_side == 1 ? m_headers.leftStyles[part] : m_headers.styles[part];
}

void HeadersFootersDialog::setPartStyle(int part, const CharStyle &style)
{
    CharStyle tidy = style;
    if (tidy) {
        // Settings that say nothing are dropped.
        if (tidy->caps == Caps::Normal)
            tidy->caps.reset();
        if (tidy->underline == false)
            tidy->underline.reset();
        if (tidy->strikethrough == false)
            tidy->strikethrough.reset();
        if (tidy->isEmpty())
            tidy.reset();
    }
    if (m_side == 1)
        m_headers.leftStyles[part] = tidy;
    else
        m_headers.styles[part] = tidy;
}

// A part's Format… button: the Character Settings dialog, working on that part.
void HeadersFootersDialog::format(int part)
{
    const CharStyles savedRight = m_headers.styles, savedLeft = m_headers.leftStyles;
    // What the part is set in now: its own settings over the document's font.
    auto now = [this, part] {
        const CharacterOverrides style = partStyle(part).value_or(CharacterOverrides());
        const FontFace face = FontCatalog::resolve(style.fontName.value_or(m_documentFont));
        CharacterInfo info;
        info.bold = style.bold.value_or(face.bold);
        info.italic = style.italic.value_or(face.italic);
        info.fontName = FontCatalog::postScriptName(face.family, info.bold, info.italic);
        if (info.fontName.isEmpty())
            info.fontName = style.fontName.value_or(m_documentFont);
        info.size = style.fontSize.value_or(m_documentSize);
        info.ownName = style.fontName || style.bold || style.italic;
        info.ownSize = style.fontSize.has_value();
        info.caps = style.caps.value_or(Caps::Normal);
        info.underline = style.underline.value_or(false);
        info.strikethrough = style.strikethrough.value_or(false);
        return info;
    };
    QString title = tr(kPartNames[part]);
    if (m_headers.twoSided)
        title += m_side == 1 ? tr(" (left pages)") : tr(" (right pages)");
    CharacterSettingsDialog dialog(title, tr("document"), now, this);
    // Each change to the part's own settings, through a lambda that edits a copy.
    auto change = [this, part](const std::function<void(CharacterOverrides &)> &body) {
        CharacterOverrides style = partStyle(part).value_or(CharacterOverrides());
        body(style);
        setPartStyle(part, style);
    };
    connect(&dialog, &CharacterSettingsDialog::fontChanged, this,
            [&](const std::optional<QString> &name, std::optional<Scaled> size) {
                change([&](CharacterOverrides &style) {
                    if (name) {
                        // A typeface chosen in the font dialog: bold and italic start from it.
                        if (*name == m_documentFont)
                            style.fontName.reset();
                        else
                            style.fontName = *name;
                        style.bold.reset();
                        style.italic.reset();
                    }
                    if (size) {
                        if (*size == m_documentSize)
                            style.fontSize.reset();
                        else
                            style.fontSize = *size;
                    }
                });
            });
    connect(&dialog, &CharacterSettingsDialog::styleChanged, this, [&](bool bold, bool italic) {
        change([&](CharacterOverrides &style) {
            // Bold or italic of its own only where the font isn't so already.
            const FontFace face = FontCatalog::resolve(style.fontName.value_or(m_documentFont));
            style.bold = bold == face.bold ? std::optional<bool>() : std::optional<bool>(bold);
            style.italic = italic == face.italic ? std::optional<bool>() : std::optional<bool>(italic);
        });
    });
    connect(&dialog, &CharacterSettingsDialog::decorationsChanged, this, [&](Caps caps, bool underline, bool strike) {
        change([&](CharacterOverrides &style) {
            style.caps = caps;
            style.underline = underline;
            style.strikethrough = strike;
        });
    });
    connect(&dialog, &CharacterSettingsDialog::removeRequested, this,
            [this, part] { setPartStyle(part, std::nullopt); });
    // exec(): this one waits for its answer (a dialog over a dialog), as runModal does.
    if (dialog.exec() != QDialog::Accepted) {
        m_headers.styles = savedRight;
        m_headers.leftStyles = savedLeft;
    }
}

void HeadersFootersDialog::accept()
{
    storeFields();
    const std::optional<int> first = wholeNumber(m_firstPage->text());
    const std::optional<int> number = wholeNumber(m_firstNumber->text());
    // The distances: empty for halfway into the margin; points, or a length with a unit.
    bool ok = first && *first >= 1 && number;
    auto distance = [&ok](QLineEdit *box) -> std::optional<Scaled> {
        const QString text = box->text().trimmed();
        if (text.isEmpty())
            return std::nullopt;
        const std::optional<Scaled> sp = Length::parse(text, Unit::pt);
        if (!sp)
            ok = false;
        return sp;
    };
    const std::optional<Scaled> above = distance(m_headerDistance), below = distance(m_footerDistance);
    // The main matter: empty for none.
    const QString mainText = m_mainPage->text().trimmed();
    const std::optional<int> mainPage = wholeNumber(mainText);
    const std::optional<int> mainNumber = wholeNumber(m_mainNumber->text());
    if (!mainText.isEmpty() && (!mainPage || *mainPage < 1))
        ok = false;
    if (!mainNumber)
        ok = false;
    if (!ok) {
        QApplication::beep();
        return;
    }
    m_headers.firstPage = *first;
    m_headers.firstNumber = *number;
    m_headers.roman = m_numbers->currentIndex() == 1;
    m_headers.mainMatterPage = mainText.isEmpty() ? std::nullopt : mainPage;
    m_headers.mainMatterNumber = *mainNumber;
    m_headers.headerDistance = above;
    m_headers.footerDistance = below;
    QDialog::accept();
}
