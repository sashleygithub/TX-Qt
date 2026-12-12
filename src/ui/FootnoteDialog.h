// The dialog that asks for a footnote's (or marginal note's) text: a small rich-text
// box, with Bold and Italic buttons (Ctrl+B and Ctrl+I while typing in it; Command
// on the Mac). Return starts a new paragraph of the note; Ctrl+Return is OK.
// (FootnoteEditor in Footnotes.swift.)

#pragma once

#include "model/Styles.h"

#include <QDialog>

class QTextEdit;

class FootnoteDialog : public QDialog
{
    Q_OBJECT

public:
    enum class Kind { Footnote, MarginalNote };
    // What the user chose: Cancel, OK (or Insert), or Remove (editing only).
    // done() reports Remove as this code, beside QDialog's Accepted and Rejected.
    static constexpr int Removed = 2;

    // `note` is the note to change, or nullptr for a new one; `fontName` the
    // document's font (a PostScript name), in which the box shows the text.
    FootnoteDialog(const QString &title, const Footnote *note, const QString &fontName, Kind kind,
                   QWidget *parent = nullptr);

    // The box's text as a note, TeX's quotes made curly; nullopt if it is empty.
    std::optional<Footnote> footnote() const;
    // The box, for tests.
    QTextEdit *textBox() const { return m_text; }

    void toggleBold();
    void toggleItalic();

private:
    void toggle(bool bold);

    QTextEdit *m_text;
};
