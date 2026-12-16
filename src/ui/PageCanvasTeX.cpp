// TeX commands typed in the text: a backslash, a name, and a space (or any other
// character that isn't a letter), as in TeX: \newpage, \bfseries, \large, \%. The
// name shows above the insertion point while it is typed; Backspace takes back a
// letter and Escape forgets it. Each command does what one of TX's own does, and is
// one step for Undo, named after it ("Undo \newpage"). Edit > Type TeX Commands turns
// this off, and a backslash is then only a backslash. The table of names is in
// model/TeXCommands.

#include "ui/PageCanvas.h"

#include "model/TextEditor.h"
#include "ui/Application.h"

#include <QApplication>
#include <QDate>
#include <QKeyEvent>
#include <QLocale>
#include <QPainter>

namespace {

bool isLetter(QChar c)
{
    // TeX's letters: A to Z and a to z, no others.
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// The colors of the name being typed: math mode's yellow on navy, or on red when no
// command begins so.
const QColor kNavy(16, 32, 96);
const QColor kYellow(255, 221, 51);
const QColor kRed(214, 0, 0);

}  // namespace

bool PageCanvas::texKeyPress(QKeyEvent *event)
{
    const bool commandKey = event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier);
    if (m_texCommand.isEmpty()) {
        if (event->text() == "\\" && !commandKey && Application::typesTeXCommands()) {
            m_texCommand = "\\";
            update();
            return true;
        }
        return false;
    }
    const int key = event->key();
    // Shift, Option, Command, Control or Caps Lock pressed alone (Shift for the L of
    // \LARGE): nothing yet; the letter comes with the next key.
    if (key == Qt::Key_Shift || key == Qt::Key_Alt || key == Qt::Key_Control || key == Qt::Key_Meta
        || key == Qt::Key_CapsLock || key == Qt::Key_AltGr)
        return true;
    if (key == Qt::Key_Backspace) {
        m_texCommand.chop(1);                    // the backslash too: then there is none
        update();
        return true;
    }
    if (key == Qt::Key_Escape) {
        m_texCommand.clear();
        update();
        return true;
    }
    if (key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Tab) {
        finishTeXCommand();                      // used up, as a space would be
        return true;
    }
    const QString typed = event->text();
    if (!commandKey && !typed.isEmpty() && typed[0].isPrint()) {
        texTyped(typed);
        return true;
    }
    // Any other key (an arrow, a menu's shortcut): the name is forgotten, and the key
    // does its own work.
    m_texCommand.clear();
    update();
    return false;
}

void PageCanvas::texTyped(const QString &text)
{
    for (int i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (!m_texCommand.isEmpty()) {
            if (isLetter(c)) {
                m_texCommand += c;
                update();
                continue;
            }
            if (m_texCommand == "\\") {
                // A backslash and one other character: \%, \\, "\ ".
                m_texCommand += c;
                if (!finishTeXCommand())
                    return;
                continue;
            }
            if (!finishTeXCommand())
                return;                          // the name stays, to correct
            if (c == ' ')
                continue;                        // the space only ended the name
        }
        if (m_math) {                            // a command or $ began a formula
            mathTyped(text.mid(i));
            return;
        }
        if (c == '\\' && Application::typesTeXCommands()) {
            m_texCommand = "\\";
            update();
        } else if (c == '$') {
            toggleMathMode();
        } else {
            edit(tr("Typing"), true, [c](TextEditor &e) {
                e.type(QString(c));
                return true;
            });
        }
    }
}

bool PageCanvas::finishTeXCommand()
{
    const QString name = m_texCommand.mid(1);
    if (name.isEmpty()) {
        m_texCommand.clear();
        update();
        return true;
    }
    const TeXCommands::Command *command = TeXCommands::named(name);
    if (!command) {
        QApplication::beep();                    // a name TX doesn't know: it stays, in red
        update();
        return false;
    }
    m_texCommand.clear();
    update();
    runTeXCommand(*command);
    return true;
}

void PageCanvas::runTeXCommand(const TeXCommands::Command &command)
{
    using TeXCommands::Kind;
    const QString title = "\\" + command.name;
    switch (command.kind) {
    case Kind::Text: {
        const QString text = command.text;
        edit(tr("Typing"), true, [text](TextEditor &e) {
            e.type(text);
            return true;
        });
        break;
    }
    case Kind::PageBreak:
        paragraphCommand(title, [&command](ParagraphOverrides &o) { o.pageBreakBefore = command.pageBreak; });
        break;
    case Kind::VerticalFill:
        insertVerticalFill();
        break;
    case Kind::VerticalSpace:
        paragraphCommand(title, [&command](ParagraphOverrides &o) {
            o.vboxBefore = command.length;
            o.vfillBefore.reset();
        });
        break;
    case Kind::HorizontalSpace: {
        // So many ems of the type at the insertion point.
        const LineBuilder *b = builderAt(std::max(0, m_caret - 1));
        const Scaled em = b ? b->spec().size : m_file.settings.fontSize;
        const Scaled width = Scaled(qint64(em) * command.length / 65536);
        edit(title, false, [width](TextEditor &e) {
            CharacterOverrides style = e.typingStyle().value_or(CharacterOverrides());
            style.boxWidth = width;
            e.setTypingStyle(style);
            e.type(QString(QChar(LineBuilder::hbox)));
            return true;
        });
        break;
    }
    case Kind::Paragraph:
        edit(title, false, [](TextEditor &e) {
            e.newParagraph();
            return true;
        });
        break;
    case Kind::Contents:
        insertContents(false);
        break;
    case Kind::Index:
        insertContents(true);
        break;
    case Kind::MainMatter:
        edit(title, false, [](TextEditor &e) { return e.setMainMatter(true); });
        break;
    case Kind::Logo:
        insertLogo(command.text);
        break;
    case Kind::Today: {
        // As LaTeX writes it: "December 15, 2026".
        const QString date = QLocale(QLocale::English).toString(QDate::currentDate(), "MMMM d, yyyy");
        edit(title, false, [date](TextEditor &e) {
            e.type(date);
            return true;
        });
        break;
    }
    case Kind::Alignment:
        setAlignment(command.alignment, title);
        break;
    case Kind::Font:
        // As Format > Font: the selection, or what is typed next.
        changeStyles(title, [&command](CharacterOverrides &o, int) {
            if (command.bold)
                o.bold = *command.bold;
            if (command.italic)
                o.italic = *command.italic;
            if (command.smallCaps) {
                if (*command.smallCaps)
                    o.caps = Caps::SmallCaps;
                else
                    o.caps.reset();
            }
        });
        break;
    case Kind::Emphasis:
        toggleItalic();
        break;
    case Kind::Size: {
        const bool normal = command.sizeStep == 4;
        const Scaled size = TeXCommands::size(command.sizeStep, m_file.settings.fontSize);
        changeStyles(title, [normal, size](CharacterOverrides &o, int) {
            if (normal)
                o.fontSize.reset();
            else
                o.fontSize = size;
        });
        break;
    }
    }
}

// The name being typed, in a tag just above the insertion point.
void PageCanvas::drawTeXCommand(QPainter &p)
{
    if (m_texCommand.isEmpty())
        return;
    const QRectF caret = caretRect();
    QFont font = this->font();
    font.setPixelSize(18);
    font.setBold(true);
    p.setFont(font);
    const QFontMetricsF metrics(font);
    const QRectF r(caret.left(), caret.top() - metrics.height() - 10, metrics.horizontalAdvance(m_texCommand) + 12,
                   metrics.height() + 6);
    const bool known = m_texCommand == "\\" || TeXCommands::isPrefix(m_texCommand.mid(1));
    p.setPen(Qt::NoPen);
    p.setBrush(known ? kNavy : kRed);
    p.drawRoundedRect(r, 4, 4);
    p.setPen(known ? kYellow : Qt::white);
    p.drawText(r, Qt::AlignCenter, m_texCommand);
}
