#include "ui/MathPalette.h"

#include <QApplication>
#include <QCloseEvent>
#include <QGridLayout>
#include <QScreen>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {

constexpr int kColumns = 12;

// The palette's look: yellow on navy, large, nothing dimmed.
const char *const kStyle =
    "MathPalette { background: #102060; }"
    "QLabel { color: #FFDD33; font-weight: bold; font-size: 15px; }"
    "QToolButton { color: #FFDD33; background: #102060; border: 1px solid #FFDD33; border-radius: 4px;"
    "  font-size: 22px; min-width: 38px; min-height: 38px; max-height: 38px; }"
    "QToolButton:hover { background: #24409A; }"
    "QToolButton:pressed { color: #102060; background: #FFDD33; }"
    "QToolTip { color: #102060; background: #FFDD33; font-size: 15px; border: 1px solid #102060; }";

bool isGreek(const QString &symbol)
{
    return !symbol.isEmpty() && symbol[0].unicode() >= 0x0370 && symbol[0].unicode() < 0x0400;
}

}  // namespace

MathPalette *MathPalette::shared()
{
    // Made the first time it is wanted and kept until TX quits (its parent is none,
    // so Qt doesn't delete it; it lives as long as the program, as a singleton does).
    static MathPalette *palette = new MathPalette;
    return palette;
}

MathPalette::MathPalette()
    : QWidget(nullptr, Qt::Tool | Qt::WindowStaysOnTopHint)
{
    setWindowTitle(tr("Math Symbols"));
    // A click on the palette leaves the keyboard with the document.
    setAttribute(Qt::WA_ShowWithoutActivating);
    setFocusPolicy(Qt::NoFocus);
    setStyleSheet(kStyle);
    setAttribute(Qt::WA_StyledBackground);

    // Two things, one shown at a time: the palette's contents, and the tab it shrinks to.
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    m_content = new QWidget;
    outer->addWidget(m_content);
    m_tab = new QToolButton;
    m_tab->setText(QString::fromUtf8("Σ  ") + tr("Math Symbols"));
    m_tab->setToolTip(tr("Show the math symbols again"));
    m_tab->setFocusPolicy(Qt::NoFocus);
    m_tab->setStyleSheet("QToolButton { font-size: 15px; font-weight: bold; border: none; padding: 6px 12px;"
                         "  min-width: 0; min-height: 0; max-height: 999px; }");
    connect(m_tab, &QToolButton::clicked, this, [this] { expand(); });
    outer->addWidget(m_tab);
    m_tab->hide();

    auto *layout = new QVBoxLayout(m_content);
    layout->setContentsMargins(10, 8, 10, 10);
    layout->setSpacing(4);
    m_mode = new QLabel;
    m_mode->setStyleSheet("font-size: 17px;");
    layout->addWidget(m_mode);

    using A = PageCanvas::MathAction;
    // A grid per section; C++ idiom: a lambda that makes one and puts it in the layout.
    auto section = [&](const QString &title) {
        heading(layout, title);
        auto *grid = new QGridLayout;
        grid->setSpacing(3);
        layout->addLayout(grid);
        return grid;
    };
    int row = 0, column = 0;
    auto next = [&]() { row = 0; column = 0; };

    QGridLayout *grid = section(tr("Structures"));
    add(grid, row, column, "√", tr("Square root, \\sqrt: type under the sign (↑ for a degree)"), A::Radical);
    add(grid, row, column, "∛", tr("Root with a degree, \\sqrt[n]: type the degree, then ↓ or Tab"), A::RootWithDegree);
    add(grid, row, column, "a⁄b", tr("Fraction, \\frac: the numerator, then ↓ or Tab for the denominator"), A::Fraction);
    add(grid, row, column, "x²", tr("Superscript (the ^ key)"), A::Superscript);
    add(grid, row, column, "x₂", tr("Subscript (the _ key)"), A::Subscript);
    add(grid, row, column, "(⋮)", tr("Matrix, \\pmatrix: & for the next cell (or a new column), \\\\ for a new row"),
        A::Matrix);
    add(grid, row, column, "[⋮]", tr("Matrix in brackets, \\bmatrix: & for the next cell, \\\\ for a new row"),
        A::BracketMatrix);
    add(grid, row, column, "[⋮|⋮]", tr("Augmented matrix [A | b], \\begin{array}{cc|c}: & for the next cell, \\\\ for a new row"),
        A::AugmentedMatrix);

    next();
    grid = section(tr("Big operators"));
    for (const MathSymbol &s : MathSymbols::all())
        if (s.mathClass == MathClass::Op)
            add(grid, row, column, s.symbol,
                "\\" + s.name + tr(": type its lower limit, then → for the upper; or leave the dashed boxes empty"),
                A::BigOperatorLimits, s);

    next();
    grid = section(tr("On the keyboard"));
    for (const char *key : {"+", "-", "*", "=", "<", ">", "(", ")", "[", "]", "|", "/", ",", ";", ":", "!", "?", "."}) {
        const std::optional<MathSymbol> s = MathSymbols::forKey(QChar(QLatin1Char(*key)));
        if (s)
            add(grid, row, column, s->symbol, tr("The %1 key").arg(QString(QLatin1Char(*key))), A::Symbol, *s);
    }

    next();
    grid = section(tr("Relations"));
    for (const MathSymbol &s : MathSymbols::all())
        if (s.mathClass == MathClass::Rel)
            add(grid, row, column, s.symbol, "\\" + s.name, A::Symbol, s);

    next();
    grid = section(tr("Operations"));
    for (const MathSymbol &s : MathSymbols::all())
        if (s.mathClass == MathClass::Bin)
            add(grid, row, column, s.symbol, "\\" + s.name, A::Symbol, s);

    next();
    grid = section(tr("Greek"));
    for (const MathSymbol &s : MathSymbols::all())
        if (s.mathClass == MathClass::Ord && isGreek(s.symbol))
            add(grid, row, column, s.symbol, "\\" + s.name, A::Symbol, s);

    next();
    grid = section(tr("Other symbols"));
    for (const MathSymbol &s : MathSymbols::all())
        if ((s.mathClass == MathClass::Ord && !isGreek(s.symbol)) || s.mathClass == MathClass::Open
            || s.mathClass == MathClass::Close || s.mathClass == MathClass::Inner)
            add(grid, row, column, s.symbol, "\\" + s.name, A::Symbol, s);

    auto *hint = new QLabel(tr("Type \\ and a TeX name (\\alpha, \\le, \\sum) for any of these.\n"
                               "Tab: the next empty box.  In a matrix, & the next cell, \\\\ a new row.\n"
                               "$, Return or Escape: end the formula."));
    hint->setStyleSheet("font-weight: normal; font-size: 14px;");
    layout->addSpacing(4);
    layout->addWidget(hint);
}

void MathPalette::heading(QVBoxLayout *layout, const QString &title)
{
    layout->addSpacing(4);
    layout->addWidget(new QLabel(title));
}

void MathPalette::add(QGridLayout *grid, int &row, int &column, const QString &label, const QString &tip,
                      PageCanvas::MathAction action, const MathSymbol &symbol)
{
    auto *button = new QToolButton;
    button->setText(label);
    button->setToolTip(tip);
    button->setFocusPolicy(Qt::NoFocus);
    // Qt idiom: the lambda keeps copies of what it needs ([=]); it runs on each click.
    connect(button, &QToolButton::clicked, this, [action, symbol] {
        if (PageCanvas *canvas = PageCanvas::current())
            canvas->mathCommand(action, symbol);
    });
    grid->addWidget(button, row, column);
    if (++column == kColumns) {
        column = 0;
        ++row;
    }
}

void MathPalette::showBeside(QWidget *window, bool display)
{
    m_mode->setText(display ? tr("Displayed formula ($$…$$)") : tr("Formula in the line ($…$)"));
    m_window = window;
    if (isVisible())
        return;                         // already up (whole, or as the tab)
    // A new start of math mode shows the whole palette, even if it was left as the tab.
    if (m_collapsed)
        setCollapsed(false);
    placeBeside(window);
    show();
}

void MathPalette::closeEvent(QCloseEvent *event)
{
    // The red button: math mode goes on, so the palette shrinks to its tab rather than
    // going away. (hide(), when math mode ends, doesn't come here.)
    event->ignore();
    collapse();
}

void MathPalette::setCollapsed(bool collapsed)
{
    m_collapsed = collapsed;
    m_content->setVisible(!collapsed);
    m_tab->setVisible(collapsed);
    // The tab has no title bar. Changing a window's flags hides it, so the caller
    // shows it again.
    setWindowFlag(Qt::FramelessWindowHint, collapsed);
    adjustSize();
}

void MathPalette::collapse()
{
    setCollapsed(true);
    // In the bottom-right corner of the screen the document is on.
    QScreen *screen = m_window ? m_window->screen() : this->screen();
    const QRect area = screen->availableGeometry();
    move(area.right() - width() - 12, area.bottom() - height() - 12);
    show();
}

void MathPalette::expand()
{
    setCollapsed(false);
    if (m_window)
        placeBeside(m_window);
    show();
}

void MathPalette::placeBeside(QWidget *window)
{
    adjustSize();
    // To the right of the window if there is room; otherwise at the screen's right edge.
    const QRect frame = window->frameGeometry();
    const QRect screen = window->screen()->availableGeometry();
    QPoint at(frame.right() + 8, frame.top());
    if (at.x() + width() > screen.right())
        at.setX(screen.right() - width() - 8);
    at.setY(std::clamp(at.y(), screen.top(), std::max(screen.top(), screen.bottom() - height())));
    move(at);
}
