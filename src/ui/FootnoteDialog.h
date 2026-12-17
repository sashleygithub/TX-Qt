// The dialog that asks for a footnote's (or marginal note's) text: a small rich-text
// box, with Bold and Italic buttons (Ctrl+B and Ctrl+I while typing in it; Command
// on the Mac), and the TeX, LaTeX and TX logos (their keys as in Edit > Insert Logo).
// A logo's letters keep their raise, kern and size. Return starts a new paragraph of
// the note; Ctrl+Return is OK.
// (FootnoteEditor in Footnotes.swift.)

#pragma once

#include "model/Styles.h"

#include <QDialog>
#include <QList>

#include <functional>

class QTextCharFormat;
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

    // The logo buttons: shown once the dialog is told how to make a logo's letters
    // (measured for the document's type, as Edit > Insert Logo makes them). `keys`:
    // the modifiers of Insert Logo's keys (Platform::commandControl()), with T, L, X.
    // C++ idiom: std::function holds any callable, like a block property in Objective-C.
    using LogoMaker = std::function<QList<LogoLetter>(const QString &logo)>;
    void setLogoLetters(const LogoMaker &maker, Qt::KeyboardModifiers keys = Qt::NoModifier);
    void insertLogo(const QString &logo);    // "TeX", "LaTeX" or "TX", at the insertion point

private:
    void toggle(bool bold);
    // How a character with these settings looks in the box, its raise, kern and size
    // kept in the format for footnote() to read back.
    QTextCharFormat formatFor(const CharStyle &style) const;
    // What is typed next has the bold and italic of the letter before it, but not a
    // logo letter's raise, kern and size.
    void plainTyping();

    QTextEdit *m_text;
    QWidget *m_logos;                         // the logo buttons, hidden until there is a maker
    LogoMaker m_logoLetters;
    qreal m_size = 15;                        // the box's type size, in points
};
