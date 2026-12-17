// Edit > Check Spelling While Typing: each misspelled word in the text has a red wavy
// line under it, on the screen only (never printed or in a PDF), as in the Mac's own
// programs. The word being typed (the insertion point at its end) has none until the
// insertion point leaves it. Right-click a misspelled word for the checker's guesses,
// Learn Spelling (never flagged again, in any document) and Ignore Spelling (not
// flagged again until TX quits). The checking is the system's (Platform.h); which
// characters make the words is model/Spelling. Footnotes and marginal notes are not
// checked yet.

#include "ui/PageCanvas.h"

#include "model/Spelling.h"
#include "model/TextEditor.h"
#include "platform/Platform.h"
#include "ui/Application.h"

#include <QApplication>
#include <QHash>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QSet>

namespace {

// Scaled points to the screen's big points (1/72 inch), as in the other PageCanvas files.
double spToBp(Scaled sp)
{
    return double(sp) / kSpPerPoint * 7200.0 / 7227.0;
}

// What the checker said of each word so far, for every window: asking it again for
// every word each time the page is drawn would be slow. (Static variables in a .cpp
// file are private to it, as in C.)
QHash<QString, bool> &knownWords()
{
    static QHash<QString, bool> known;
    return known;
}

QSet<QString> &ignoredWords()
{
    static QSet<QString> ignored;
    return ignored;
}

bool spelledRight(const QString &word)
{
    const QString w = Spelling::checkable(word);
    if (ignoredWords().contains(w))
        return true;
    auto found = knownWords().constFind(w);        // an iterator: end() if it isn't there
    if (found != knownWords().constEnd())
        return found.value();
    const bool right = Platform::isSpelledRight(w);
    knownWords().insert(w, right);
    return right;
}

bool checking()
{
    return Application::checksSpelling() && Platform::canCheckSpelling();
}

// Every window shows the change (a word learned or ignored, checking turned off).
void redrawAll()
{
    for (QWidget *top : QApplication::topLevelWidgets())
        for (PageCanvas *canvas : top->findChildren<PageCanvas *>())
            canvas->update();
}

}  // namespace

void PageCanvas::drawSpelling(QPainter &p, double k, const QRect &visible)
{
    if (!checking())
        return;
    const QString &text = m_file.text;
    // The word being typed: the insertion point at its end, with nothing selected.
    const bool typing = hasFocus() && m_caret == m_anchor;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    QPen pen(QColor(230, 0, 0));
    pen.setWidthF(std::max(1.0, k * 0.9));
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    for (const Typesetter::PlacedLine &l : m_typesetter.lines()) {
        if (l.paragraph < 0)
            continue;
        const QRectF page = pageRect(l.page);
        const double baseline = page.top() + spToBp(l.baseline()) * k;
        const double lineHeight = spToBp(l.lineSpacing) * k;
        if (baseline + lineHeight < visible.top() || baseline - lineHeight > visible.bottom())
            continue;
        const int start = l.paragraphStart + l.line.start, end = l.paragraphStart + l.line.end;
        for (const Spelling::Word &w : Spelling::words(text, m_file.styles, start, end)) {
            if (w.to <= start || w.from >= end || (typing && w.to == m_caret))
                continue;
            if (spelledRight(text.mid(w.from, w.to - w.from)))
                continue;
            // The part of the word on this line (a hyphenated word goes on to the next).
            const Scaled x0 = xOf(std::max(w.from, start) - l.paragraphStart, l);
            const Scaled x1 = xOf(std::min(w.to, end) - l.paragraphStart, l);
            const double left = page.left() + spToBp(l.left + x0) * k;
            const double right = page.left() + spToBp(l.left + x1) * k;
            // A wave of small arcs under the baseline, in the descenders' space.
            const double y = baseline + std::max(2.0, spToBp(l.builder->spec().size) * 0.18 * k);
            const double step = std::max(2.0, 2.0 * k), amplitude = std::max(1.0, 0.9 * k);
            QPainterPath wave(QPointF(left, y));
            bool up = true;
            for (double x = left; x < right; x += step) {
                const double next = std::min(right, x + step);
                wave.quadTo(QPointF((x + next) / 2, y + (up ? -amplitude : amplitude)), QPointF(next, y));
                up = !up;
            }
            p.drawPath(wave);
        }
    }
    p.restore();
}

std::optional<std::pair<int, int>> PageCanvas::misspelledWordAt(int position) const
{
    if (!checking())
        return std::nullopt;
    for (const Spelling::Word &w : Spelling::words(m_file.text, m_file.styles, position, position)) {
        if (w.from <= position && position <= w.to && !spelledRight(m_file.text.mid(w.from, w.to - w.from)))
            return std::pair{w.from, w.to};
    }
    return std::nullopt;
}

void PageCanvas::addSpellingItems(QMenu &menu, int position)
{
    const std::optional<std::pair<int, int>> word = misspelledWordAt(position);
    if (!word)
        return;
    const auto [from, to] = *word;           // C++ idiom: a pair's two parts as two names
    const QString misspelled = m_file.text.mid(from, to - from);
    const QStringList guesses = Platform::spellingGuesses(Spelling::checkable(misspelled));
    for (const QString &guess : guesses.mid(0, 8)) {
        // The guess in the word's place, in the word's type (its first letter's).
        menu.addAction(guess, this, [this, from, to, guess] {
            edit(tr("Correct Spelling"), false, [&](TextEditor &editor) {
                const CharStyle style = m_file.styles.value(from) ? m_file.styles[from]->withoutContent() : std::nullopt;
                editor.replace(from, to, guess, style);
                editor.select(editor.caret(), editor.caret());
                return true;
            });
        });
    }
    if (guesses.isEmpty())
        menu.addAction(tr("No Guesses Found"))->setEnabled(false);
    menu.addSeparator();
    menu.addAction(tr("Learn Spelling"), this, [misspelled] {
        const QString w = Spelling::checkable(misspelled);
        Platform::learnSpelling(w);
        knownWords().insert(w, true);
        redrawAll();
    });
    menu.addAction(tr("Ignore Spelling"), this, [misspelled] {
        ignoredWords().insert(Spelling::checkable(misspelled));
        redrawAll();
    });
    menu.addSeparator();
}

// Edit > Check Spelling While Typing, turned on or off.
void PageCanvas::setChecksSpelling(bool on)
{
    Application::setChecksSpelling(on);
    redrawAll();
}
