// Editing a document's text as the user types: the insertion point, the selection,
// and the changes that keep each character's settings and each paragraph's in step
// with the text. TeX's habits are kept as the Swift TX keeps them (PageCanvasView's
// insertText, deleteBackward and friends):
//
// - a space at the start of a paragraph, or a second space in a row, is ignored, as
//   TeX ignores it (a tie or control space takes the place of a plain space);
// - -- becomes an en dash and --- an em dash;
// - ` and ' become ‘ and ’, and `` and '' become “ and ”.
//
// Positions count UTF-16 units of the text (QString's), with paragraphs separated by
// "\n". The editor works on a TXFile that the caller owns, through a reference.

#pragma once

#include "model/TXFile.h"

#include <functional>

class TextEditor
{
public:
    // C++ idiom: `TXFile &file` stores a reference: the editor changes the caller's
    // file itself (as a TXFile * would in C), and must not outlive it.
    TextEditor(TXFile &file, int caret, int anchor);

    int caret() const { return m_caret; }
    int anchor() const { return m_anchor; }
    bool hasSelection() const { return m_anchor != m_caret; }
    int selectionStart() const { return std::min(m_caret, m_anchor); }
    int selectionEnd() const { return std::max(m_caret, m_anchor); }
    void select(int anchor, int caret);

    // The settings new characters get: those of the character before the insertion
    // point (or after it, at the start of a paragraph), without a box or note of its own.
    CharStyle typingStyle() const;
    // ... unless set here: Bold or Italic chosen with nothing selected applies to what
    // is typed next.
    void setTypingStyle(const CharStyle &style)
    {
        m_typing = style;
        m_hasTyping = true;
    }
    // TeX reads two spaces as one, so TX never keeps a second space in a row. A space
    // typed just before a space (at the end of a word) steps over that space instead,
    // and this is true until something else is done: the next letter typed then gets
    // a space of its own before it, so typing " new" there gives "word new next", and
    // Delete steps back. The caller keeps it between keystrokes, as the editor is made
    // anew for each.
    bool spaceTyped() const { return m_spaceTyped; }
    void setSpaceTyped(bool on) { m_spaceTyped = on; }
    // True when the insertion point (with nothing selected) is at the end of a run of
    // characters with settings of their own: at its closing brace, where the insertion
    // point has a second place, outside the brace, for typing without those settings.
    bool atClosingBrace() const;

    // Change the settings of every selected character (not the ends of paragraphs):
    // `change` gets each one's settings (empty for none) and its position. False if
    // nothing is selected.
    bool changeStyles(const std::function<void(CharacterOverrides &, int)> &change);

    // Typed text (in place of the selection), with TeX's rules for spaces, dashes and quotes.
    void type(const QString &typed);
    // Return: a new paragraph, with the settings of the one it was split from (but not
    // its page break, heading-only extras and so on).
    void newParagraph();
    // Delete (Backspace) and Forward Delete: the selection, or one whole character.
    // False if there was nothing to delete.
    bool deleteBackward();
    bool deleteForward();
    // Take out the selection; false if there was none.
    bool deleteSelection(bool tidy = true);
    // Format > Style: the paragraphs at the insertion point or in the selection become
    // headings of `level` (1-3 headings, 4-7 chapter to subsubsection), or body text
    // (0), or body text again if the first already has that level. Returns the change's
    // name for the Edit menu ("Chapter", "Body Text").
    QString setHeading(int level);
    // Format > Style > Unnumbered: the sections made unnumbered (\section*), or
    // numbered again. False if the first isn't a section.
    bool toggleUnnumbered();
    // Format > Drop Cap: two lines, or none if the first paragraph has one; true if on.
    bool toggleDropCap();

    // Edit > Insert Table of Contents and Insert Index: a paragraph of its own at the
    // insertion point, which TX fills. False if the document has one already.
    bool insertContents(bool index);
    // A paragraph starts at the insertion point (the selection taken out, and the
    // paragraph split there unless it starts there), and `change` gives it a break,
    // fill or space before it.
    void startParagraphHere(const std::function<void(ParagraphOverrides &)> &change);
    // Edit > Start Main Matter Here: on the insertion point's paragraph (and no other),
    // or on none. False if nothing changed.
    bool setMainMatter(bool on);
    // Edit > No Header or Footer on This Page: on the insertion point's paragraph, or
    // taken off it (LaTeX's \thispagestyle{empty}).
    void setPlainPage(bool on);
    // Edit > Include Chapter File: each line a paragraph of its own at the insertion
    // point, as typed (no curly quotes or dashes made).
    void insertLines(const QStringList &lines);
    // Format > Alignment: the selected paragraphs aligned so (an override taken away
    // where it would say what the document says already). False if nothing changed.
    bool setAlignment(Alignment alignment);
    // Whether paragraph p is a table of contents or an index (nothing can be typed in it).
    bool isContents(int p) const;

    // Pasted plain text: Return or line feeds between paragraphs, TeX's quotes curly.
    void paste(const QString &text);

    // What Copy and Cut put on the clipboard for TX itself (beside the plain text other
    // programs get), so that pasting into TX keeps the settings: the selected text,
    // each character's settings (a footnote's text and a formula among them), and the
    // settings of each paragraph the selection touches.
    struct Clipping
    {
        TXFile piece;                    // its document settings are not used
        bool startsParagraph = false;    // the selection began at the start of a paragraph

        // The clipboard's form of it: JSON, as a .tx file is.
        QByteArray toBytes() const;
        static std::optional<Clipping> fromBytes(const QByteArray &bytes);
        static QString mimeType() { return QStringLiteral("application/x-tx-clipping"); }
    };
    Clipping selectedClipping() const;
    // Edit > Paste with a clipping from TX: the characters keep their settings, and
    // the whole paragraphs pasted keep theirs (the paragraph pasted into keeps its own,
    // unless the paste starts it). With `matchStyle` (Edit > Paste and Match Style):
    // the characters take the settings of the text they go into, as if typed there,
    // and paragraphs those of the paragraph pasted into, as Return gives; but footnotes,
    // marginal notes, index entries, formulas and boxes are kept, being text, not looks.
    void pasteClipping(const Clipping &clipping, bool matchStyle);

    // The selection as plain text (TX's special characters turned into their nearest
    // plain equivalents).
    QString selectedText() const;
    static QString plainText(const QString &text);

    // The whole letter before/after a position (an accent typed as its own character
    // goes with its letter), as QTextBoundaryFinder's grapheme boundaries give them.
    static int previousCharacter(const QString &text, int position);
    static int nextCharacter(const QString &text, int position);

    // The low-level change: characters [from, to) replaced by `text`, which gets
    // `style`; the styles and paragraph settings follow.
    void replace(int from, int to, const QString &text, const CharStyle &style);

private:
    QChar at(int i) const { return i >= 0 && i < m_file.text.size() ? m_file.text[i] : QChar(); }
    int paragraphAt(int position) const;     // which paragraph a position is in
    void matchParagraphs();                  // one entry of settings per paragraph
    void insertCharacter(QChar c, const CharStyle &style);
    void removeBefore();
    void removeAfter();
    void tidySpaces();
    void makeDash();
    void makeQuote();
    void openBeforeContents();

    TXFile &m_file;
    CharStyle m_typing;
    bool m_hasTyping = false;
    bool m_spaceTyped = false;
    int m_caret;
    int m_anchor;
};
