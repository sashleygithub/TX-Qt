// Find and Replace on the page (see FindPanel.cpp for the panel, and model/Find.cpp
// for the searching): the next or previous match selected, a match in a footnote
// shown in the footnote, and replacing.

#include "ui/PageCanvas.h"

#include "model/TextEditor.h"
#include "ui/Document.h"

#include <QApplication>
#include <QPainter>
#include <QPointer>

namespace {

// The canvas that last had the keyboard: the one the Find panel works on.
// QPointer: a pointer that becomes null by itself when its widget is deleted (as a
// __weak reference does in Objective-C).
QPointer<PageCanvas> lastActive;

double spToBp(Scaled sp)
{
    return double(sp) / kSpPerPoint * 7200.0 / 7227.0;
}

}  // namespace

PageCanvas *PageCanvas::current()
{
    return lastActive.data();
}

void PageCanvas::becomeCurrent()
{
    lastActive = this;
}

// The note match Find last showed, if the mark is still selected by itself.
std::optional<Find::Match> PageCanvas::currentNoteMatch() const
{
    if (!m_noteMatch)
        return std::nullopt;
    const int c = m_noteMatch->range.from;
    if (std::min(m_caret, m_anchor) != c || std::max(m_caret, m_anchor) != c + 1)
        return std::nullopt;
    const std::shared_ptr<const Footnote> note = Find::noteAt(m_file, c);
    if (!note || m_noteMatch->inNote->to > note->text.size())
        return std::nullopt;
    return m_noteMatch;
}

// Select the next match after the selection (or the insertion point), or the one
// before it, going round from the end to the start. False if there is none. A match
// in a note selects the note's mark and shows the match in the note.
bool PageCanvas::findNext(const QString &target, bool backwards, bool ignoreCase)
{
    const QList<Find::Match> found = Find::allMatches(m_file, target, ignoreCase);
    if (found.isEmpty()) {
        QApplication::beep();
        return false;
    }
    const std::optional<Find::Match> current = currentNoteMatch();
    std::optional<Find::Match> match;
    if (backwards) {
        const int from = std::min(m_caret, m_anchor);
        for (const Find::Match &m : found)
            if (current ? m.comesBefore(*current) : m.range.to <= from)
                match = m;
        if (!match)
            match = found.last();
    } else {
        const int from = std::max(m_caret, m_anchor);
        for (const Find::Match &m : found) {
            if (current ? current->comesBefore(m) : m.range.from >= from) {
                match = m;
                break;
            }
        }
        if (!match)
            match = found.first();
    }
    moveCaret(match->range.from, false);
    moveCaret(match->range.to, true);
    m_noteMatch = match->inNote ? match : std::nullopt;
    update();
    return true;
}

// Replace: if the selection is a match, put the replacement in its place.
bool PageCanvas::replaceSelection(const QString &target, const QString &replacement, bool ignoreCase)
{
    if (!m_document)
        return false;
    // A match in a note: replace it in the note's text.
    if (const std::optional<Find::Match> current = currentNoteMatch()) {
        const int c = current->range.from;
        const std::shared_ptr<const Footnote> note = Find::noteAt(m_file, c);
        if (note && Find::matches(note->text, target, ignoreCase).contains(*current->inNote)) {
            TXFile file = m_document->file();
            Find::setNote(file, c, Find::replacing(*note, *current->inNote, replacement));
            m_document->change(tr("Replace"), file, false);
            // Find Next goes on from after the replacement.
            m_noteMatch = Find::Match{{c, c + 1}, Find::Range{current->inNote->from,
                                                             current->inNote->from + int(replacement.size())}};
            return true;
        }
    }
    const int from = std::min(m_caret, m_anchor), to = std::max(m_caret, m_anchor);
    bool isMatch = false;
    for (const Find::Match &m : Find::allMatches(m_file, target, ignoreCase))
        isMatch = isMatch || (!m.inNote && m.range == Find::Range{from, to});
    if (!isMatch) {
        QApplication::beep();
        return false;
    }
    edit(tr("Replace"), false, [&](TextEditor &editor) {
        const CharStyle style = m_file.styles.value(from) ? m_file.styles[from]->withoutContent() : std::nullopt;
        editor.replace(from, to, replacement, style);
        editor.select(editor.caret(), editor.caret());
        return true;
    });
    return true;
}

// Replace All: every match, in the text and the notes, as one Undo step. The number
// replaced.
int PageCanvas::replaceAll(const QString &target, const QString &replacement, bool ignoreCase)
{
    if (!m_document)
        return 0;
    const QList<Find::Match> found = Find::allMatches(m_file, target, ignoreCase);
    if (found.isEmpty()) {
        QApplication::beep();
        return 0;
    }
    TXFile file = m_document->file();
    // First the notes (from the end of each), then the text from its end, so that the
    // places still ahead keep their numbers.
    for (int i = int(found.size()) - 1; i >= 0; --i) {
        const Find::Match &m = found[i];
        if (!m.inNote)
            continue;
        if (const std::shared_ptr<const Footnote> note = Find::noteAt(file, m.range.from))
            Find::setNote(file, m.range.from, Find::replacing(*note, *m.inNote, replacement));
    }
    TextEditor editor(file, m_caret, m_anchor);
    for (int i = int(found.size()) - 1; i >= 0; --i) {
        const Find::Match &m = found[i];
        if (m.inNote)
            continue;
        const CharStyle style = file.styles.value(m.range.from) ? file.styles[m.range.from]->withoutContent()
                                                                : std::nullopt;
        editor.replace(m.range.from, m.range.to, replacement, style);
    }
    m_noteMatch.reset();
    m_caret = m_anchor = std::clamp(editor.caret(), 0, int(file.text.size()));
    m_document->change(tr("Replace All"), file, false);
    return int(found.size());
}

QString PageCanvas::selectedPlainText() const
{
    const int from = std::min(m_caret, m_anchor), to = std::max(m_caret, m_anchor);
    return TextEditor::plainText(m_file.text.mid(from, to - from));
}

// What Find found in a note, highlighted in the note (at the foot of the page or in
// the margin).
void PageCanvas::drawNoteMatch(QPainter &p, double k)
{
    const std::optional<Find::Match> match = currentNoteMatch();
    if (!match)
        return;
    const Find::Range found = *match->inNote;
    QList<Typesetter::NoteLine> notes = m_typesetter.footnoteLines();
    notes += m_typesetter.marginLines();
    for (const Typesetter::NoteLine &note : std::as_const(notes)) {
        if (note.character != match->range.from)
            continue;
        const BuiltLine &line = note.line.line;
        if (found.to <= line.start || found.from >= line.end)
            continue;
        const Scaled x0 = xOf(std::max(found.from, line.start), note.line);
        const Scaled x1 = xOf(std::min(found.to, line.end), note.line);
        const QRectF page = pageRect(note.line.page);
        const double baseline = page.top() + spToBp(note.line.baseline()) * k;
        const double spacing = spToBp(note.line.lineSpacing) * k;
        p.fillRect(QRectF(page.left() + spToBp(note.line.left + x0) * k, baseline - spacing * 0.75,
                          std::max(1.0, spToBp(x1 - x0) * k), spacing),
                   QColor(255, 220, 90));
    }
}
