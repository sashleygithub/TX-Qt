#include "model/TextEditor.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTextBoundaryFinder>

namespace {

// TX's special characters (see LineBuilder.h; repeated here, since the model can't
// include the layout).
constexpr char16_t tie = 0x00A0, controlSpace = 0x2004, fill = 0xE000, newline = 0xE001, lineBreak = 0xE002,
                   hbox = 0xE003, indexMark = 0xE004, footnoteMark = 0xE005, marginMark = 0xE006,
                   mathMark = 0xE007;
constexpr char16_t enDash = 0x2013, emDash = 0x2014;

bool isSpace(QChar c)
{
    return c == ' ' || c == QChar(tie) || c == QChar(controlSpace);
}

}  // namespace

TextEditor::TextEditor(TXFile &file, int caret, int anchor)
    : m_file(file),
      m_caret(std::clamp(caret, 0, int(file.text.size()))),
      m_anchor(std::clamp(anchor, 0, int(file.text.size())))
{
}

void TextEditor::select(int anchor, int caret)
{
    m_anchor = std::clamp(anchor, 0, int(m_file.text.size()));
    m_caret = std::clamp(caret, 0, int(m_file.text.size()));
}

int TextEditor::paragraphAt(int position) const
{
    return int(m_file.text.left(position).count('\n'));
}

void TextEditor::matchParagraphs()
{
    const int count = int(m_file.text.count('\n')) + 1;
    while (m_file.paragraphs.size() < count)
        m_file.paragraphs.append(std::nullopt);
}

CharStyle TextEditor::typingStyle() const
{
    if (m_hasTyping)
        return m_typing;
    const CharStyles &styles = m_file.styles;
    const int c = selectionStart();
    if (c > 0 && at(c - 1) != '\n' && c - 1 < styles.size())
        return styles[c - 1] ? styles[c - 1]->withoutContent() : std::nullopt;
    if (c < m_file.text.size() && at(c) != '\n' && c < styles.size())
        return styles[c] ? styles[c]->withoutContent() : std::nullopt;
    return std::nullopt;
}

bool TextEditor::atClosingBrace() const
{
    if (hasSelection() || m_caret <= 0 || at(m_caret - 1) == '\n')
        return false;
    const CharStyles &styles = m_file.styles;
    const CharStyle before = m_caret - 1 < styles.size() && styles[m_caret - 1]
                                 ? styles[m_caret - 1]->withoutContent() : std::nullopt;
    if (!before || before->isEmpty())
        return false;                  // no settings of its own: no brace
    // The run ends here: at the paragraph's end, or where the next character's differ.
    if (m_caret >= m_file.text.size() || at(m_caret) == '\n')
        return true;
    const CharStyle after = m_caret < styles.size() && styles[m_caret] ? styles[m_caret]->withoutContent()
                                                                       : std::nullopt;
    return after != before;
}

void TextEditor::replace(int from, int to, const QString &text, const CharStyle &style)
{
    m_spaceTyped = false;                // any change but typing ends it (type() sets it again)
    matchParagraphs();
    const int p = paragraphAt(from);
    // Paragraphs joined: the first keeps its settings, as Delete does.
    const int joins = int(m_file.text.mid(from, to - from).count('\n'));
    m_file.paragraphs.remove(p + 1, joins);
    // Paragraphs split: each new one takes the settings of the one it came from, but
    // not what belongs to that paragraph alone (a page break before it, say).
    const int splits = int(text.count('\n'));
    for (int k = 0; k < splits; ++k)
        m_file.paragraphs.insert(p + 1, m_file.paragraphs[p] ? m_file.paragraphs[p]->withoutPageBreak() : std::nullopt);

    // The characters' settings: kept only once any character has some.
    if (style && m_file.styles.isEmpty())
        m_file.styles.resize(m_file.text.size());
    if (!m_file.styles.isEmpty()) {
        m_file.styles.remove(from, to - from);
        for (qsizetype k = 0; k < text.size(); ++k)
            m_file.styles.insert(from + k, text[k] == '\n' ? std::nullopt : style);
    }
    m_file.text.replace(from, to - from, text);

    // Where the insertion point and the other end of the selection go.
    auto moved = [&](int position) {
        if (position < from)
            return position;
        if (position >= to)              // after the change (or at an insertion): moved along
            return position - (to - from) + int(text.size());
        return from + int(text.size());  // inside what was replaced: after the new text
    };
    m_caret = moved(m_caret);
    m_anchor = moved(m_anchor);
}

void TextEditor::insertCharacter(QChar c, const CharStyle &style)
{
    replace(m_caret, m_caret, QString(c), style);
    m_anchor = m_caret;
}

void TextEditor::removeBefore()
{
    if (m_caret > 0)
        replace(m_caret - 1, m_caret, QString(), std::nullopt);
    m_anchor = m_caret;
}

void TextEditor::removeAfter()
{
    if (m_caret < m_file.text.size())
        replace(m_caret, m_caret + 1, QString(), std::nullopt);
    m_anchor = m_caret;
}

void TextEditor::tidySpaces()
{
    // TeX ignores a space at the start of a paragraph and reads several spaces in a row
    // as one, so TX never keeps such spaces: an edit that leaves one removes it too.
    const QChar after = at(m_caret);
    if (!isSpace(after))
        return;
    const QChar before = at(m_caret - 1);
    if (m_caret == 0 || before == '\n') {
        removeAfter();                   // a space now at the start of a paragraph
        return;
    }
    if (isSpace(before)) {
        if (before == ' ' && after != ' ')
            removeBefore();              // keep the special space
        else
            removeAfter();
    }
}

bool TextEditor::deleteSelection(bool tidy)
{
    if (!hasSelection())
        return false;
    replace(selectionStart(), selectionEnd(), QString(), std::nullopt);
    m_anchor = m_caret;
    if (tidy)
        tidySpaces();
    return true;
}

void TextEditor::type(const QString &typed)
{
    const CharStyle style = typingStyle();
    deleteSelection(false);              // typing replaces the selection
    openBeforeContents();
    for (QChar c : typed) {
        if (c == '\r' || c == '\n') {
            newParagraph();
            continue;
        }
        if (isSpace(c)) {
            const QChar before = at(m_caret - 1);
            if (m_caret == 0 || before == '\n')
                continue;                // no space at the start of a paragraph
            if (before == ' ' && c != ' ')
                removeBefore();          // the special space replaces the ordinary one
            else if (isSpace(before))
                continue;                // no second space in a row
            const QChar after = at(m_caret);
            if (isSpace(after)) {
                if (after == ' ' && c != ' ') {
                    removeAfter();
                } else {
                    // A space typed before a space steps over it, so that what is
                    // typed next goes between two spaces (see spaceTyped).
                    m_caret += 1;
                    m_anchor = m_caret;
                    m_spaceTyped = true;
                    continue;
                }
            }
        } else if (m_spaceTyped && isSpace(at(m_caret - 1))) {
            // The first letter after a space stepped over: it gets a space of its own
            // before it, and the stepped-over space stays after it ("word new next").
            m_caret -= 1;
            m_anchor = m_caret;
            insertCharacter(' ', style);
        }
        m_spaceTyped = false;
        insertCharacter(c, style);
        if (c == '-')
            makeDash();
        if (c == '`' || c == '\'')
            makeQuote();
    }
    tidySpaces();                        // in case a replaced selection left two spaces
}

void TextEditor::makeDash()
{
    // -- is an en dash; --- (an en dash and a hyphen) is an em dash.
    if (m_caret < 2)
        return;
    const QChar before = at(m_caret - 2);
    QChar dash;
    if (before == '-')
        dash = QChar(enDash);
    else if (before == QChar(enDash))
        dash = QChar(emDash);
    else
        return;
    const CharStyle style = m_caret - 2 < m_file.styles.size() ? m_file.styles[m_caret - 2] : std::nullopt;
    replace(m_caret - 2, m_caret, QString(dash), style);
    m_anchor = m_caret;
}

void TextEditor::makeQuote()
{
    // ` is ‘ and ' is ’; a second one after the first makes the double quote.
    const QChar typed = at(m_caret - 1);
    const QChar single = typed == '`' ? QChar(0x2018) : QChar(0x2019);
    const bool pair = m_caret >= 2 && at(m_caret - 2) == single;
    const int from = m_caret - (pair ? 2 : 1);
    const CharStyle style = from < m_file.styles.size() ? m_file.styles[from] : std::nullopt;
    const QChar mark = pair ? (single == QChar(0x2018) ? QChar(0x201C) : QChar(0x201D)) : single;
    replace(from, m_caret, QString(mark), style);
    m_anchor = m_caret;
}

void TextEditor::newParagraph()
{
    deleteSelection();
    insertCharacter('\n', std::nullopt);
    tidySpaces();                        // no space at the start of the new paragraph
}

int TextEditor::previousCharacter(const QString &text, int position)
{
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    finder.setPosition(position);
    const qsizetype p = finder.toPreviousBoundary();
    return p < 0 ? 0 : int(p);
}

int TextEditor::nextCharacter(const QString &text, int position)
{
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    finder.setPosition(position);
    const qsizetype p = finder.toNextBoundary();
    return p < 0 ? int(text.size()) : int(p);
}

bool TextEditor::deleteBackward()
{
    if (deleteSelection())
        return true;
    // Delete just after a space typed before a space (which stepped over it): back
    // before it, as if the typed space were taken out.
    if (m_spaceTyped && isSpace(at(m_caret - 1))) {
        m_caret -= 1;
        m_anchor = m_caret;
        m_spaceTyped = false;
        return true;
    }
    // At the start of a paragraph (the document's first too), what stands before it
    // goes first, nearest first: a vertical space or fill, then a page break.
    if (m_caret == 0 || at(m_caret - 1) == '\n') {
        matchParagraphs();
        ParagraphStyle &o = m_file.paragraphs[paragraphAt(m_caret)];
        if (o && (o->vboxBefore || o->vfillBefore)) {
            o->vboxBefore.reset();
            o->vfillBefore.reset();
            if (o->isEmpty())
                o.reset();
            return true;
        }
    }
    if (m_caret == 0)
        return false;
    if (at(m_caret - 1) == '\n') {
        ParagraphStyle &o = m_file.paragraphs[paragraphAt(m_caret)];
        if (o && o->pageBreakBefore) {
            o->pageBreakBefore.reset();
            if (o->isEmpty())
                o.reset();
            return true;
        }
        // Just after a table of contents or an index: take it out (its paragraph is
        // empty); the paragraph after it keeps its settings.
        const int p = paragraphAt(m_caret);
        if (isContents(p - 1)) {
            const ParagraphStyle keep = m_file.paragraphs[p];
            removeBefore();
            m_file.paragraphs[p - 1] = keep;
            return true;
        }
    }
    const int from = previousCharacter(m_file.text, m_caret);
    replace(from, m_caret, QString(), std::nullopt);
    m_anchor = m_caret;
    tidySpaces();
    return true;
}

bool TextEditor::deleteForward()
{
    if (deleteSelection())
        return true;
    if (m_caret >= m_file.text.size())
        return false;
    replace(m_caret, nextCharacter(m_file.text, m_caret), QString(), std::nullopt);
    m_anchor = m_caret;
    tidySpaces();
    return true;
}

void TextEditor::paste(const QString &text)
{
    QString t = text;
    t.replace("\r\n", "\n");
    t.replace('\r', '\n');
    t.replace(QChar(0x2028), QChar(newline));     // a line separator: a line break
    t.replace('\t', QChar(fill));                  // a tab pasted in: a fill, the nearest thing
    // TeX's quotes as they would be typed, pairs first.
    t.replace("``", QString(QChar(0x201C)));
    t.replace("''", QString(QChar(0x201D)));
    t.replace('`', QChar(0x2018));
    t.replace('\'', QChar(0x2019));
    if (t.endsWith('\n'))
        t.chop(1);                                // a text file's last line feed
    const CharStyle style = typingStyle();
    deleteSelection(false);
    openBeforeContents();
    replace(m_caret, m_caret, t, style);
    m_anchor = m_caret;
    tidySpaces();
}

QString TextEditor::plainText(const QString &text)
{
    QString plain = text;
    plain.replace(QChar(fill), '\t');
    plain.replace(QChar(newline), QChar(0x2028));
    plain.replace(QChar(lineBreak), QChar(0x2028));
    plain.replace(QChar(hbox), ' ');
    plain.remove(QChar(indexMark));
    plain.remove(QChar(footnoteMark));
    plain.remove(QChar(marginMark));
    plain.remove(QChar(mathMark));         // (copying a formula as text: later)
    return plain;
}

QString TextEditor::selectedText() const
{
    return plainText(m_file.text.mid(selectionStart(), selectionEnd() - selectionStart()));
}

// MARK: - Clippings

QByteArray TextEditor::Clipping::toBytes() const
{
    // The piece as a .tx file writes it, inside an object that adds the one flag.
    QJsonObject o;
    o.insert("piece", QJsonDocument::fromJson(piece.toBytes()).object());
    o.insert("startsParagraph", startsParagraph);
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

std::optional<TextEditor::Clipping> TextEditor::Clipping::fromBytes(const QByteArray &bytes)
{
    const QJsonObject o = QJsonDocument::fromJson(bytes).object();
    const std::optional<TXFile> piece = TXFile::fromBytes(QJsonDocument(o.value("piece").toObject()).toJson());
    if (!piece)
        return std::nullopt;             // not TX's, or damaged: the plain text is pasted instead
    Clipping clipping;
    clipping.piece = *piece;
    clipping.startsParagraph = o.value("startsParagraph").toBool();
    return clipping;
}

TextEditor::Clipping TextEditor::selectedClipping() const
{
    Clipping clipping;
    const int from = selectionStart(), to = selectionEnd();
    TXFile &piece = clipping.piece;
    piece.text = m_file.text.mid(from, to - from);
    if (!m_file.styles.isEmpty()) {
        piece.styles = m_file.styles.mid(from, to - from);
        piece.styles.resize(piece.text.size());
    }
    const int first = paragraphAt(from);
    const int count = int(piece.text.count('\n')) + 1;
    for (int p = first; p < first + count; ++p)
        piece.paragraphs.append(p < m_file.paragraphs.size() ? m_file.paragraphs[p] : std::nullopt);
    clipping.startsParagraph = from == 0 || at(from - 1) == '\n';
    return clipping;
}

namespace {

// Paste and Match Style: the settings of the text pasted into, with what the pasted
// character holds (its footnote, formula, index entry or box) kept.
CharStyle matched(const CharStyle &typing, const CharStyle &own)
{
    const std::optional<CharacterOverrides> content = own ? own->contentOnly() : std::nullopt;
    if (!content)
        return typing;
    CharacterOverrides o = typing ? *typing : CharacterOverrides();
    o.boxWidth = content->boxWidth;
    o.indexEntry = content->indexEntry;
    o.indexSortAs = content->indexSortAs;
    o.footnote = content->footnote;
    o.marginNote = content->marginNote;
    o.math = content->math;
    return o;
}

}  // namespace

void TextEditor::pasteClipping(const Clipping &clipping, bool matchStyle)
{
    QString t = clipping.piece.text;
    CharStyles styles = clipping.piece.styles;
    styles.resize(t.size());             // none, if the piece had no settings
    const CharStyle typing = typingStyle();
    if (matchStyle) {
        for (CharStyle &s : styles)
            s = matched(typing, s);
    }
    deleteSelection(false);
    openBeforeContents();

    // Where the piece meets the text around it: no space at the start of a paragraph,
    // and none after another.
    const bool atStart = m_caret == 0 || at(m_caret - 1) == '\n';
    if (!t.isEmpty() && isSpace(t[0]) && (atStart || isSpace(at(m_caret - 1)))) {
        t.remove(0, 1);
        styles.removeFirst();
    }
    if (!t.isEmpty() && isSpace(t.back()) && isSpace(at(m_caret))) {
        t.chop(1);
        styles.removeLast();
    }
    if (t.isEmpty()) {
        tidySpaces();
        return;
    }

    matchParagraphs();
    const int p = paragraphAt(m_caret);
    const ParagraphStyle here = m_file.paragraphs[p];
    const bool emptyHere = atStart && (m_caret >= m_file.text.size() || at(m_caret) == '\n');
    const int from = m_caret;
    replace(from, from, t, std::nullopt);       // the paragraphs split; their settings below

    // The characters' settings.
    bool any = false;
    for (const CharStyle &s : styles)
        any = any || s.has_value();
    if (any && m_file.styles.isEmpty())
        m_file.styles.resize(m_file.text.size());
    if (!m_file.styles.isEmpty()) {
        for (int k = 0; k < t.size(); ++k)
            m_file.styles[from + k] = t[k] == '\n' ? std::nullopt : styles[k];
    }

    // The paragraphs' settings. Matching the style, the new paragraphs keep what
    // replace() gave them: those of the paragraph pasted into, as Return gives.
    const int breaks = int(t.count('\n'));
    if (!matchStyle && breaks > 0) {
        const QList<ParagraphStyle> &pasted = clipping.piece.paragraphs;
        // C++ idiom: a lambda, a small function written where it is used (a block in
        // Objective-C). A chapter's paragraph copied in a book window is the book's own here.
        auto pastedAt = [&pasted](int i) -> ParagraphStyle {
            return i < pasted.size() && pasted[i] ? pasted[i]->withoutInclusion() : std::nullopt;
        };
        for (int i = 1; i < breaks; ++i)
            m_file.paragraphs[p + i] = pastedAt(i);
        // The last new paragraph holds the rest of the one pasted into, after any of
        // the last copied paragraph: that one's settings only if some of it came.
        if (!t.endsWith('\n'))
            m_file.paragraphs[p + breaks] = pastedAt(breaks);
    }
    // Pasted at the start of a paragraph, a copied paragraph that starts there brings
    // its settings too (a heading moved stays a heading), and the paragraph pasted
    // into, now after it, keeps its own.
    if (!matchStyle && atStart && clipping.startsParagraph && (breaks > 0 || emptyHere)) {
        const QList<ParagraphStyle> &pasted = clipping.piece.paragraphs;
        m_file.paragraphs[p] = !pasted.isEmpty() && pasted[0] ? pasted[0]->withoutInclusion() : std::nullopt;
        if (breaks > 0)
            m_file.paragraphs[p + breaks] = here;
    }
    m_anchor = m_caret;
    tidySpaces();
}

QString TextEditor::setHeading(int level)
{
    matchParagraphs();
    const int first = paragraphAt(selectionStart()), last = paragraphAt(selectionEnd());
    // Book: a chapter that reads "Book". Choosing the style the paragraph has already
    // makes it body text again.
    const bool book = level == HeadingStyle::bookLevel;
    const int wanted = book ? HeadingStyle::firstSection : level;
    int now = wanted;
    const ParagraphStyle &start = m_file.paragraphs[first];
    if (level != 0 && start && start->heading == wanted && (start->book == true) == book)
        now = 0;
    for (int p = first; p <= last; ++p) {
        ParagraphOverrides o = m_file.paragraphs[p].value_or(ParagraphOverrides());
        if (now == 0)
            o.heading.reset();
        else
            o.heading = now;
        if (now != 0 && book)
            o.book = true;
        else
            o.book.reset();
        if (now == 0 || !HeadingStyle::isSection(now))
            o.unnumbered.reset();
        m_file.paragraphs[p] = o.isEmpty() ? std::nullopt : std::optional<ParagraphOverrides>(o);
    }
    if (now != 0 && book)
        return QString("Book");
    return now == 0 ? QString("Body Text") : HeadingStyle::names().value(now - 1);
}

bool TextEditor::toggleUnnumbered()
{
    matchParagraphs();
    const int first = paragraphAt(selectionStart()), last = paragraphAt(selectionEnd());
    const ParagraphStyle &start = m_file.paragraphs[first];
    if (!start || !start->heading || !HeadingStyle::isSection(*start->heading))
        return false;
    const bool unnumber = start->unnumbered != true;
    for (int p = first; p <= last; ++p) {
        ParagraphStyle &o = m_file.paragraphs[p];
        if (o && o->heading && HeadingStyle::isSection(*o->heading)) {
            if (unnumber)
                o->unnumbered = true;
            else
                o->unnumbered.reset();
        }
    }
    return true;
}

// Format > Drop Cap: a two-line drop cap on the paragraphs at the insertion point or
// in the selection, or none if the first already has one. Returns true if it put
// them on (for the Edit menu's name of the change).
bool TextEditor::toggleDropCap()
{
    matchParagraphs();
    const int first = paragraphAt(selectionStart()), last = paragraphAt(selectionEnd());
    const bool on = !m_file.paragraphs[first] || !m_file.paragraphs[first]->dropCapLines;
    for (int p = first; p <= last; ++p) {
        ParagraphStyle &o = m_file.paragraphs[p];
        if (!o)
            o = ParagraphOverrides();
        if (on)
            o->dropCapLines = 2;
        else
            o->dropCapLines.reset();
        if (o->isEmpty())
            o.reset();
    }
    return on;
}

bool TextEditor::changeStyles(const std::function<void(CharacterOverrides &, int)> &change)
{
    if (!hasSelection())
        return false;
    if (m_file.styles.isEmpty())
        m_file.styles.resize(m_file.text.size());
    for (int i = selectionStart(); i < selectionEnd(); ++i) {
        if (m_file.text[i] == '\n')
            continue;
        CharacterOverrides o = m_file.styles[i].value_or(CharacterOverrides());
        change(o, i);
        m_file.styles[i] = o.isEmpty() ? std::nullopt : std::optional<CharacterOverrides>(o);
    }
    // No settings left anywhere: the list goes, as a file without styles has none.
    bool any = false;
    for (const CharStyle &style : std::as_const(m_file.styles))
        any = any || style.has_value();
    if (!any)
        m_file.styles.clear();
    return true;
}

bool TextEditor::isContents(int p) const
{
    if (p < 0 || p >= m_file.paragraphs.size() || !m_file.paragraphs[p])
        return false;
    return m_file.paragraphs[p]->contents == true || m_file.paragraphs[p]->printIndex == true;
}

bool TextEditor::insertContents(bool index)
{
    for (const ParagraphStyle &o : std::as_const(m_file.paragraphs))
        if (o && (index ? o->printIndex == true : o->contents == true))
            return false;                // only one
    deleteSelection();
    if (m_caret > 0 && at(m_caret - 1) != '\n') {
        insertCharacter('\n', std::nullopt);
        tidySpaces();
    }
    insertCharacter('\n', std::nullopt);   // an empty paragraph before the insertion point
    matchParagraphs();
    const int p = paragraphAt(m_caret) - 1;
    // The paragraph the insertion point was in keeps all its settings (a chapter stays
    // a chapter); the new empty one before it is the table of contents or the index.
    m_file.paragraphs[p + 1] = m_file.paragraphs[p];
    ParagraphOverrides o;
    if (index)
        o.printIndex = true;
    else
        o.contents = true;
    m_file.paragraphs[p] = o;
    return true;
}

// With the insertion point in a table of contents or an index (whose paragraph is
// empty), put an empty paragraph just before it and leave the insertion point there,
// so that what is typed goes above it.
void TextEditor::openBeforeContents()
{
    matchParagraphs();
    const int p = paragraphAt(m_caret);
    if (!isContents(p))
        return;
    const int position = m_caret;
    replace(position, position, "\n", std::nullopt);
    std::swap(m_file.paragraphs[p], m_file.paragraphs[p + 1]);
    if (m_file.paragraphs[p] && m_file.paragraphs[p]->isEmpty())
        m_file.paragraphs[p].reset();
    m_caret = m_anchor = position;
}

void TextEditor::startParagraphHere(const std::function<void(ParagraphOverrides &)> &change)
{
    deleteSelection();
    if (m_caret > 0 && at(m_caret - 1) != '\n') {
        insertCharacter('\n', std::nullopt);
        tidySpaces();
    }
    matchParagraphs();
    ParagraphStyle &o = m_file.paragraphs[paragraphAt(m_caret)];
    if (!o)
        o = ParagraphOverrides();
    change(*o);
}

bool TextEditor::setMainMatter(bool on)
{
    matchParagraphs();
    bool changed = false;
    for (ParagraphStyle &o : m_file.paragraphs) {
        if (o && o->mainMatter) {
            o->mainMatter.reset();
            if (o->isEmpty())
                o.reset();
            changed = true;
        }
    }
    if (on) {
        ParagraphStyle &o = m_file.paragraphs[paragraphAt(m_caret)];
        if (!o)
            o = ParagraphOverrides();
        o->mainMatter = true;
        changed = true;
    }
    return changed;
}

void TextEditor::setPlainPage(bool on)
{
    matchParagraphs();
    ParagraphStyle &o = m_file.paragraphs[paragraphAt(m_caret)];
    if (!o)
        o = ParagraphOverrides();
    if (on)
        o->plainPage = true;
    else
        o->plainPage.reset();
    if (o->isEmpty())
        o.reset();
}

void TextEditor::insertLines(const QStringList &lines)
{
    if (lines.isEmpty())
        return;
    deleteSelection();
    if (m_caret > 0 && at(m_caret - 1) != '\n')
        insertCharacter('\n', std::nullopt);
    for (int i = 0; i < lines.size(); ++i) {
        for (QChar c : lines[i])
            insertCharacter(c, std::nullopt);
        if (i < lines.size() - 1 || (m_caret < m_file.text.size() && at(m_caret) != '\n'))
            insertCharacter('\n', std::nullopt);
    }
    matchParagraphs();
}

bool TextEditor::setAlignment(Alignment alignment)
{
    matchParagraphs();
    const int first = paragraphAt(selectionStart()), last = paragraphAt(selectionEnd());
    bool changed = false;
    for (int p = first; p <= last; ++p) {
        ParagraphOverrides o = m_file.paragraphs[p].value_or(ParagraphOverrides());
        const std::optional<Alignment> wanted =
            alignment == m_file.settings.alignment ? std::nullopt : std::optional<Alignment>(alignment);
        if (o.alignment == wanted)
            continue;
        o.alignment = wanted;
        m_file.paragraphs[p] = o.isEmpty() ? std::nullopt : std::optional<ParagraphOverrides>(o);
        changed = true;
    }
    return changed;
}
