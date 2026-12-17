#include "ui/Shortcuts.h"

#include <QAction>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>

namespace Shortcuts {

QString keyText(Qt::KeyboardModifiers modifiers, Qt::Key key)
{
    // NativeText: "⇧⌘G" on the Mac, "Shift+Ctrl+G" elsewhere (Qt writes Command as Ctrl).
    return QKeySequence(QKeyCombination(modifiers, key)).toString(QKeySequence::NativeText);
}

QString modifierText(Qt::KeyboardModifiers modifiers)
{
    // The modifiers with a key, less the key's name.
    const QString space = QKeySequence(Qt::Key_Space).toString(QKeySequence::NativeText);
    QString text = keyText(modifiers, Qt::Key_Space);
    text.chop(space.size());
    return text;
}

namespace {

// "⇧-click" on the Mac, "Shift+click" elsewhere.
QString withMouse(Qt::KeyboardModifiers modifiers, const QString &action)
{
    const QString mods = modifierText(modifiers);
    return mods.endsWith('+') ? mods + action : mods + "-" + action;
}

// The keys for a move, with Home and End (with `modifiers`) added where the system's
// own keys for it are others (on the Mac: Command-Left and Command-Right for the line).
QString withHomeEnd(const QString &keys, Qt::KeyboardModifiers modifiers)
{
    const QString home = keyText(modifiers, Qt::Key_Home), end = keyText(modifiers, Qt::Key_End);
    if (keys.contains(home))
        return keys;
    return keys + QStringLiteral(" / ") + home + QStringLiteral(" / ") + end;
}

}  // namespace

QList<ShortcutSection> extras(Qt::KeyboardModifiers cmdCtrl, Qt::KeyboardModifiers option)
{
    const Qt::KeyboardModifiers Cmd = Qt::ControlModifier, Shift = Qt::ShiftModifier;
    const QString orSep = QStringLiteral(" / ");
    auto tr = [](const char *text) { return QObject::tr(text); };
    QList<ShortcutSection> sections;
    sections.append({tr("Typing"), {
        {"--", tr("En dash –")},
        {"---", tr("Em dash —")},
        {"`` / ''", tr("Opening or closing double quotes “ ”")},
        {"` / '", tr("Opening or closing single quote ‘ ’ (’ is also the apostrophe)")},
        {keyText(option, Qt::Key_Space), tr("Tie: a space where no line breaks (TeX’s ~)")},
        {keyText(option | Shift, Qt::Key_Space), tr("Control space (TeX’s \\␣)")},
        {keyText({}, Qt::Key_Return), tr("New paragraph")},
        {keyText({}, Qt::Key_Backspace),
         tr("At the start of a paragraph after a page break, vertical space or vertical fill: remove it")},
        {keyText({}, Qt::Key_Backspace) + tr(" after it"), tr("Remove a table of contents or an index")},
        {keyText(cmdCtrl, Qt::Key_Up) + orSep + keyText(cmdCtrl, Qt::Key_Down),
         tr("Raise or lower the selected letters (0.05 em a press)")},
        {keyText(cmdCtrl, Qt::Key_Left) + orSep + keyText(cmdCtrl, Qt::Key_Right),
         tr("Less or more space after each selected letter (0.05 em a press)")},
        {tr("Edit > Insert Logo"), tr("The TeX, LaTeX or TX logo, with its letters raised, lowered and kerned")},
    }});
    sections.append({tr("Moving"), {
        {"F3", tr("Fit Page, Fit Width, Actual Size, in turn")},
        {keyText({}, Qt::Key_PageUp) + orSep + keyText({}, Qt::Key_PageDown), tr("Previous or next page")},
        {QKeySequence(QKeySequence::MoveToPreviousWord).toString(QKeySequence::NativeText) + orSep
             + QKeySequence(QKeySequence::MoveToNextWord).toString(QKeySequence::NativeText),
         tr("Word left or right")},
        {withHomeEnd(QKeySequence(QKeySequence::MoveToStartOfLine).toString(QKeySequence::NativeText) + orSep
                         + QKeySequence(QKeySequence::MoveToEndOfLine).toString(QKeySequence::NativeText), {}),
         tr("Start or end of the line")},
        {QKeySequence(QKeySequence::MoveToStartOfBlock).toString(QKeySequence::NativeText) + orSep
             + QKeySequence(QKeySequence::MoveToEndOfBlock).toString(QKeySequence::NativeText),
         tr("Start or end of the paragraph")},
        {withHomeEnd(QKeySequence(QKeySequence::MoveToStartOfDocument).toString(QKeySequence::NativeText) + orSep
                         + QKeySequence(QKeySequence::MoveToEndOfDocument).toString(QKeySequence::NativeText), Cmd),
         tr("Start or end of the document")},
        {modifierText(Shift) + tr(" + any move"), tr("Select as you move")},
        {QKeySequence(QKeySequence::DeleteStartOfWord).toString(QKeySequence::NativeText) + orSep
             + QKeySequence(QKeySequence::DeleteEndOfWord).toString(QKeySequence::NativeText),
         tr("Delete the word before or after the insertion point")},
        {keyText(Cmd, Qt::Key_Backspace), tr("Delete to the start of the line (on the Mac)")},
    }});
    sections.append({tr("Mouse"), {
        {tr("Double-click"), tr("Select a word")},
        {tr("Triple-click"), tr("Select a paragraph")},
        {withMouse(Shift, tr("click")), tr("Select to here")},
        {tr("Right-click a word"), tr("Hyphenation, Cut, Copy, Paste")},
        {tr("Right-click a word underlined in red"),
         tr("Spelling guesses, Learn Spelling, Ignore Spelling (Edit > Check Spelling While Typing)")},
        {tr("Drag a margin guide"), tr("Margins of that page only (F1 shows the guides)")},
        {withMouse(Shift, tr("drag a margin guide")), tr("Margins of every page")},
        {tr("Click “Page n”"), tr("Page Settings (F1 shows the button)")},
        {tr("Click a paragraph’s button"), tr("Paragraph Settings (F1 shows the buttons)")},
        {tr("Click a red brace"), tr("Settings of those characters (F1 shows braces)")},
        {tr("Click a hyphen mark"), tr("Hyphenation of that word (F1 shows the marks)")},
        {tr("Click a footnote"), tr("At the foot of the page: change or remove the footnote")},
        {tr("Click a marginal note"), tr("In the margin: change or remove the note")},
        {tr("Click an index note"), tr("Its red note in the margin (F1 shows them): change or remove the entry")},
    }});
    sections.append({tr("Math"), {
        {"$", tr("Math mode on or off: a formula in the line, or a displayed formula in an empty paragraph")},
        {"$ " + tr("beside a formula"), tr("Back into that formula (or click it)")},
        {"^ / _", tr("Superscript or subscript")},
        {"\\" + tr("name"), tr("A symbol by its TeX name: \\alpha, \\le, \\sum, \\sqrt, \\frac")},
        {keyText({}, Qt::Key_Tab), tr("In a formula: the next empty box")},
        {keyText({}, Qt::Key_Up) + orSep + keyText({}, Qt::Key_Down),
         tr("In a formula: numerator and denominator, superscript and subscript, a root's degree")},
        {"& / \\\\", tr("In a matrix (\\pmatrix, \\bmatrix): the next cell (a new column after the last); a new row")},
        {keyText({}, Qt::Key_Escape) + orSep + keyText({}, Qt::Key_Return), tr("End the formula")},
    }});
    sections.append({tr("TeX Commands"), {
        {"\\" + tr("name") + " " + tr("then a space"),
         tr("A TeX command in the text, the name ended as in TeX (Edit > Type TeX Commands turns this off)")},
        {keyText({}, Qt::Key_Backspace) + orSep + keyText({}, Qt::Key_Escape),
         tr("Take back a letter of the name, or forget it (a name TX doesn't know shows in red)")},
        {"\\newpage \\clearpage / \\pagebreak / \\columnbreak", tr("Page break; page break filling the page; column break")},
        {"\\\\ \\newline / \\linebreak / \\hfill / \\vfill / \\par",
         tr("Line break; stretched line break; fill; vertical fill; new paragraph")},
        {"\\smallskip \\medskip \\bigskip / \\quad \\qquad",
         tr("3, 6 or 12 points before the paragraph; a space 1 or 2 ems wide")},
        {"\\bfseries \\mdseries \\itshape \\upshape \\scshape \\normalfont \\em",
         tr("Bold, not bold, italic, upright, small caps, roman, emphasis (also \\bf \\it \\sc \\rm)")},
        {"\\tiny \\small \\normalsize \\large \\Large … \\Huge", tr("LaTeX’s sizes, for the selection or what is typed next")},
        {"\\centering \\raggedright \\raggedleft \\justifying", tr("The paragraph’s alignment")},
        {"\\tableofcontents \\printindex \\mainmatter", tr("Table of contents; index; main matter starts here")},
        {"\\TeX \\LaTeX \\TX \\today", tr("The logos; today’s date")},
        {"\\% \\$ \\& \\# \\_ \\{ \\} \\textbackslash", tr("The character itself")},
        {"\\ldots \\textendash \\textemdash \\S \\P \\dag \\copyright", tr("… – — § ¶ † ©")},
        {"\\" + keyText({}, Qt::Key_Space), tr("Control space: a space a period doesn’t widen")},
    }});
    sections.append({tr("Dialogs"), {
        {keyText(Cmd, Qt::Key_Return), tr("Footnote or marginal note: Insert (%1 alone starts a new paragraph)")
                                           .arg(keyText({}, Qt::Key_Return))},
        {keyText(Cmd, Qt::Key_B) + orSep + keyText(Cmd, Qt::Key_I), tr("Footnote or marginal note: bold, italic")},
        {keyText(cmdCtrl, Qt::Key_T) + orSep + keyText(cmdCtrl, Qt::Key_L) + orSep + keyText(cmdCtrl, Qt::Key_X),
         tr("Footnote or marginal note: the TeX, LaTeX or TX logo")},
        {keyText({}, Qt::Key_Escape), tr("Cancel; or close this panel")},
    }});
    sections.append({tr("Styles and Sections"), {
        {tr("Body Text, Heading 1–3"), tr("Headings are display lines, such as a title; never numbered")},
        {tr("Chapter … Subsubsection"), tr("Numbered (1, 1.1, 1.1.1) and listed in the table of contents")},
        {tr("Book"), tr("A chapter that reads \u201CBook 2\u201D; books are numbered apart from chapters")},
        {tr("Format > Style"), tr("The same list as the Style popup in Paragraph Settings")},
        {tr("Unnumbered"), tr("A section without a number (LaTeX’s \\section*)")},
        {tr("Edit Style…"), tr("Type, alignment, space and numbering of every paragraph in that style")},
        {tr("Insert Table of Contents"), tr("Chapters, sections and subsections with their pages")},
        {tr("Insert Index"), tr("The index entries in order with their pages")},
        {tr("Start Main Matter Here"),
         tr("A new page, numbered 1 in arabic (front matter before it as Headers and Footers says, e.g. roman)")},
    }});
    sections.append({tr("Books"), {
        {tr("A folder"), tr("One folder per book, with a file named book.tx listing its files, one per line")},
        {"\\tableofcontents", tr("A line in book.tx: the table of contents goes there")},
        {"\\printindex", tr("A line in book.tx: the index goes there")},
        {tr("Include Chapter File\u2026"), tr("In book.tx: add files\u2019 names to the list")},
        {tr("Export Book as PDF\u2026"), tr("In book.tx: the whole book, Chicago style")},
        {tr("Export Book as LaTeX\u2026"), tr("In book.tx: the whole book as one .tex file, for LuaLaTeX")},
    }});
    sections.append({tr("Headers and Footers"), {
        {tr("Document menu"), tr("Headers and Footers…: left, center and right parts of each")},
        {"\\thepage", tr("The page number, typed in any part (or Insert)")},
        {"\\leftmark", tr("The chapter (“Chapter 2. Methods”), or the section without chapters")},
        {"\\rightmark", tr("The section (“2.3. Sampling”), or the subsection without chapters")},
        {tr("Chapter pages"),
         tr("A chapter’s first page shows only its page number, centered in the footer (LaTeX’s plain style)")},
        {tr("Start on page"), tr("Pages before it (a title page) have none")},
        {tr("No Header or Footer on This Page"),
         tr("Edit menu: the page the paragraph starts on has neither, wherever it falls (\\thispagestyle{empty})")},
        {tr("Number that page"), tr("Its page number; the pages after count on")},
        {tr("Numbers"), tr("Arabic (1, 2, 3) or lowercase roman (i, ii, iii)")},
        {tr("Pages"), tr("The same on every page, or different on left and right pages (book)")},
        {tr("Arabic from page"), tr("Main matter: arabic numbers from there, starting again")},
        {tr("Format… under a box"), tr("Font, size, style, capitals, underline of that part")},
    }});
    return sections;
}

namespace {

// Every item in `menu` (and its submenus) that has a key; an item of a submenu
// with the submenu's name before it ("Style > Chapter"), so a search finds it by either.
void collect(const QMenu *menu, QList<Shortcut> &list, const QString &prefix = QString())
{
    for (QAction *action : menu->actions()) {
        if (action->menu()) {
            QString sub = action->text();
            sub.remove('&');
            collect(action->menu(), list, prefix + sub + " > ");
            continue;
        }
        if (action->isSeparator() || !action->isVisible() || action->shortcut().isEmpty())
            continue;
        QString title = action->text();
        title.remove(QChar(0x2026));            // "Find…" as "Find"
        title.remove('&');                      // the mnemonic marks of Linux and Windows
        // Every key the command has ("F1 or ⌘8"), the menu's own first.
        QStringList keys;
        for (const QKeySequence &k : action->shortcuts())
            keys.append(k.toString(QKeySequence::NativeText));
        list.append({keys.join(QObject::tr(" or ")), prefix + title});
    }
}

}  // namespace

QList<ShortcutSection> fromMenus(const QMenuBar *bar)
{
    QList<ShortcutSection> sections;
    if (!bar)
        return sections;
    for (QAction *top : bar->actions()) {
        if (!top->menu())
            continue;
        QList<Shortcut> list;
        collect(top->menu(), list);
        if (list.isEmpty())
            continue;
        QString title = top->text();
        title.remove('&');
        sections.append({title, list});
    }
    return sections;
}

ShortcutSection essentials(const QList<ShortcutSection> &menus)
{
    // The commands used most, in the order of a day's work: the menus' own names
    // and keys, so the list can never disagree with them.
    const QStringList wanted = {
        "New", "Open", "Save", "Print",
        "Undo", "Redo", "Cut", "Copy", "Paste",
        "Find > Find", "Find > Find Next",
        "Font > Bold", "Font > Italic",
        "Style > Body Text", "Style > Chapter", "Style > Section",
        "Insert Footnote", "Insert Page Break",
        "Paragraph Settings", "Character Settings", "Document Settings",
        "Show Invisibles", "Hide Invisibles", "Show TX Shortcuts",
    };
    ShortcutSection result{QObject::tr("Essentials"), {}};
    for (const QString &name : wanted) {
        for (const ShortcutSection &section : menus) {
            for (const Shortcut &s : section.shortcuts) {
                // Undo and Redo carry what they undo in their names ("Undo Typing").
                const bool undo = (name == "Undo" || name == "Redo") && s.action.startsWith(name);
                if (s.action == name || undo)
                    result.shortcuts.append({s.keys, undo ? name : s.action});
            }
        }
    }
    // F3 is a key of the window's, in no menu.
    result.shortcuts.append({"F3", QObject::tr("Fit Page, Fit Width, Actual Size, in turn")});
    return result;
}

QList<ShortcutSection> matching(const QString &query, const QList<ShortcutSection> &sections)
{
    QList<ShortcutSection> result;
    for (const ShortcutSection &section : sections) {
        ShortcutSection found{section.title, {}};
        for (const Shortcut &s : section.shortcuts) {
            if (s.action.contains(query, Qt::CaseInsensitive) || s.keys.contains(query, Qt::CaseInsensitive))
                found.shortcuts.append(s);
        }
        if (!found.shortcuts.isEmpty())
            result.append(found);
    }
    return result;
}

}  // namespace Shortcuts
