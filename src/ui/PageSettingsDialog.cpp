#include "ui/PageSettingsDialog.h"

#include "layout/LineLength.h"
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

#include <cmath>

using namespace DialogParts;

namespace {

const int kMostColumns = 6;
const Scaled kLeastText = Scaled(36LL * 65536 * 7227 / 7200);   // half an inch (36bp) of text at least
// (36LL: a long long, 64 bits, so the multiplying can't overflow an int)

// The page's own value, unless it is the document's.
template <typename T>
std::optional<T> unlessSame(const std::optional<T> &value, const T &documentValue)
{
    if (!value || *value == documentValue)
        return std::nullopt;
    return value;
}

// A page's own margins and columns, from the document's lists of them.
std::optional<Margins> ownMarginsOf(const DocumentSettings &document, int page)
{
    for (const PageMargins &own : document.pageMargins)
        if (own.page == page)
            return own.margins;
    return std::nullopt;
}

std::optional<Columns> ownColumnsOf(const DocumentSettings &document, int page)
{
    for (const PageColumns &own : document.pageColumns)
        if (own.page == page)
            return own.columns;
    return std::nullopt;
}

}  // namespace

PageSettingsDialog::PageSettingsDialog(const DocumentSettings &document, int page, QWidget *parent)
    : QDialog(parent), m_documentMargins(document.margins()), m_documentColumns(document.columns),
      m_pageWidth(document.pageWidth), m_pageHeight(document.pageHeight), m_unit(document.displayUnit()),
      m_averageCharacter(LineLength::averageCharacter(document.fontName, document.fontSize)),
      m_own(ownMarginsOf(document, page)), m_ownColumns(ownColumnsOf(document, page)),
      m_plain(document.plainPages.contains(page)),
      m_originalMargins(m_own), m_originalColumns(m_ownColumns), m_originalPlain(m_plain)
{
    setWindowTitle(tr("Page Settings"));
    m_top = numberBox("top");
    m_bottom = numberBox("bottom");
    m_left = numberBox("left");
    m_right = numberBox("right");
    m_gap = numberBox("gap");
    for (QLineEdit *box : {m_top, m_bottom, m_left, m_right, m_gap}) {
        connect(box, &QLineEdit::editingFinished, this, [this] {
            if (m_refreshing || m_closing)
                return;
            readBoxes();
            refresh();
        });
    }
    m_columns = popup("columns", {});
    connect(m_columns, &QComboBox::activated, this, [this](int n) {
        if (n == 0) {
            setColumns(std::nullopt);
        } else {
            Columns c = columns();
            c.count = n;
            setColumns(c);
        }
        refresh();
    });
    auto *best = new QPushButton(tr("Best Line Length"));
    best->setObjectName("bestLineLength");
    best->setAutoDefault(false);
    best->setToolTip(tr("Sets this page's left and right margins for lines of about %1 characters in the "
                        "document's font and size (%2 in each of two or more columns), keeping their proportion")
                         .arg(LineLength::kBestOneColumn).arg(LineLength::kBestPerColumn));
    connect(best, &QPushButton::clicked, this, [this] { bestLineLength(); });
    m_lineLength = new QLabel;
    m_lineLength->setObjectName("lineLength");

    m_plainBox = new QCheckBox(tr("No header or footer on this page"));
    m_plainBox->setObjectName("plain");
    connect(m_plainBox, &QCheckBox::clicked, this, [this](bool on) {
        m_plain = on;
        emit plainChanged(on);
    });

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(8);
    grid->setColumnStretch(3, 1);
    const QString unit = Units::symbol(m_unit);
    int row = 0;
    for (auto [title, box] : {std::pair{tr("Top margin:"), m_top}, std::pair{tr("Bottom margin:"), m_bottom},
                              std::pair{tr("Left margin:"), m_left}, std::pair{tr("Right margin:"), m_right}}) {
        // (C++17 idiom: `auto [title, box]` unpacks each pair into two names.)
        grid->addWidget(label(title), row, 0);
        grid->addWidget(box, row, 1);
        grid->addWidget(new QLabel(unit), row++, 2);
    }
    auto *bestRow = new QHBoxLayout;
    bestRow->addWidget(best);
    bestRow->addWidget(m_lineLength);
    bestRow->addStretch();
    grid->addLayout(bestRow, row++, 1, 1, 3);
    grid->setRowMinimumHeight(row++, 4);
    grid->addWidget(label(tr("Columns:")), row, 0);
    grid->addWidget(m_columns, row++, 1, 1, 3, Qt::AlignLeft);
    grid->addWidget(label(tr("Column gap:")), row, 0);
    grid->addWidget(m_gap, row, 1);
    grid->addWidget(new QLabel(tr("points")), row++, 2);
    grid->setRowMinimumHeight(row++, 4);
    grid->addWidget(m_plainBox, row++, 1, 1, 3);

    auto *heading = new QLabel(tr("Page %1").arg(page));
    setBold(heading, true);
    auto *hint = new QLabel(tr("Values in bold are this page's own; the others come from Document Settings. "
                               "A value chosen here applies to this page only."));
    hint->setWordWrap(true);
    hint->setMaximumWidth(340);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    m_reset = buttons->addButton(tr("Use Document Settings"), QDialogButtonBox::ResetRole);
    m_reset->setAutoDefault(false);
    connect(m_reset, &QPushButton::clicked, this, [this] {
        if (m_own) {
            m_own.reset();
            emit marginsChanged(std::nullopt);
        }
        setColumns(std::nullopt);
        refresh();
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &PageSettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &PageSettingsDialog::reject);

    auto *stack = new QVBoxLayout(this);
    stack->setContentsMargins(24, 16, 24, 16);
    stack->setSpacing(12);
    stack->addWidget(heading);
    stack->addLayout(grid);
    stack->addWidget(hint);
    stack->addWidget(buttons);
    refresh();
}

void PageSettingsDialog::refresh()
{
    m_refreshing = true;
    const Margins m = margins();
    for (auto [box, value] : {std::pair{m_top, m.top}, std::pair{m_bottom, m.bottom},
                              std::pair{m_left, m.left}, std::pair{m_right, m.right}}) {
        box->setText(Length::format(value, m_unit));
        setBold(box, m_own.has_value());
    }
    m_columns->clear();
    m_columns->addItem(tr("Document’s: %1").arg(m_documentColumns.count));
    for (int n = 1; n <= kMostColumns; ++n)
        m_columns->addItem(QString::number(n));
    m_columns->setCurrentIndex(m_ownColumns ? std::clamp(m_ownColumns->count, 1, kMostColumns) : 0);
    setBold(m_columns, m_ownColumns.has_value());
    m_gap->setText(pt(columns().gap));
    setBold(m_gap, m_ownColumns.has_value());
    m_gap->setEnabled(columns().count > 1);
    const long n = std::lround(LineLength::charactersPerLine(m_pageWidth - m.left - m.right, columns(),
                                                             m_averageCharacter));
    m_lineLength->setText(tr("About %1 characters a line").arg(n));
    m_plainBox->setChecked(m_plain);
    m_reset->setEnabled(m_own || m_ownColumns);
    m_refreshing = false;
}

void PageSettingsDialog::setColumns(const std::optional<Columns> &c)
{
    const std::optional<Columns> mine = unlessSame(c, m_documentColumns);
    if (mine != m_ownColumns) {
        m_ownColumns = mine;
        emit columnsChanged(mine);
    }
}

void PageSettingsDialog::readBoxes()
{
    bool ok = true;
    // The gap, in points.
    if (m_gap->text().trimmed() != pt(columns().gap)) {
        const std::optional<Scaled> gap = Length::parse(m_gap->text(), Unit::pt);
        if (gap) {
            Columns c = columns();
            c.gap = *gap;
            setColumns(c);
        } else {
            ok = false;
        }
    }
    // The margins, in the region's unit; each box only if it was changed.
    Margins m = margins();
    auto read = [&](QLineEdit *box, Scaled &value) {
        const QString text = box->text().trimmed();
        if (text == Length::format(value, m_unit))
            return;
        if (const std::optional<Scaled> sp = Length::parse(text, m_unit))
            value = *sp;
        else
            ok = false;
    };
    read(m_top, m.top);
    read(m_bottom, m.bottom);
    read(m_left, m.left);
    read(m_right, m.right);
    if (m.left + m.right > m_pageWidth - kLeastText || m.top + m.bottom > m_pageHeight - kLeastText) {
        ok = false;                    // no room left for text: keep the margins as they were
        m = margins();
    }
    if (!ok)
        QApplication::beep();
    setMargins(m);
}

void PageSettingsDialog::setMargins(const Margins &m)
{
    if (!(m == margins())) {
        m_own = unlessSame(std::optional<Margins>(m), m_documentMargins);
        emit marginsChanged(m_own);
    }
}

void PageSettingsDialog::bestLineLength()
{
    readBoxes();                       // first keep a margin or gap being typed
    Margins m = margins();
    const LineLength::Sides sides =
        LineLength::bestMargins(m_pageWidth, m.left, m.right, columns(), m_averageCharacter, m_unit);
    m.left = sides.left;
    m.right = sides.right;
    setMargins(m);
    refresh();
}

void PageSettingsDialog::accept()
{
    readBoxes();
    m_closing = true;
    QDialog::accept();
}

void PageSettingsDialog::reject()
{
    m_closing = true;
    if (m_plain != m_originalPlain) {
        m_plain = m_originalPlain;
        emit plainChanged(m_plain);
    }
    if (m_own != m_originalMargins) {
        m_own = m_originalMargins;
        emit marginsChanged(m_own);
    }
    if (m_ownColumns != m_originalColumns) {
        m_ownColumns = m_originalColumns;
        emit columnsChanged(m_ownColumns);
    }
    QDialog::reject();
}
