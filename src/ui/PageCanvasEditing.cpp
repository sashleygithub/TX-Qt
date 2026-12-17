// PageCanvas, continued: the insertion point, the selection, and editing the text with
// the keyboard and mouse (the second half of PageCanvasView.swift).

#include "ui/PageCanvas.h"

#include "layout/FontCatalog.h"

#include "model/TextEditor.h"
#include "platform/Platform.h"
#include "ui/Application.h"
#include "ui/Document.h"
#include "ui/FootnoteDialog.h"
#include "ui/IndexEntryDialog.h"

#include <QApplication>
#include <QClipboard>
#include <QMimeData>
#include <QContextMenuEvent>
#include <QMenu>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QTextBoundaryFinder>

#include <cmath>

namespace {

constexpr double kGap = 24;     // pixels of gray around and between the pages (as in PageCanvas.cpp)

double spToBp(Scaled sp)
{
    return double(sp) / kSpPerPoint * 7200.0 / 7227.0;
}

Scaled bpToSp(double bp)
{
    return Scaled(std::llround(bp * kSpPerPoint * 7227.0 / 7200.0));
}

}  // namespace

// MARK: - The document

void PageCanvas::setDocument(Document *document)
{
    m_document = document;
    // Each change to the document (typing, Undo, Revert, opening it) lays it out again.
    connect(document, &Document::changed, this, [this] {
        layOut(m_document->file());
        const int size = int(m_file.text.size());
        m_caret = std::min(m_caret, size);
        m_anchor = std::min(m_anchor, size);
        checkMathMode();
        update();
    });
    layOut(document->file());
}

// MARK: - Where things are

int PageCanvas::lineOf(int position) const
{
    // The last line that starts at or before the position. Where a line breaks at a
    // space, the place before the space is at the end of the line and the place after
    // it at the start of the next.
    const QList<Typesetter::PlacedLine> &lines = m_typesetter.lines();
    int found = 0;
    for (int i = 0; i < lines.size(); ++i) {
        if (lines[i].paragraphStart + lines[i].line.start > position)
            break;
        found = i;
    }
    return found;
}

Scaled PageCanvas::xOf(int position, const Typesetter::PlacedLine &placed) const
{
    // The distance from the column's left edge of the place after `position`
    // characters of the paragraph, on a line that holds it.
    for (const LineItem &item : placed.line.items) {
        if (item.kind == LineItem::Kind::Indent || item.kind == LineItem::Kind::Label)
            continue;                    // the insertion point goes after the indent and a number
        if (position <= item.start)
            return item.x;
        if (position < item.start + item.length) {
            if (item.kind == LineItem::Kind::Word) {
                const LineBuilder &b = item.builder ? *item.builder : *placed.builder;
                return item.x + b.offset(item.text, position - item.start);
            }
            return item.x;
        }
    }
    return placed.line.width;
}

int PageCanvas::positionAtX(Scaled x, const Typesetter::PlacedLine &placed) const
{
    // The place on a line nearest to `x`, as a position in the paragraph.
    for (const LineItem &item : placed.line.items) {
        if (x >= item.x + item.width)
            continue;
        if (item.kind == LineItem::Kind::Indent || item.kind == LineItem::Kind::Label)
            continue;
        if (item.kind == LineItem::Kind::Word) {
            const LineBuilder &b = item.builder ? *item.builder : *placed.builder;
            // (min: a hyphen added at a line break isn't a character of the text.)
            return item.start + std::min(item.length, b.characters(item.text, x - item.x));
        }
        return x < item.x + item.width / 2 ? item.start : item.start + item.length;   // the nearer side
    }
    return placed.line.end;
}

int PageCanvas::positionAt(const QPointF &point) const
{
    const QList<Typesetter::PlacedLine> &lines = m_typesetter.lines();
    if (lines.isEmpty())
        return 0;
    const double k = scale();
    // Which page: the one the point is on, or the nearest.
    const double stride = m_pageHeight * k + kGap;
    const int page = std::clamp(int(std::floor((point.y() - kGap / 2) / stride)), 0, m_typesetter.pageCount() - 1);
    const QRectF rect = pageRect(page);
    const Scaled x = bpToSp((point.x() - rect.left()) / k);
    const Scaled y = bpToSp((point.y() - rect.top()) / k);

    // The page's lines; on a page without any (left blank), the end of the page before.
    int first = -1, last = -1;
    for (int i = 0; i < lines.size(); ++i) {
        if (lines[i].page == page) {
            if (first < 0)
                first = i;
            last = i;
        }
    }
    if (first < 0) {
        int before = 0;
        for (int i = 0; i < lines.size(); ++i)
            if (lines[i].page < page)
                before = i;
        return lines[before].paragraphStart + lines[before].line.end;
    }
    // The column the point is in, or the nearest.
    int column = lines[first].column;
    Scaled distance = std::numeric_limits<Scaled>::max();
    for (int i = first; i <= last; ++i) {
        const Typesetter::PlacedLine &l = lines[i];
        const Scaled d = x < l.left ? l.left - x : (x > l.left + l.measure ? x - l.left - l.measure : 0);
        if (d < distance) {
            distance = d;
            column = l.column;
        }
    }
    // The first line in it whose letters reach below the point; or the last.
    int chosen = -1;
    for (int i = first; i <= last; ++i) {
        const Typesetter::PlacedLine &l = lines[i];
        if (l.column != column)
            continue;
        chosen = i;
        if (y <= l.baseline() + l.lineSpacing / 4)
            break;
    }
    const Typesetter::PlacedLine &l = lines[chosen];
    return l.paragraphStart + positionAtX(x - l.left, l);
}

QRectF PageCanvas::lineRect(const Typesetter::PlacedLine &l, Scaled x0, Scaled x1, double k) const
{
    // A band across part of a line, a line spacing tall, its baseline three quarters down.
    const QRectF page = pageRect(l.page);
    const double top = page.top() + spToBp(l.baseline() - l.lineSpacing * 3 / 4) * k;
    return QRectF(page.left() + spToBp(l.left + x0) * k, top, std::max(1.0, spToBp(x1 - x0) * k),
                  spToBp(l.lineSpacing) * k);
}

QRectF PageCanvas::caretRect() const
{
    if (m_math) {
        const QRectF r = mathCaretRect();
        if (!r.isEmpty())
            return r;
    }
    const QList<Typesetter::PlacedLine> &lines = m_typesetter.lines();
    if (lines.isEmpty())
        return QRectF();
    const Typesetter::PlacedLine &l = lines[lineOf(m_caret)];
    const Scaled x = xOf(m_caret - l.paragraphStart, l);
    QRectF r = lineRect(l, x, x, scale());
    r.setWidth(std::max(1.0, std::round(scale())));   // a hairline, a pixel or two wide
    // Outside a closing brace: after the brace, as the invisibles draw it (a light
    // "}" at nine tenths of the size of the letters before it).
    if (m_outsideBrace && m_caret > 0) {
        const LineBuilder *b = builderAt(m_caret - 1);
        QFont thin = font();
        thin.setPixelSize(std::max(5, int(std::lround(spToBp(b ? b->spec().size : l.builder->spec().size)
                                                       * scale() * 0.9))));
        thin.setWeight(QFont::Light);
        r.translate(QFontMetricsF(thin).horizontalAdvance('}'), 0);
    }
    return r;
}

// MARK: - Drawing

void PageCanvas::drawSelection(QPainter &p, double k)
{
    if (!hasSelection())
        return;
    const int from = std::min(m_caret, m_anchor), to = std::max(m_caret, m_anchor);
    // The Mac's text-selection color when TX has the keyboard; gray when it doesn't.
    // The system's color is pale already on the Mac (light blue) and strong elsewhere:
    // a strong one is mixed with white, so the black letters on it stay easy to read.
    QColor color = palette().color(QPalette::Active, QPalette::Highlight);
    if (color.lightness() < 170)
        color = QColor((color.red() + 2 * 255) / 3, (color.green() + 2 * 255) / 3, (color.blue() + 2 * 255) / 3);
    if (!hasFocus())
        color = QColor(196, 196, 196);         // (Find's panel has the keyboard, say): still easy to see
    for (const Typesetter::PlacedLine &l : m_typesetter.lines()) {
        const int start = l.paragraphStart + l.line.start, end = l.paragraphStart + l.line.end;
        if (to <= start || from > end || (from == end && !l.line.endsParagraph))
            continue;
        const Scaled x0 = xOf(std::max(from, start) - l.paragraphStart, l);
        // A selection that goes on past the line's end fills the rest of its column.
        const Scaled x1 = to > end ? l.measure : xOf(to - l.paragraphStart, l);
        p.fillRect(lineRect(l, x0, x1, k), color);
    }
}

void PageCanvas::drawCaret(QPainter &p, double k)
{
    if (m_math) {
        drawMathEditing(p, k);
        return;
    }
    if (!hasFocus() || hasSelection())
        return;
    const QRectF r = caretRect();
    // What the input method is composing (the accent of Option-E), underlined at the
    // insertion point until the letter comes.
    if (!m_preedit.isEmpty()) {
        const Typesetter::PlacedLine &l = m_typesetter.lines()[lineOf(m_caret)];
        QFont font = l.builder->shaper().designFont();
        font.setPixelSize(std::max(1, int(spToBp(l.builder->spec().size) * scale())));
        p.setFont(font);
        p.setPen(Qt::black);
        const QPointF at(r.left(), r.top() + r.height() * 3 / 4);
        p.drawText(at, m_preedit);
        p.drawLine(at + QPointF(0, 2), at + QPointF(QFontMetricsF(font).horizontalAdvance(m_preedit), 2));
        return;
    }
    if (m_caretOn)
        p.fillRect(r, Qt::black);
}

// MARK: - Editing

void PageCanvas::edit(const QString &title, bool typing, const std::function<bool(TextEditor &)> &change)
{
    if (!m_document)
        return;
    TXFile changed = m_document->file();       // a copy, changed and then handed back
    TextEditor editor(changed, m_caret, m_anchor);
    if (m_typingStyle)
        editor.setTypingStyle(*m_typingStyle);
    editor.setSpaceTyped(typing && m_spaceTyped);
    if (!change(editor)) {
        QApplication::beep();                  // nothing to do (Delete at the very start)
        return;
    }
    m_caret = editor.caret();
    m_anchor = editor.anchor();
    m_spaceTyped = editor.spaceTyped();
    m_outsideBrace = false;                    // what was typed outside the brace is before the caret now
    m_goalX = -1;
    m_document->change(title, changed, typing);    // lays out again (see setDocument)
    showCaret();
}

void PageCanvas::moveCaret(int position, bool extend)
{
    m_caret = std::clamp(position, 0, int(m_file.text.size()));
    m_typingStyle.reset();                     // the typing takes the settings of where it goes
    m_outsideBrace = false;
    m_spaceTyped = false;
    m_texCommand.clear();                      // a command half typed is forgotten
    if (!extend)
        m_anchor = m_caret;
    if (m_document)
        m_document->endTyping();               // typing after this is a new change for Undo
    showCaret();
    update();
}

bool PageCanvas::atClosingBrace() const
{
    TXFile copy = m_file;                      // (TextEditor works on a file it may change)
    return TextEditor(copy, m_caret, m_anchor).atClosingBrace();
}

// Outside a closing brace, typing has no settings of its own (roman, in the paragraph's
// font); back inside, it takes the run's again.
void PageCanvas::stepOutsideBrace(bool outside)
{
    m_outsideBrace = outside;
    if (outside)
        m_typingStyle = CharStyle();
    else
        m_typingStyle.reset();
    if (m_document)
        m_document->endTyping();
    showCaret();
}

void PageCanvas::showCaret()
{
    m_caretOn = true;
    m_blink.start();                           // restart: no blink just after a key
    update();
    // Scroll the insertion point into view, once the canvas has its new size.
    QTimer::singleShot(0, this, [this] {
        auto *scroll = parentWidget() ? qobject_cast<QScrollArea *>(parentWidget()->parentWidget()) : nullptr;
        if (!scroll)
            return;
        const QRectF r = caretRect();
        scroll->ensureVisible(int(r.center().x()), int(r.center().y()), 40, int(r.height() + 40));
    });
}

int PageCanvas::lineMove(int position, int by)
{
    const QList<Typesetter::PlacedLine> &lines = m_typesetter.lines();
    if (lines.isEmpty())
        return position;
    const int now = lineOf(position);
    const Typesetter::PlacedLine &here = lines[now];
    if (m_goalX < 0)                           // the column to keep to, from the first move
        m_goalX = here.left + xOf(position - here.paragraphStart, here);
    const int target = now + by;
    if (target < 0)
        return 0;
    if (target >= lines.size())
        return int(m_file.text.size());
    const Typesetter::PlacedLine &there = lines[target];
    return there.paragraphStart + positionAtX(m_goalX - there.left, there);
}

int PageCanvas::wordBoundary(int position, bool forward) const
{
    // Option-arrow (Ctrl-arrow elsewhere): to the end of this word or the next, or
    // the start of this one or the one before.
    const QString &text = m_file.text;
    auto letter = [&](int i) { return i >= 0 && i < text.size() && text[i].isLetterOrNumber(); };
    int p = position;
    if (forward) {
        while (p < text.size() && !letter(p))
            ++p;
        while (p < text.size() && (letter(p) || ((text[p] == '\'' || text[p] == QChar(0x2019)) && letter(p + 1))))
            ++p;
    } else {
        while (p > 0 && !letter(p - 1))
            --p;
        while (p > 0 && (letter(p - 1) || ((text[p - 1] == '\'' || text[p - 1] == QChar(0x2019)) && letter(p - 2))))
            --p;
    }
    return p;
}

void PageCanvas::keyPressEvent(QKeyEvent *event)
{
    // Math mode has keys of its own (PageCanvasMath.cpp); $ starts it, as in TeX.
    if (m_math) {
        if (!mathKeyPress(event))
            QWidget::keyPressEvent(event);
        return;
    }
    // A TeX command being typed (PageCanvasTeX.cpp) takes the keys it needs.
    if (texKeyPress(event))
        return;
    if (event->text() == "$" && !(event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))) {
        toggleMathMode();
        return;
    }
    const QList<Typesetter::PlacedLine> &lines = m_typesetter.lines();
    const int from = std::min(m_caret, m_anchor), to = std::max(m_caret, m_anchor);
    const QString &text = m_file.text;
    const bool lineReset = !(event->matches(QKeySequence::MoveToNextLine) || event->matches(QKeySequence::MoveToPreviousLine)
                             || event->matches(QKeySequence::SelectNextLine) || event->matches(QKeySequence::SelectPreviousLine));
    if (lineReset)
        m_goalX = -1;
    const Typesetter::PlacedLine *line = lines.isEmpty() ? nullptr : &lines[lineOf(m_caret)];

    // Qt idiom: QKeyEvent::matches compares the key with the system's own binding for
    // a standard action, so these are the Mac's keys on the Mac (Command-Left for the
    // start of the line, Option-Left for the word) and Windows' and Linux's elsewhere.
    // Moving: an arrow with a selection goes to that end of it.
    // At the end of a run with settings of its own, the insertion point has two places:
    // inside its closing brace and outside it. Right steps out before going on; Left
    // steps back in, and coming to the brace from the right, stops outside it first.
    //
    // Home and End go to the start or end of the line on every system (the Mac's own
    // programs scroll to the top or bottom of the document instead); with Command
    // (Ctrl on Linux and Windows), to the start or end of the document. Shift selects.
    const int homeEnd = event->key() == Qt::Key_Home ? -1 : event->key() == Qt::Key_End ? 1 : 0;
    Qt::KeyboardModifiers mods = event->modifiers();
    mods.setFlag(Qt::KeypadModifier, false);     // the Mac marks Home and End as keypad keys
    const Qt::KeyboardModifiers allowed = Qt::ShiftModifier | Qt::ControlModifier;
    if (homeEnd != 0 && (mods | allowed) == allowed) {
        int target = m_caret;
        if (mods & Qt::ControlModifier)
            target = homeEnd < 0 ? 0 : int(text.size());
        else if (line)
            target = line->paragraphStart + (homeEnd < 0 ? line->line.start : line->line.end);
        moveCaret(target, mods & Qt::ShiftModifier);
    } else if (event->matches(QKeySequence::MoveToPreviousChar)) {
        if (!hasSelection() && m_outsideBrace) {
            stepOutsideBrace(false);
        } else {
            moveCaret(hasSelection() ? from : TextEditor::previousCharacter(text, m_caret), false);
            if (atClosingBrace())
                stepOutsideBrace(true);
        }
    } else if (event->matches(QKeySequence::MoveToNextChar)) {
        if (!hasSelection() && !m_outsideBrace && atClosingBrace())
            stepOutsideBrace(true);
        else
            moveCaret(hasSelection() ? to : TextEditor::nextCharacter(text, m_caret), false);
    }
    else if (event->matches(QKeySequence::SelectPreviousChar))
        moveCaret(TextEditor::previousCharacter(text, m_caret), true);
    else if (event->matches(QKeySequence::SelectNextChar))
        moveCaret(TextEditor::nextCharacter(text, m_caret), true);
    else if (event->matches(QKeySequence::MoveToPreviousWord))
        moveCaret(wordBoundary(m_caret, false), false);
    else if (event->matches(QKeySequence::MoveToNextWord))
        moveCaret(wordBoundary(m_caret, true), false);
    else if (event->matches(QKeySequence::SelectPreviousWord))
        moveCaret(wordBoundary(m_caret, false), true);
    else if (event->matches(QKeySequence::SelectNextWord))
        moveCaret(wordBoundary(m_caret, true), true);
    else if (event->matches(QKeySequence::MoveToPreviousLine))
        moveCaret(lineMove(m_caret, -1), false);
    else if (event->matches(QKeySequence::MoveToNextLine))
        moveCaret(lineMove(m_caret, 1), false);
    else if (event->matches(QKeySequence::SelectPreviousLine))
        moveCaret(lineMove(m_caret, -1), true);
    else if (event->matches(QKeySequence::SelectNextLine))
        moveCaret(lineMove(m_caret, 1), true);
    else if (line && event->matches(QKeySequence::MoveToStartOfLine))
        moveCaret(line->paragraphStart + line->line.start, false);
    else if (line && event->matches(QKeySequence::MoveToEndOfLine))
        moveCaret(line->paragraphStart + line->line.end, false);
    else if (line && event->matches(QKeySequence::SelectStartOfLine))
        moveCaret(line->paragraphStart + line->line.start, true);
    else if (line && event->matches(QKeySequence::SelectEndOfLine))
        moveCaret(line->paragraphStart + line->line.end, true);
    else if (event->matches(QKeySequence::MoveToStartOfBlock))
        moveCaret(int(text.lastIndexOf('\n', std::max(0, m_caret - 1)) + 1), false);
    else if (event->matches(QKeySequence::MoveToEndOfBlock))
        moveCaret(text.indexOf('\n', m_caret) < 0 ? int(text.size()) : int(text.indexOf('\n', m_caret)), false);
    else if (event->matches(QKeySequence::MoveToStartOfDocument))
        moveCaret(0, false);
    else if (event->matches(QKeySequence::MoveToEndOfDocument))
        moveCaret(int(text.size()), false);
    else if (event->matches(QKeySequence::SelectStartOfDocument))
        moveCaret(0, true);
    else if (event->matches(QKeySequence::SelectEndOfDocument))
        moveCaret(int(text.size()), true);
    else if (event->matches(QKeySequence::MoveToPreviousPage))
        moveCaret(lineMove(m_caret, -40), false);
    else if (event->matches(QKeySequence::MoveToNextPage))
        moveCaret(lineMove(m_caret, 40), false);
    // Editing.
    // The word before (Option-Delete on the Mac, Ctrl+Backspace elsewhere), the word
    // after (Option-Fn-Delete, Ctrl+Delete), and the line before (Command-Delete on
    // the Mac, which reaches here only there: elsewhere Ctrl+Backspace is the word).
    else if (event->matches(QKeySequence::DeleteStartOfWord))
        edit(tr("Typing"), true, [this](TextEditor &e) {
            if (!e.hasSelection())
                e.select(wordBoundary(m_caret, false), m_caret);
            return e.deleteSelection() || e.deleteBackward();
        });
    else if (event->matches(QKeySequence::DeleteEndOfWord))
        edit(tr("Typing"), true, [this](TextEditor &e) {
            if (!e.hasSelection())
                e.select(m_caret, wordBoundary(m_caret, true));
            return e.deleteSelection() || e.deleteForward();
        });
    else if (line && event->key() == Qt::Key_Backspace && (event->modifiers() & Qt::ControlModifier))
        edit(tr("Typing"), true, [this, line](TextEditor &e) {
            if (!e.hasSelection())
                e.select(line->paragraphStart + line->line.start, m_caret);
            return e.deleteSelection() || e.deleteBackward();
        });
    else if (event->key() == Qt::Key_Backspace)
        edit(tr("Typing"), true, [](TextEditor &e) { return e.deleteBackward(); });
    else if (event->matches(QKeySequence::Delete))
        edit(tr("Typing"), true, [](TextEditor &e) { return e.deleteForward(); });
    else if (event->matches(QKeySequence::InsertLineSeparator))
        edit(tr("Typing"), true, [](TextEditor &e) {     // Shift-Return: LaTeX's \\ (a line break)
            e.type(QString(QChar(LineBuilder::newline)));
            return true;
        });
    else if (event->key() == Qt::Key_Space && (event->modifiers() & Platform::optionKey())) {
        // Option-Space (Ctrl+Space on Linux and Windows): a tie, TeX's ~ (a space where
        // no line breaks); with Shift too, a control space, TeX's \␣ (a space that a
        // period doesn't widen).
        const QChar space = (event->modifiers() & Qt::ShiftModifier) ? QChar(0x2004) : QChar(0x00A0);
        edit(tr("Typing"), true, [space](TextEditor &e) {
            e.type(QString(space));
            return true;
        });
    } else if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        edit(tr("Typing"), true, [](TextEditor &e) {
            e.newParagraph();
            return true;
        });
    else if (!event->text().isEmpty() && event->text()[0].isPrint()
             && !(event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))) {
        const QString typed = event->text();
        edit(tr("Typing"), true, [typed](TextEditor &e) {
            e.type(typed);
            return true;
        });
    } else {
        QWidget::keyPressEvent(event);         // not ours: up to the window (and its menus)
    }
}

void PageCanvas::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    setFocus();
    m_goalX = -1;
    // A click in a formula: math mode, with the insertion point there. Anywhere else
    // ends math mode.
    MathPlace place;
    if (const int formula = mathAt(event->position(), &place); formula >= 0) {
        if (m_math && m_math->character == formula) {
            m_math->place = place;
            m_math->command.clear();
            showCaret();
        } else {
            m_math.reset();
            enterMath(formula, place);
        }
        return;
    }
    if (m_math) {
        m_math.reset();
        emit mathModeChanged(false, false);
    }
    // A third click: the paragraph.
    if (m_doubleClickTime.isValid() && m_doubleClickTime.elapsed() < QApplication::doubleClickInterval()
        && (event->position() - m_doubleClickAt).manhattanLength() < 6) {
        m_doubleClickTime.invalidate();
        const QString &text = m_file.text;
        const int at = positionAt(event->position());
        const int end = text.indexOf('\n', at);
        m_anchor = int(text.lastIndexOf('\n', std::max(0, at - 1)) + 1);
        if (at > 0 && at <= text.size() && text[at - 1] == '\n')
            m_anchor = at;
        moveCaret(end < 0 ? int(text.size()) : end, true);
        return;
    }
    // The selection's character settings button.
    if (characterButtonRect().adjusted(-3, -3, 3, 3).contains(event->position())) {
        emit characterSettingsRequested();
        return;
    }
    // With the invisibles: a brace or an index marker.
    if (invisiblesClick(event->position()))
        return;
    // A footnote's letters (the last footnote line's baseline is on the bottom margin
    // guide: below its letters, the guide is grabbed).
    if (const int note = noteAt(event->position(), true); note >= 0) {
        editNote(note);
        return;
    }
    // A guide grabbed: drag the margins (with Shift, every page's).
    if (startMarginDrag(event->position(), event->modifiers() & Qt::ShiftModifier))
        return;
    for (int page = 0; page < m_typesetter.pageCount(); ++page) {
        if (pageButtonRect(page).adjusted(-2, -2, 2, 2).contains(event->position().toPoint())) {
            emit pageButtonClicked(page);
            return;
        }
    }
    for (const ParagraphButton &button : paragraphButtons()) {
        if (button.rect.adjusted(-3, -3, 3, 3).contains(event->position())) {
            emit paragraphButtonClicked(button.paragraph);
            return;
        }
    }
    // A footnote at the foot of a column, or a marginal note: change or remove it.
    if (const int note = noteAt(event->position()); note >= 0) {
        editNote(note);
        return;
    }
    // Shift-click extends the selection to the click.
    moveCaret(positionAt(event->position()), event->modifiers() & Qt::ShiftModifier);
}

void PageCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_spaceDrag) {
        dragSpace(event->position(), event->modifiers() & Qt::AltModifier);   // Option: no rounding
        return;
    }
    if (!m_dragEdges.isEmpty()) {
        // Option (Alt) held: no rounding, for fine control.
        dragMargins(event->position(), event->modifiers() & Qt::AltModifier);
        return;
    }
    // Dragging selects from where the button went down.
    if (event->buttons() & Qt::LeftButton)
        moveCaret(positionAt(event->position()), true);
    else
        updatePointer(event->position());
}

void PageCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    Q_UNUSED(event);
    if (endSpaceDrag())
        return;
    endMarginDrag();
}

void PageCanvas::mouseDoubleClickEvent(QMouseEvent *event)
{
    // A double-click selects the word.
    const int at = positionAt(event->position());
    const int start = wordBoundary(std::min(at + 1, int(m_file.text.size())), false);
    const int end = wordBoundary(start, true);
    m_anchor = start;
    moveCaret(end, true);
    m_doubleClickTime.start();
    m_doubleClickAt = event->position();
}

// Right-click (Control-click on the Mac): a misspelled word's guesses, the word's
// hyphenation, and Cut, Copy and Paste, as in the Swift TX.
void PageCanvas::contextMenuEvent(QContextMenuEvent *event)
{
    const int at = positionAt(event->pos());
    // A click outside the selection moves the insertion point there first.
    if (!(m_anchor != m_caret && at >= std::min(m_anchor, m_caret) && at <= std::max(m_anchor, m_caret)))
        moveCaret(at, false);
    QMenu menu(this);
    addSpellingItems(menu, at);
    menu.addAction(tr("Hyphenation\u2026"), this, [this, at] { showHyphenation(at); });
    menu.addSeparator();
    QAction *cutAction = menu.addAction(tr("Cut"), this, &PageCanvas::cut);
    QAction *copyAction = menu.addAction(tr("Copy"), this, &PageCanvas::copy);
    menu.addAction(tr("Paste"), this, &PageCanvas::paste);
    menu.addAction(tr("Paste and Match Style"), this, &PageCanvas::pasteAndMatchStyle);
    cutAction->setEnabled(m_anchor != m_caret);
    copyAction->setEnabled(m_anchor != m_caret);
    menu.exec(event->globalPos());
}

void PageCanvas::focusInEvent(QFocusEvent *event)
{
    QWidget::focusInEvent(event);
    becomeCurrent();
    showCaret();
}

void PageCanvas::focusOutEvent(QFocusEvent *event)
{
    QWidget::focusOutEvent(event);
    m_blink.stop();
    update();
}

void PageCanvas::inputMethodEvent(QInputMethodEvent *event)
{
    m_preedit = event->preeditString();
    const QString commit = event->commitString();
    if (m_math) {
        m_preedit.clear();
        if (!commit.isEmpty())
            mathTyped(commit);
        return;
    }
    // A TeX command's name being typed, or a backslash starting one: the letters go to
    // the name (on the Mac, letters with an accent menu, such as s and L, come here
    // rather than to keyPressEvent).
    if (!m_texCommand.isEmpty() || (commit.contains('\\') && Application::typesTeXCommands())) {
        m_preedit.clear();
        if (!commit.isEmpty())
            texTyped(commit);
        update();
        return;
    }
    // The Mac's accent menu (holding a letter down) replaces the letter just typed.
    if (event->replacementLength() > 0) {
        m_anchor = std::max(0, m_caret + event->replacementStart());
        m_caret = std::min(int(m_file.text.size()), m_anchor + event->replacementLength());
    }
    if (!commit.isEmpty())
        edit(tr("Typing"), true, [commit](TextEditor &e) {
            e.type(commit);
            return true;
        });
    update();
}

QVariant PageCanvas::inputMethodQuery(Qt::InputMethodQuery query) const
{
    switch (query) {
    case Qt::ImEnabled:
        return true;
    case Qt::ImCursorRectangle:              // where pop-ups such as the accent menu go
        return caretRect().toRect();
    case Qt::ImCursorPosition:
        return m_caret;
    case Qt::ImAnchorPosition:
        return m_anchor;
    default:
        return QWidget::inputMethodQuery(query);
    }
}

// MARK: - The Edit menu

void PageCanvas::copy()
{
    if (!hasSelection())
        return;
    TXFile file = m_file;
    const TextEditor e(file, m_caret, m_anchor);
    // Two forms of the selection: plain text for other programs, and TX's clipping,
    // with the settings, for TX. Qt idiom: the clipboard takes ownership of the
    // QMimeData made with new (and deletes it), as a retained object passed on in Objective-C.
    auto *data = new QMimeData;
    data->setText(e.selectedText());
    data->setData(TextEditor::Clipping::mimeType(), e.selectedClipping().toBytes());
    QApplication::clipboard()->setMimeData(data);
}

void PageCanvas::cut()
{
    if (!hasSelection())
        return;
    copy();
    edit(tr("Cut"), false, [](TextEditor &e) { return e.deleteSelection(); });
}

void PageCanvas::paste()
{
    pasteClipboard(false);
}

void PageCanvas::pasteAndMatchStyle()
{
    pasteClipboard(true);
}

void PageCanvas::pasteClipboard(bool matchStyle)
{
    const QString title = matchStyle ? tr("Paste and Match Style") : tr("Paste");
    // Copied in TX (this document or another): the clipping, with its settings.
    const QMimeData *data = QApplication::clipboard()->mimeData();
    if (data && data->hasFormat(TextEditor::Clipping::mimeType())) {
        const std::optional<TextEditor::Clipping> clipping =
            TextEditor::Clipping::fromBytes(data->data(TextEditor::Clipping::mimeType()));
        if (clipping) {
            edit(title, false, [c = *clipping, matchStyle](TextEditor &e) {
                e.pasteClipping(c, matchStyle);
                return true;
            });
            return;
        }
    }
    // From another program: plain text, in the settings of the text pasted into.
    const QString text = QApplication::clipboard()->text();
    if (text.isEmpty())
        return;
    edit(title, false, [text](TextEditor &e) {
        e.paste(text);
        return true;
    });
}

void PageCanvas::selectAll()
{
    m_anchor = 0;
    moveCaret(int(m_file.text.size()), true);
}

void PageCanvas::insertParagraphs(const QStringList &paragraphs, const QString &title)
{
    // As whole paragraphs: after the paragraph the insertion point is in.
    const qsizetype next = m_file.text.indexOf('\n', m_caret);
    const int end = next < 0 ? int(m_file.text.size()) : int(next);
    const bool empty = m_file.text.isEmpty();
    edit(title, false, [paragraphs, end, empty](TextEditor &e) {
        e.select(end, end);
        e.paste((empty ? QString() : QString("\n")) + paragraphs.join('\n'));
        return true;
    });
}

// MARK: - The Format menu

void PageCanvas::setHeading(int level)
{
    // The change's name ("Chapter") is known only once it is made, so it is made on a
    // copy first. C++ idiom: [&] lets the lambda set `title` here.
    TXFile copy = m_file;
    const QString title = TextEditor(copy, m_caret, m_anchor).setHeading(level);
    edit(title, false, [level](TextEditor &e) {
        e.setHeading(level);
        return true;
    });
}

void PageCanvas::toggleDropCap()
{
    // The change's name depends on what it did, so it is made first and named after.
    bool on = true;
    if (m_document) {
        TXFile probe = m_document->file();
        TextEditor e(probe, m_caret, m_anchor);
        on = e.toggleDropCap();
    }
    edit(on ? tr("Drop Cap") : tr("Remove Drop Cap"), false, [](TextEditor &e) {
        e.toggleDropCap();
        return true;
    });
}

void PageCanvas::toggleUnnumbered()
{
    edit(tr("Unnumbered"), false, [](TextEditor &e) { return e.toggleUnnumbered(); });
}

// MARK: - Format > Font

const LineBuilder *PageCanvas::builderAt(int position) const
{
    const QList<Typesetter::PlacedLine> &lines = m_typesetter.lines();
    if (lines.isEmpty())
        return nullptr;
    const Typesetter::PlacedLine &l = lines[lineOf(position)];
    const int p = position - l.paragraphStart;
    for (const LineItem &item : l.line.items)
        if (item.kind == LineItem::Kind::Word && p >= item.start && p < item.start + item.length)
            return item.builder ? item.builder.get() : l.builder.get();
    return l.builder.get();
}

CharacterOverrides PageCanvas::firstStyle() const
{
    if (!hasSelection()) {
        if (m_typingStyle)
            return m_typingStyle->value_or(CharacterOverrides());
        TXFile copy = m_file;
        return TextEditor(copy, m_caret, m_anchor).typingStyle().value_or(CharacterOverrides());
    }
    const int first = std::min(m_caret, m_anchor);
    return first < m_file.styles.size() ? m_file.styles[first].value_or(CharacterOverrides()) : CharacterOverrides();
}

void PageCanvas::changeStyles(const QString &title, const std::function<void(CharacterOverrides &, int)> &change)
{
    if (!hasSelection()) {
        // Nothing selected: for what is typed next.
        CharacterOverrides o = firstStyle();
        change(o, m_caret);
        m_typingStyle = o.isEmpty() ? CharStyle() : CharStyle(o);
        return;
    }
    // In the Character Settings dialog, every change joins one step for Undo.
    if (m_inCharacterSettings)
        edit(tr("Character Settings"), true, [&change](TextEditor &e) { return e.changeStyles(change); });
    else
        edit(title, false, [&change](TextEditor &e) { return e.changeStyles(change); });
}

CharacterInfo PageCanvas::characterInfo() const
{
    CharacterInfo info;
    const CharacterOverrides style = firstStyle();
    // The face the character is set in: for a selection, the first character's; for
    // the typing, the character before the insertion point's, with the typing's own
    // settings on top.
    const int first = std::min(m_caret, m_anchor);
    const LineBuilder *b = builderAt(hasSelection() ? first : std::max(0, m_caret - 1));
    QString family = b ? b->spec().family : QString();
    info.size = b ? b->spec().size : m_file.settings.fontSize;
    info.bold = b && b->spec().bold;
    info.italic = b && b->spec().italic;
    if (!hasSelection()) {
        if (style.fontName) {
            const FontFace face = FontCatalog::resolve(*style.fontName);
            family = face.family;
            info.bold = face.bold;
            info.italic = face.italic;
        }
        info.bold = style.bold.value_or(info.bold);
        info.italic = style.italic.value_or(info.italic);
        info.size = style.fontSize.value_or(info.size);
    }
    info.fontName = FontCatalog::postScriptName(family, info.bold, info.italic);
    if (info.fontName.isEmpty())
        info.fontName = style.fontName.value_or(m_file.settings.fontName);
    info.ownName = style.fontName || style.bold || style.italic;
    info.ownSize = style.fontSize.has_value();
    info.caps = style.caps.value_or(Caps::Normal);
    info.underline = style.underline.value_or(false);
    info.strikethrough = style.strikethrough.value_or(false);
    info.kerning = style.kerning.value_or(-1);
    return info;
}

void PageCanvas::beginCharacterSettings()
{
    if (m_document)
        m_document->endTyping();               // a fresh step for Undo starts here
    m_inCharacterSettings = true;
    m_savedStyles = m_file.styles;
    m_savedTypingStyle = m_typingStyle;
}

void PageCanvas::endCharacterSettings(bool keep)
{
    if (!keep && m_document && m_file.styles != m_savedStyles) {
        // Back as they were: the step for Undo then ends where it began, and goes.
        TXFile restored = m_document->file();
        restored.styles = m_savedStyles;
        m_document->change(tr("Character Settings"), restored, true);
    }
    if (!keep)
        m_typingStyle = m_savedTypingStyle;
    m_inCharacterSettings = false;
    if (m_document)
        m_document->endTyping();
}

void PageCanvas::setCharacterFont(const std::optional<QString> &name, std::optional<Scaled> size)
{
    changeStyles(tr("Character Settings"), [name, size](CharacterOverrides &o, int) {
        if (name) {
            // The face chosen (Termes Bold) says itself whether it is bold or italic.
            o.fontName = *name;
            o.bold.reset();
            o.italic.reset();
        }
        if (size)
            o.fontSize = *size;
    });
}

void PageCanvas::setCharacterStyle(bool bold, bool italic)
{
    changeStyles(tr("Character Settings"), [bold, italic](CharacterOverrides &o, int) {
        o.bold = bold;
        o.italic = italic;
    });
}

void PageCanvas::setCharacterDecorations(Caps caps, bool underline, bool strikethrough)
{
    changeStyles(tr("Character Settings"), [=](CharacterOverrides &o, int) {   // [=]: copies of all it uses
        o.caps = caps == Caps::Normal ? std::optional<Caps>() : std::optional<Caps>(caps);
        o.underline = underline ? std::optional<bool>(true) : std::nullopt;
        o.strikethrough = strikethrough ? std::optional<bool>(true) : std::nullopt;
    });
}

void PageCanvas::setCharacterKerning(int percent)
{
    changeStyles(tr("Character Settings"), [percent](CharacterOverrides &o, int) {
        o.kerning = percent < 0 ? std::nullopt : std::optional<int>(percent);
    });
}

void PageCanvas::toggleBold()
{
    // On for all, or off for all if the first character is bold (in a bold heading, too).
    const int first = std::min(m_caret, m_anchor);
    const CharacterOverrides style = firstStyle();
    const LineBuilder *b = builderAt(first);
    const bool bold = style.bold ? *style.bold : (b && b->spec().bold);
    changeStyles(tr("Bold"), [bold](CharacterOverrides &o, int) { o.bold = !bold; });
}

void PageCanvas::toggleItalic()
{
    const int first = std::min(m_caret, m_anchor);
    const CharacterOverrides style = firstStyle();
    const LineBuilder *b = builderAt(first);
    const bool italic = style.italic ? *style.italic : (b && b->spec().italic);
    changeStyles(tr("Italic"), [italic](CharacterOverrides &o, int) { o.italic = !italic; });
}

void PageCanvas::makeRoman()
{
    changeStyles(tr("Roman"), [](CharacterOverrides &o, int) {
        o.bold = false;
        o.italic = false;
    });
}

void PageCanvas::toggleUnderline()
{
    const bool on = firstStyle().underline != true;
    changeStyles(tr("Underline"), [on](CharacterOverrides &o, int) {
        if (on)
            o.underline = true;
        else
            o.underline.reset();
    });
}

void PageCanvas::toggleStrikethrough()
{
    const bool on = firstStyle().strikethrough != true;
    changeStyles(tr("Strikethrough"), [on](CharacterOverrides &o, int) {
        if (on)
            o.strikethrough = true;
        else
            o.strikethrough.reset();
    });
}

void PageCanvas::toggleCaps(Caps caps)
{
    // Choosing the one the first character has turns it off.
    const bool off = firstStyle().caps == caps;
    changeStyles(caps == Caps::SmallCaps ? tr("Small Caps") : tr("All Small Caps"), [off, caps](CharacterOverrides &o, int) {
        if (off)
            o.caps.reset();
        else
            o.caps = caps;
    });
}

void PageCanvas::changeSize(Scaled by)
{
    // Each character a point bigger or smaller than it is now (never below 1pt).
    // C++ idiom: `this` in the capture list lets the lambda call our methods.
    changeStyles(by > 0 ? tr("Bigger") : tr("Smaller"), [this, by](CharacterOverrides &o, int position) {
        const LineBuilder *b = builderAt(position);
        Scaled now = o.fontSize.value_or(b ? b->spec().size : 10 * kSpPerPoint);
        // A letter set at a share of the size around it (the LaTeX logo's small A):
        // the size around it changes, and the letter keeps its share of it.
        if (o.relativeSize && !o.fontSize && *o.relativeSize > 0)
            now = Scaled(qint64(now) * 65536 / *o.relativeSize);
        o.fontSize = std::max(Scaled(kSpPerPoint), now + by);
    });
}

void PageCanvas::removeCharacterSettings()
{
    // Back to the paragraph's font and size. A box keeps its width, a note its text.
    changeStyles(tr("Remove Character Settings"), [](CharacterOverrides &o, int) {
        o = o.contentOnly().value_or(CharacterOverrides());
    });
}

// MARK: - Footnotes and marginal notes

// Edit > Insert Footnote… (F7), LaTeX's \footnote{…}, and Insert Marginal Note… (F8),
// LaTeX's \marginpar{…}: a mark at the insertion point (after the selection, if
// there is one), with its note.
void PageCanvas::insertNote(bool margin)
{
    if (!m_document)
        return;
    const QString title = margin ? tr("Insert Marginal Note") : tr("Insert Footnote");
    FootnoteDialog dialog(title, nullptr, m_file.settings.fontName,
                          margin ? FootnoteDialog::Kind::MarginalNote : FootnoteDialog::Kind::Footnote, window());
    dialog.setLogoLetters([this](const QString &logo) { return logoLetters(logo); }, Platform::commandControl());
    if (dialog.exec() != QDialog::Accepted)
        return;
    const std::optional<Footnote> note = dialog.footnote();
    if (!note)
        return;                                  // nothing typed: nothing inserted
    m_caret = m_anchor = std::max(m_caret, m_anchor);
    edit(title, false, [&](TextEditor &editor) {
        // The mark takes the settings of the text around it (its size, for the
        // footnote's number), and carries the note.
        CharacterOverrides style = editor.typingStyle().value_or(CharacterOverrides());
        auto shared = std::make_shared<const Footnote>(*note);
        if (margin)
            style.marginNote = shared;
        else
            style.footnote = shared;
        editor.setTypingStyle(style);
        editor.type(QString(QChar(margin ? LineBuilder::marginMark : LineBuilder::footnoteMark)));
        return true;
    });
}

// A click on a footnote or marginal note: change it, or remove it and its mark.
void PageCanvas::editNote(int c)
{
    if (!m_document || c < 0 || c >= m_file.styles.size() || !m_file.styles[c])
        return;
    const CharacterOverrides &style = *m_file.styles[c];
    const bool margin = !style.footnote;
    const std::shared_ptr<const Footnote> note = margin ? style.marginNote : style.footnote;
    if (!note)
        return;
    const int number = m_typesetter.footnoteNumbers().value(c);
    const QString title = margin ? tr("Marginal Note") : number > 0 ? tr("Footnote %1").arg(number) : tr("Footnote");
    FootnoteDialog dialog(title, note.get(), m_file.settings.fontName,
                          margin ? FootnoteDialog::Kind::MarginalNote : FootnoteDialog::Kind::Footnote, window());
    dialog.setLogoLetters([this](const QString &logo) { return logoLetters(logo); }, Platform::commandControl());
    const int result = dialog.exec();
    if (result == QDialog::Rejected)
        return;
    const std::optional<Footnote> changed = dialog.footnote();
    if (result == QDialog::Accepted && changed) {
        if (*changed == *note)
            return;
        TXFile file = m_document->file();
        CharacterOverrides &own = *file.styles[c];
        (margin ? own.marginNote : own.footnote) = std::make_shared<const Footnote>(*changed);
        m_document->change(margin ? tr("Change Marginal Note") : tr("Change Footnote"), file, false);
        return;
    }
    // Remove (or OK with the text emptied): the mark goes, and its note with it.
    m_anchor = c;
    m_caret = c + 1;
    edit(margin ? tr("Remove Marginal Note") : tr("Remove Footnote"), false,
         [](TextEditor &editor) { return editor.deleteSelection(); });
}

// The text position of the mark of the footnote or marginal note at a point in the
// canvas, or -1 if there is none there.
int PageCanvas::noteAt(const QPointF &point, bool aboveBaseline) const
{
    const double k = scale();
    auto hit = [&](const Typesetter::NoteLine &note) {
        const QRectF page = pageRect(note.line.page);
        const double baseline = page.top() + spToBp(note.line.baseline()) * k;
        const double spacing = spToBp(note.line.lineSpacing) * k;
        const double bottom = aboveBaseline ? baseline - 1 : baseline + spacing * 0.3;
        return QRectF(page.left() + spToBp(note.line.left) * k, baseline - spacing * 0.7,
                      spToBp(note.line.measure) * k, bottom - (baseline - spacing * 0.7)).contains(point);
    };
    for (const Typesetter::NoteLine &note : m_typesetter.footnoteLines())
        if (hit(note))
            return note.character;
    for (const Typesetter::NoteLine &note : m_typesetter.marginLines())
        if (hit(note))
            return note.character;
    return -1;
}

// MARK: - The table of contents and the index

// Edit > Insert Table of Contents (LaTeX's \tableofcontents) and Insert Index
// (\printindex): a paragraph of its own at the insertion point. Delete at the start
// of the paragraph after it takes it out again.
void PageCanvas::insertContents(bool index)
{
    edit(index ? tr("Insert Index") : tr("Insert Table of Contents"), false,
         [index](TextEditor &editor) { return editor.insertContents(index); });
}

// Edit > Insert Index Entry… (F6): LaTeX's \index{entry!subentry!subsubentry}, a
// marker at the insertion point (after the selection, if there is one; the selected
// words are offered as the entry).
void PageCanvas::insertIndexEntry()
{
    if (!m_document)
        return;
    QString offered;
    if (hasSelection()) {
        const int from = std::min(m_caret, m_anchor), to = std::max(m_caret, m_anchor);
        for (QChar c : m_file.text.mid(from, to - from))
            if (c != '\n' && c.unicode() != LineBuilder::indexMark && c.unicode() != LineBuilder::hbox
                && c.unicode() != LineBuilder::footnoteMark && c.unicode() != LineBuilder::marginMark)
                offered += c;
        offered = offered.trimmed();
    }
    IndexEntryDialog dialog(tr("Insert Index Entry"), {offered}, QString(), false, window());
    if (dialog.exec() != QDialog::Accepted || dialog.entry().isEmpty())
        return;
    const QStringList entry = dialog.entry();
    const std::optional<QString> sortAs = dialog.sortAs();
    m_caret = m_anchor = std::max(m_caret, m_anchor);
    edit(tr("Insert Index Entry"), false, [&](TextEditor &editor) {
        CharacterOverrides style = editor.typingStyle().value_or(CharacterOverrides());
        style.indexEntry = entry;
        style.indexSortAs = sortAs;
        editor.setTypingStyle(style);
        editor.type(QString(QChar(LineBuilder::indexMark)));
        return true;
    });
}
