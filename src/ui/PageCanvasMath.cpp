// PageCanvas, continued: math mode. TeX's $ starts a formula; inside it the keys and
// the symbol palette build the formula (model/Math.h), which the typesetter sets with
// TeX's rules (layout/MathLayout.h). The formula is one character of the text, which
// carries the formula in its settings, as a footnote mark carries its footnote.

#include "ui/PageCanvas.h"

#include "model/TextEditor.h"
#include "ui/Document.h"

#include <QApplication>
#include <QGlyphRun>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace {

double spToBp(Scaled sp)
{
    return double(sp) / kSpPerPoint * 7200.0 / 7227.0;
}

// The colors of math mode: the user's yellow on navy, at full strength.
const QColor kNavy(16, 32, 96);
const QColor kYellow(255, 221, 51);
const QColor kRed(214, 0, 0);

}  // namespace

// MARK: - Entering and leaving

bool PageCanvas::mathIsDisplay() const
{
    if (!m_math || m_math->character >= m_file.styles.size())
        return false;
    const CharStyle &style = m_file.styles[m_math->character];
    return style && style->math && style->math->display;
}

void PageCanvas::toggleMathMode()
{
    if (!m_document)
        return;
    if (m_math) {
        leaveMathMode(true);
        return;
    }
    const QString &text = m_file.text;
    auto isFormula = [&](int c) {
        return c >= 0 && c < text.size() && text[c] == QChar(LineBuilder::mathMark) && c < m_file.styles.size()
               && m_file.styles[c] && m_file.styles[c]->math;
    };
    // Beside a formula (and nothing selected): back into it.
    if (!hasSelection()) {
        if (isFormula(m_caret - 1)) {
            const MathFormula &f = *m_file.styles[m_caret - 1]->math;
            enterMath(m_caret - 1, MathPlace{{}, int(f.list.size())});
            return;
        }
        if (isFormula(m_caret)) {
            enterMath(m_caret, MathPlace{});
            return;
        }
    }
    // A new formula: displayed in an empty paragraph, in the line otherwise.
    m_caret = m_anchor = std::max(m_caret, m_anchor);
    const int start = int(text.lastIndexOf('\n', std::max(0, m_caret - 1)) + 1);
    const int startOfParagraph = (m_caret > 0 && text[m_caret - 1] == '\n') ? m_caret : start;
    const int end = text.indexOf('\n', m_caret) < 0 ? int(text.size()) : int(text.indexOf('\n', m_caret));
    const bool display = startOfParagraph == end;
    auto formula = std::make_shared<const MathFormula>(MathFormula{MathList(), display});
    edit(display ? tr("Displayed Formula") : tr("Formula"), false, [&](TextEditor &editor) {
        // The formula takes the size of the text around it, and carries the formula.
        CharacterOverrides style = editor.typingStyle().value_or(CharacterOverrides());
        style.math = formula;
        editor.setTypingStyle(style);
        editor.type(QString(QChar(LineBuilder::mathMark)));
        return true;
    });
    if (m_caret > 0 && isFormula(m_caret - 1))
        enterMath(m_caret - 1, MathPlace{});
}

void PageCanvas::enterMath(int character, const MathPlace &place)
{
    m_math = MathEditing{character, place, QString()};
    ++m_mathVisits;
    // The text's insertion point just after the formula: where typing goes on after it.
    m_caret = m_anchor = character + 1;
    if (m_document)
        m_document->endTyping();
    emit mathModeChanged(true, mathIsDisplay());
    showCaret();
}

void PageCanvas::leaveMathMode(bool forward)
{
    if (!m_math)
        return;
    const int c = m_math->character;
    const bool display = mathIsDisplay();
    m_math.reset();
    emit mathModeChanged(false, false);
    if (!forward) {
        moveCaret(c, false);
        return;
    }
    if (!display) {
        moveCaret(c + 1, false);
        return;
    }
    // After a display, the text goes on in the next paragraph (a new one at the end).
    const QString &text = m_file.text;
    if (c + 1 < text.size() && text[c + 1] == '\n') {
        moveCaret(c + 2, false);
        return;
    }
    m_caret = m_anchor = c + 1;
    edit(tr("Typing"), false, [](TextEditor &e) {
        e.newParagraph();
        return true;
    });
}

// Leaves math mode once the edit in progress is done. Keys typed quickly can arrive
// before the timer fires, and may already have left this formula and entered
// another; the timer then leaves only if math mode is still on the same visit.
// (The lambda captures visit and forward by value, like a block copying its variables.)
void PageCanvas::leaveLater(bool forward)
{
    const int visit = m_mathVisits;
    QTimer::singleShot(0, this, [this, visit, forward] {
        if (m_math && m_mathVisits == visit)
            leaveMathMode(forward);
    });
}

void PageCanvas::checkMathMode()
{
    if (!m_math)
        return;
    const int c = m_math->character;
    const bool there = c < m_file.text.size() && m_file.text[c] == QChar(LineBuilder::mathMark)
                       && c < m_file.styles.size() && m_file.styles[c] && m_file.styles[c]->math;
    if (!there) {
        m_math.reset();
        emit mathModeChanged(false, false);
    }
}

// MARK: - Changing the formula

void PageCanvas::mathEdit(const QString &title, const std::function<bool(MathEditor &)> &change)
{
    if (!m_document || !m_math)
        return;
    TXFile changed = m_document->file();
    const int c = m_math->character;
    if (c >= changed.styles.size() || !changed.styles[c] || !changed.styles[c]->math) {
        leaveMathMode(false);
        return;
    }
    MathFormula formula = *changed.styles[c]->math;
    MathEditor editor(formula, m_math->place);
    if (!change(editor)) {
        QApplication::beep();
        return;
    }
    m_math->place = editor.place();
    if (formula == *changed.styles[c]->math) {
        showCaret();                         // only the insertion point moved
        return;
    }
    changed.styles[c]->math = std::make_shared<const MathFormula>(formula);
    m_document->change(title, changed, true);    // lays out again
    showCaret();
}

void PageCanvas::mathCommand(MathAction action, const MathSymbol &symbol)
{
    if (!m_math)
        toggleMathMode();
    if (!m_math)
        return;
    m_math->command.clear();
    mathEdit(tr("Typing"), [&](MathEditor &e) {
        switch (action) {
        case MathAction::Symbol:         e.insertSymbol(symbol); break;
        case MathAction::BigOperator:    e.insertBigOperator(symbol); break;
        case MathAction::BigOperatorLimits: e.insertBigOperator(symbol, true); break;
        case MathAction::Radical:        e.insertRadical(); break;
        case MathAction::RootWithDegree: e.insertRadical(); e.moveUp(); break;
        case MathAction::Fraction:       e.insertFraction(); break;
        case MathAction::Superscript:    e.addScript(true); break;
        case MathAction::Subscript:      e.addScript(false); break;
        case MathAction::Matrix:         e.insertMatrix("pmatrix", 2, 2); break;
        case MathAction::BracketMatrix:  e.insertMatrix("bmatrix", 2, 2); break;
        case MathAction::AugmentedMatrix:
            // LaTeX's way: \left[ \begin{array}{cc|c} ... \end{array} \right]
            e.insertFence("[");
            e.insertMatrix("array", 2, 3, "cc|c");
            break;
        }
        return true;
    });
    setFocus();
}

// A TeX name typed after a backslash, ended by a space or any other key: \alpha, \le,
// \sum, \sqrt, \frac.
void PageCanvas::finishMathCommand()
{
    if (!m_math || m_math->command.isEmpty())
        return;
    const QString name = m_math->command.mid(1);
    m_math->command.clear();
    if (name.isEmpty()) {
        update();
        return;
    }
    if (const QString accent = MathSymbols::accentNamed(name); !accent.isEmpty()) {
        mathEdit(tr("Typing"), [&](MathEditor &e) { e.insertAccent(accent); return true; });
    } else if (name == "mathrm" || name == "text") {
        mathEdit(tr("Typing"), [](MathEditor &e) { e.insertRoman(); return true; });
    } else if (name == "sqrt") {
        mathCommand(MathAction::Radical);
    } else if (name == "frac") {
        mathCommand(MathAction::Fraction);
    } else if (MathAtom::isMatrixEnvironment(name) && name != "array") {
        mathEdit(tr("Typing"), [&](MathEditor &e) { e.insertMatrix(name, 2, 2); return true; });
    } else if (const MathSymbol *s = MathSymbols::named(name)) {
        mathCommand(s->mathClass == MathClass::Op ? MathAction::BigOperator : MathAction::Symbol, *s);
    } else {
        QApplication::beep();               // a name TX doesn't know
        update();
    }
}

// Characters typed in a formula: symbols, with TeX's ^, _, ' and \.
void PageCanvas::mathTyped(const QString &text)
{
    for (int i = 0; i < text.size(); ++i) {
        if (!m_math)
            return;
        const QChar c = text[i];
        if (!m_math->command.isEmpty()) {
            if (c.isLetter() && c.unicode() < 0x80) {
                m_math->command += c;
                update();
                continue;
            }
            if (m_math->command == "\\left" && !c.isSpace()) {
                // \left( and the like: both delimiters, grown to fit, and in between them.
                m_math->command.clear();
                const QString opening{c};
                mathEdit(tr("Typing"), [&](MathEditor &e) { e.insertFence(opening); return true; });
                continue;
            }
            if (m_math->command == "\\" && c == '\\') {
                // \\ in a matrix: a new row.
                m_math->command.clear();
                mathEdit(tr("Typing"), [](MathEditor &e) { return e.newRow(); });
                continue;
            }
            if (m_math->command == "\\" && !c.isSpace()) {
                // \{ and \}: one character after the backslash.
                m_math->command += c;
                finishMathCommand();
                continue;
            }
            finishMathCommand();
            if (c.isSpace())
                continue;                    // the space only ended the name
        }
        if (c == '$') {
            leaveMathMode(true);
            return;
        }
        if (c.isSpace())
            continue;                        // TeX ignores spaces in math
        if (c == '&') {
            // In a matrix, TeX's &: the next cell (a new column after the last).
            mathEdit(tr("Typing"), [](MathEditor &e) { return e.nextCell(); });
        } else if (c == '\\') {
            m_math->command = "\\";
            update();
        } else if (c == '^' || c == '_') {
            mathCommand(c == '^' ? MathAction::Superscript : MathAction::Subscript);
        } else if (c == '\'') {
            // f': the font's prime, which sits high already (U+2032).
            mathCommand(MathAction::Symbol, *MathSymbols::named("prime"));
        } else if (std::optional<MathSymbol> key = MathSymbols::forKey(c)) {
            mathCommand(MathAction::Symbol, *key);
        } else if (c.isPrint()) {
            // A symbol typed some other way (Option-P for π on the Mac).
            int units = 1;
            if (c.isHighSurrogate() && i + 1 < text.size())
                units = 2;
            const QString symbol = text.mid(i, units);
            i += units - 1;
            const MathSymbol *known = MathSymbols::forSymbol(symbol);
            if (known && known->mathClass == MathClass::Op)
                mathCommand(MathAction::BigOperator, *known);
            else
                mathCommand(MathAction::Symbol, known ? *known : MathSymbol{QString(), symbol, MathClass::Ord});
        }
    }
}

bool PageCanvas::mathKeyPress(QKeyEvent *event)
{
    if (!m_math)
        return false;
    if (event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))
        return false;                        // Command keys: the menus'
    const int key = event->key();
    // A name being typed: Backspace takes back a letter, Escape forgets it.
    if (!m_math->command.isEmpty()) {
        if (key == Qt::Key_Backspace) {
            m_math->command.chop(1);
            update();
            return true;
        }
        if (key == Qt::Key_Escape) {
            m_math->command.clear();
            update();
            return true;
        }
        if (key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Tab) {
            finishMathCommand();
            return true;
        }
        // Any other key that isn't a character (an arrow) ends the name first.
        if (event->text().isEmpty() || !event->text()[0].isPrint())
            finishMathCommand();
    }
    switch (key) {
    case Qt::Key_Escape:
    case Qt::Key_Return:
    case Qt::Key_Enter:
        leaveMathMode(true);
        return true;
    case Qt::Key_Left:
        mathEdit(tr("Typing"), [this](MathEditor &e) {
            if (!e.moveLeft())
                leaveLater(false);   // out the front
            return true;
        });
        return true;
    case Qt::Key_Right:
        mathEdit(tr("Typing"), [this](MathEditor &e) {
            if (!e.moveRight())
                leaveLater(true);    // out the end
            return true;
        });
        return true;
    case Qt::Key_Up:
        mathEdit(tr("Typing"), [](MathEditor &e) { return e.moveUp(); });
        return true;
    case Qt::Key_Down:
        mathEdit(tr("Typing"), [](MathEditor &e) { return e.moveDown(); });
        return true;
    case Qt::Key_Home:
        mathEdit(tr("Typing"), [](MathEditor &e) { e.moveToStart(); return true; });
        return true;
    case Qt::Key_End:
        mathEdit(tr("Typing"), [](MathEditor &e) { e.moveToEnd(); return true; });
        return true;
    case Qt::Key_Tab:
        mathEdit(tr("Typing"), [](MathEditor &e) { return e.nextSlot(false); });
        return true;
    case Qt::Key_Backtab:
        mathEdit(tr("Typing"), [](MathEditor &e) { return e.nextSlot(true); });
        return true;
    case Qt::Key_Backspace:
    case Qt::Key_Delete: {
        const int c = m_math->character;
        const bool empty = c < m_file.styles.size() && m_file.styles[c] && m_file.styles[c]->math
                           && m_file.styles[c]->math->list.empty();
        if (empty) {
            // An empty formula: Backspace takes it away, and math mode ends.
            m_math.reset();
            emit mathModeChanged(false, false);
            m_caret = c + 1;
            m_anchor = c;
            edit(tr("Typing"), true, [](TextEditor &e) { return e.deleteSelection(); });
            return true;
        }
        const bool back = key == Qt::Key_Backspace;
        mathEdit(tr("Typing"), [back](MathEditor &e) { return back ? e.deleteBackward() : e.deleteForward(); });
        return true;
    }
    default:
        break;
    }
    if (!event->text().isEmpty()) {
        mathTyped(event->text());
        return true;
    }
    return false;
}

// MARK: - Where formulas are

std::optional<PageCanvas::MathSpot> PageCanvas::mathSpot(int character) const
{
    const double k = scale();
    for (const Typesetter::PlacedLine &l : m_typesetter.lines()) {
        if (character < l.paragraphStart + l.line.start || character > l.paragraphStart + l.line.end)
            continue;
        for (const LineItem &item : l.line.items) {
            if (item.kind != LineItem::Kind::Math || l.paragraphStart + item.start != character || !item.math)
                continue;
            const QRectF page = pageRect(l.page);
            return MathSpot{item.math, QPointF(page.left() + spToBp(l.left + item.x) * k,
                                               page.top() + spToBp(l.baseline()) * k)};
        }
    }
    return std::nullopt;
}

int PageCanvas::mathAt(const QPointF &point, MathPlace *place) const
{
    const double k = scale();
    for (const Typesetter::PlacedLine &l : m_typesetter.lines()) {
        const QRectF page = pageRect(l.page);
        const double baseline = page.top() + spToBp(l.baseline()) * k;
        for (const LineItem &item : l.line.items) {
            if (item.kind != LineItem::Kind::Math || !item.math)
                continue;
            const MathBox &box = *item.math;
            const double left = page.left() + spToBp(l.left + item.x) * k;
            const QRectF r(left - 2, baseline - spToBp(box.height) * k - 2, spToBp(box.width) * k + 4,
                           spToBp(box.height + box.depth) * k + 4);
            if (!r.contains(point))
                continue;
            if (place) {
                // The point in the box's sp, y upward.
                const double perSp = spToBp(kSpPerPoint) * k / kSpPerPoint;
                *place = box.nearest(Scaled((point.x() - left) / perSp), Scaled((baseline - point.y()) / perSp));
            }
            return l.paragraphStart + item.start;
        }
    }
    return -1;
}

QRectF PageCanvas::mathCaretRect() const
{
    if (!m_math)
        return QRectF();
    const std::optional<MathSpot> spot = mathSpot(m_math->character);
    if (!spot)
        return QRectF();
    const double k = scale();
    const MathBox::Caret *c = spot->box->caret(m_math->place);
    if (!c && !spot->box->carets.isEmpty())
        c = &spot->box->carets.last();
    if (!c)
        return QRectF(spot->origin.x(), spot->origin.y() - 8, 2, 10);
    const double x = spot->origin.x() + spToBp(c->x) * k;
    const double top = spot->origin.y() - spToBp(c->y + c->height) * k;
    const double bottom = spot->origin.y() - spToBp(c->y - c->depth) * k;
    const double w = std::max(2.0, std::round(scale() * 1.5));
    return QRectF(x - w / 2, top, w, bottom - top);
}

// MARK: - Drawing

// A formula's glyphs and rules; on the screen also its empty slots, as yellow boxes
// edged in navy (dashed for slots that may stay empty, shown only while editing it).
void PageCanvas::drawMathBox(QPainter &p, const MathBox &box, const QPointF &origin, double k, bool screen,
                             bool editing) const
{
    if (!box.font)
        return;
    const QRawFont &raw = box.font->rawFont();
    const double upem = box.font->unitsPerEm();
    auto px = [&](Scaled x) { return origin.x() + spToBp(x) * k; };
    auto py = [&](Scaled y) { return origin.y() - spToBp(y) * k; };
    p.save();                                // the pen and brush are put back at the end
    if (screen) {
        for (const MathBox::Slot &s : box.placeholders) {
            if (s.optional && !editing)
                continue;
            const QRectF r(px(s.x), py(s.y + s.height), spToBp(s.width) * k, spToBp(s.height + s.depth) * k);
            QPen pen(kNavy, std::max(1.0, k * 0.6));
            if (s.optional)
                pen.setStyle(Qt::DashLine);
            p.setPen(pen);
            p.setBrush(kYellow);
            p.drawRect(r);
            p.setBrush(Qt::NoBrush);
        }
    }
    for (const MathBox::Glyph &g : box.glyphs) {
        const double s = spToBp(g.size) * k / upem;
        QGlyphRun run;
        run.setRawFont(raw);
        run.setGlyphIndexes({g.glyph});
        run.setPositions({QPointF(0, 0)});
        p.save();
        p.translate(px(g.x), py(g.y));
        p.scale(s, s);
        p.setPen(Qt::black);
        p.drawGlyphRun(QPointF(0, 0), run);
        p.restore();
    }
    for (const MathBox::Rule &r : box.rules) {
        const double h = std::max(spToBp(r.height) * k, screen ? 1.0 : 0.0);
        p.fillRect(QRectF(px(r.x), py(r.y + r.height), spToBp(r.width) * k, h), Qt::black);
    }
    p.restore();
}

// The formula being edited: a navy frame around it, its insertion point in red, and a
// TeX name being typed shown above it.
void PageCanvas::drawMathEditing(QPainter &p, double k)
{
    if (!m_math)
        return;
    const std::optional<MathSpot> spot = mathSpot(m_math->character);
    if (!spot)
        return;
    const MathBox &box = *spot->box;
    const QRectF frame(spot->origin.x() - 3, spot->origin.y() - spToBp(box.height) * k - 3,
                       spToBp(box.width) * k + 6, spToBp(box.height + box.depth) * k + 6);
    p.setPen(QPen(kNavy, 1.5));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(frame, 3, 3);
    const QRectF caret = mathCaretRect();
    if (hasFocus() && m_caretOn && !caret.isEmpty())
        p.fillRect(caret, kRed);
    if (!m_math->command.isEmpty()) {
        QFont font = this->font();
        font.setPixelSize(18);
        font.setBold(true);
        p.setFont(font);
        const QFontMetricsF metrics(font);
        const QRectF r(caret.left(), frame.top() - metrics.height() - 10, metrics.horizontalAdvance(m_math->command) + 12,
                       metrics.height() + 6);
        p.setPen(Qt::NoPen);
        p.setBrush(kNavy);
        p.drawRoundedRect(r, 4, 4);
        p.setPen(kYellow);
        p.drawText(r, Qt::AlignCenter, m_math->command);
    }
}
