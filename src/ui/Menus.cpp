#include "ui/FindPanel.h"
#include "ui/Menus.h"

#include "platform/Platform.h"
#include "ui/Application.h"
#include "ui/DocumentWindow.h"
#include "ui/Document.h"
#include "ui/PageCanvas.h"
#include "ui/RecentFiles.h"
#include "ui/ShortcutsPanel.h"

#include <QAction>
#include <QFileInfo>
#include <QMenu>
#include <QMenuBar>
#include <QUndoStack>

#include <functional>

namespace {

// Keys. Qt writes the Mac's Command key as Ctrl (Qt::CTRL), so Ctrl+S here is
// Command-S on the Mac and Ctrl+S on Linux and Windows. Option is Alt.
const Qt::KeyboardModifiers Cmd = Qt::ControlModifier;
const Qt::KeyboardModifiers Shift = Qt::ShiftModifier;
const Qt::KeyboardModifiers Opt = Qt::AltModifier;

QKeySequence key(Qt::KeyboardModifiers modifiers, Qt::Key k)
{
    return QKeySequence(QKeyCombination(modifiers, k));
}
QKeySequence key(Qt::Key k)             // C++ allows two functions with one name (overloading)
{
    return QKeySequence(k);
}

// Adds a command to a menu. `run` is what it does: a C++ lambda (a closure), or
// nothing (an empty std::function), which leaves the command dimmed until it is ported.
//
// C++ idiom: std::function<void()> holds any callable thing that takes no arguments
// and returns nothing: a function pointer as in C, or a lambda that carries values with it.
QAction *add(QMenu *menu, const QString &title, const QKeySequence &shortcut = {},
             std::function<void()> run = {})
{
    QAction *action = menu->addAction(title);
    action->setShortcut(shortcut);
    // Qt moves items it thinks are About, Settings or Quit into the Mac's TX menu by
    // their titles; TX says itself which ones those are (see the TX menu below).
    action->setMenuRole(QAction::NoRole);
    if (run)
        QObject::connect(action, &QAction::triggered, run);
    else
        action->setEnabled(false);
    return action;
}

// File > Open Recent. It is filled in each time it opens (aboutToShow: is
// menuNeedsUpdate: in Cocoa), so it always shows the list as it is now.
void addOpenRecent(QMenu *file)
{
    Application *app = Application::instance();
    QMenu *recent = file->addMenu(QObject::tr("Open Recent"));
    QObject::connect(recent, &QMenu::aboutToShow, recent, [recent, app] {
        recent->clear();
        const QStringList paths = RecentFiles::paths();
        for (const QString &path : paths)
            add(recent, QFileInfo(path).fileName(), {}, [app, path] { app->openFile(path); });
        recent->addSeparator();
        QAction *clear = add(recent, QObject::tr("Clear Menu"), {}, [] { RecentFiles::clear(); });
        clear->setEnabled(!paths.isEmpty());
    });
}

}  // namespace

void Menus::buildStart(QMenuBar *bar, QWidget *window)
{
    Application *app = Application::instance();
    QMenu *file = bar->addMenu(QObject::tr("&File"));
    add(file, QObject::tr("New"), QKeySequence::New, [app] { app->newDocument(); });
    add(file, QObject::tr("Open…"), QKeySequence::Open, [app] { app->openDocument(); });
    addOpenRecent(file);
    file->addSeparator();
    add(file, QObject::tr("Import Text…"), {}, [app] { app->importText(); });
    file->addSeparator();
    // `window` is nullptr for the Mac's menu bar with no window open: Close is dimmed.
    if (window)
        add(file, QObject::tr("Close"), QKeySequence::Close, [window] { window->close(); });
    else
        add(file, QObject::tr("Close"), QKeySequence::Close);
    QAction *quit = add(file, QObject::tr("Quit TX"), QKeySequence::Quit, [app] { app->quitAfterClosing(); });
    quit->setMenuRole(QAction::QuitRole);

    QMenu *windowMenu = bar->addMenu(QObject::tr("&Window"));
    if (window) {
        add(windowMenu, QObject::tr("Minimize"), key(Cmd, Qt::Key_M), [window] { window->showMinimized(); });
        add(windowMenu, QObject::tr("Zoom"), {}, [window] {
            window->isMaximized() ? window->showNormal() : window->showMaximized();
        });
    } else {
        add(windowMenu, QObject::tr("Minimize"), key(Cmd, Qt::Key_M));
        add(windowMenu, QObject::tr("Zoom"));
    }

    QMenu *help = bar->addMenu(QObject::tr("&Help"));
    add(help, QObject::tr("Show TX Shortcuts"), key(Qt::Key_F5),
        [bar] { ShortcutsPanel::shared()->toggle(bar, Platform::commandControl()); });
    QAction *about = add(help, QObject::tr("About TX"), {}, [app] { app->showAbout(); });
    about->setMenuRole(QAction::AboutRole);
}

void Menus::build(QMenuBar *bar, DocumentWindow *window)
{
    Application *app = Application::instance();

    // A lambda: [captured values](arguments) { body }. [app] copies the pointer into the
    // lambda, so it can call app->newDocument() later, when the command is chosen.
    // ---- File
    QMenu *file = bar->addMenu(QObject::tr("&File"));
    add(file, QObject::tr("New"), QKeySequence::New, [app] { app->newDocument(); });
    add(file, QObject::tr("Open…"), QKeySequence::Open, [app] { app->openDocument(); });
    addOpenRecent(file);
    file->addSeparator();
    add(file, QObject::tr("Close"), QKeySequence::Close, [window] { window->close(); });
    add(file, QObject::tr("Save"), QKeySequence::Save, [window] { window->save(); });
    add(file, QObject::tr("Save As…"), QKeySequence::SaveAs, [window] { window->saveAs(); });
    QAction *revert = add(file, QObject::tr("Revert to Saved"), {}, [window] { window->revertToSaved(); });
    // Only when there is a saved version to go back to and something to undo.
    QObject::connect(file, &QMenu::aboutToShow, revert, [revert, window] {
        revert->setEnabled(!window->filePath().isEmpty() && window->document()->isModified());
    });
    file->addSeparator();
    add(file, QObject::tr("Import Text…"), {}, [] { Application::instance()->importText(); });
    add(file, QObject::tr("Export as Text…"), {}, [window] { window->exportAsText(); });
    add(file, QObject::tr("Export as PDF…"), {}, [window] { window->exportAsPdf(); });
    QAction *exportBook = add(file, QObject::tr("Export Book as PDF…"), {}, [window] { window->exportBookAsPdf(); });
    QObject::connect(file, &QMenu::aboutToShow, exportBook, [exportBook, window] { exportBook->setEnabled(window->isBook()); });
    file->addSeparator();
    add(file, QObject::tr("Print…"), QKeySequence::Print, [window] { window->print(); });

    // The Mac puts About and Quit in the TX menu; Linux and Windows keep Quit at the
    // end of File and About in Help.
    QAction *quit = add(file, QObject::tr("Quit TX"), QKeySequence::Quit, [app] { app->quitAfterClosing(); });
    quit->setMenuRole(QAction::QuitRole);

    // ---- Edit
    QMenu *edit = bar->addMenu(QObject::tr("&Edit"));
    // The undo stack makes these two itself: they dim when there is nothing to undo
    // and name what they undo ("Undo Insert Lorem Ipsum"), as NSUndoManager's do.
    QUndoStack *undo = window->document()->undoStack();
    QAction *undoAction = undo->createUndoAction(edit, QObject::tr("Undo"));
    undoAction->setShortcut(QKeySequence::Undo);
    edit->addAction(undoAction);
    QAction *redoAction = undo->createRedoAction(edit, QObject::tr("Redo"));
    redoAction->setShortcut(QKeySequence::Redo);
    edit->addAction(redoAction);
    edit->addSeparator();
    add(edit, QObject::tr("Cut"), QKeySequence::Cut, [window] { window->canvas()->cut(); });
    add(edit, QObject::tr("Copy"), QKeySequence::Copy, [window] { window->canvas()->copy(); });
    add(edit, QObject::tr("Paste"), QKeySequence::Paste, [window] { window->canvas()->paste(); });
    add(edit, QObject::tr("Select All"), QKeySequence::SelectAll, [window] { window->canvas()->selectAll(); });
    edit->addSeparator();
    QMenu *find = edit->addMenu(QObject::tr("Find"));
    add(find, QObject::tr("Find…"), key(Cmd, Qt::Key_F), [] { FindPanel::shared()->showPanel(false); });
    add(find, QObject::tr("Find and Replace…"), key(Cmd | Opt, Qt::Key_F), [] { FindPanel::shared()->showPanel(true); });
    add(find, QObject::tr("Find Next"), key(Cmd, Qt::Key_G), [] { FindPanel::shared()->find(false); });
    add(find, QObject::tr("Find Previous"), key(Cmd | Shift, Qt::Key_G), [] { FindPanel::shared()->find(true); });
    add(find, QObject::tr("Use Selection for Find"), key(Cmd, Qt::Key_E), [] { FindPanel::shared()->useSelection(); });
    edit->addSeparator();
    add(edit, QObject::tr("Insert Page Break"), key(Cmd, Qt::Key_Return),
        [window] { window->canvas()->insertPageBreak(PageBreak::LeaveSpace); });
    add(edit, QObject::tr("Insert Page Break, Filling the Page"), key(Cmd | Opt, Qt::Key_Return),
        [window] { window->canvas()->insertPageBreak(PageBreak::FillPage); });
    add(edit, QObject::tr("Insert Column Break"), key(Cmd | Shift, Qt::Key_Return),
        [window] { window->canvas()->insertPageBreak(PageBreak::Column); });
    add(edit, QObject::tr("Insert Fill"), key(Opt, Qt::Key_Tab),
        [window] { window->canvas()->insertSpecial(LineBuilder::fill, QObject::tr("Insert Fill")); });
    add(edit, QObject::tr("Insert Vertical Fill"), key(Shift | Opt, Qt::Key_Tab), [window] { window->canvas()->insertVerticalFill(); });
    add(edit, QObject::tr("Insert Horizontal Space…"), {}, [window] { window->canvas()->insertHorizontalSpace(); });
    add(edit, QObject::tr("Insert Vertical Space…"), {}, [window] { window->canvas()->insertVerticalSpace(); });
    edit->addSeparator();
    add(edit, QObject::tr("Insert Table of Contents"), QKeySequence(), [window] { window->canvas()->insertContents(false); });
    add(edit, QObject::tr("Insert Index Entry…"), key(Qt::Key_F6), [window] { window->canvas()->insertIndexEntry(); });
    add(edit, QObject::tr("Insert Index"), QKeySequence(), [window] { window->canvas()->insertContents(true); });
    QMenu *logo = edit->addMenu(QObject::tr("Insert Logo"));
    add(logo, QObject::tr("TeX"), {}, [window] { window->canvas()->insertLogo("TeX"); });
    add(logo, QObject::tr("LaTeX"), {}, [window] { window->canvas()->insertLogo("LaTeX"); });
    add(logo, QObject::tr("TX"), {}, [window] { window->canvas()->insertLogo("TX"); });
    add(edit, QObject::tr("Insert Footnote…"), key(Qt::Key_F7), [window] { window->canvas()->insertNote(false); });
    add(edit, QObject::tr("Insert Marginal Note…"), key(Qt::Key_F8), [window] { window->canvas()->insertNote(true); });
    edit->addSeparator();
    QAction *include = add(edit, QObject::tr("Include Chapter File…"), {}, [window] { window->includeChapterFile(); });
    QObject::connect(edit, &QMenu::aboutToShow, include, [include, window] { include->setEnabled(window->isBook()); });
    add(edit, QObject::tr("Start Main Matter Here"), {}, [window] { window->canvas()->toggleMainMatter(); });
    edit->addSeparator();
    add(edit, QObject::tr("Insert Line Break"), key(Shift, Qt::Key_Return),
        [window] { window->canvas()->insertSpecial(LineBuilder::newline, QObject::tr("Insert Line Break")); });
    add(edit, QObject::tr("Insert Line Break, Stretched"), key(Shift | Opt, Qt::Key_Return),
        [window] { window->canvas()->insertSpecial(LineBuilder::lineBreak, QObject::tr("Insert Line Break")); });
    edit->addSeparator();
    add(edit, QObject::tr("Insert Lorem Ipsum"), key(Qt::Key_F12),
        [window] { window->insertParagraphs(PageCanvas::loremIpsum(), QObject::tr("Insert Lorem Ipsum")); });
    add(edit, QObject::tr("Insert Gettysburg Address"), key(Qt::Key_F11),
        [window] { window->insertParagraphs(PageCanvas::gettysburgAddress(), QObject::tr("Insert Gettysburg Address")); });

    // ---- Format
    QMenu *format = bar->addMenu(QObject::tr("F&ormat"));
    QMenu *font = format->addMenu(QObject::tr("Font"));
    add(font, QObject::tr("Show Fonts"), key(Cmd, Qt::Key_T));
    add(font, QObject::tr("Roman"), key(Cmd | Opt, Qt::Key_R), [window] { window->canvas()->makeRoman(); });
    add(font, QObject::tr("Bold"), QKeySequence::Bold, [window] { window->canvas()->toggleBold(); });
    add(font, QObject::tr("Italic"), QKeySequence::Italic, [window] { window->canvas()->toggleItalic(); });
    add(font, QObject::tr("Underline"), QKeySequence::Underline, [window] { window->canvas()->toggleUnderline(); });
    add(font, QObject::tr("Strikethrough"), key(Cmd | Shift, Qt::Key_X), [window] { window->canvas()->toggleStrikethrough(); });
    font->addSeparator();
    add(font, QObject::tr("Small Caps"), key(Cmd | Shift, Qt::Key_K), [window] { window->canvas()->toggleCaps(Caps::SmallCaps); });
    add(font, QObject::tr("All Small Caps"), key(Cmd | Shift | Opt, Qt::Key_K), [window] { window->canvas()->toggleCaps(Caps::AllSmallCaps); });
    font->addSeparator();
    QAction *bigger = add(font, QObject::tr("Bigger"), key(Cmd, Qt::Key_Plus), [window] { window->canvas()->changeSize(kSpPerPoint); });
    bigger->setShortcuts({key(Cmd, Qt::Key_Plus), key(Cmd, Qt::Key_Equal)});   // ⌘= too, without Shift
    add(font, QObject::tr("Smaller"), key(Cmd, Qt::Key_Minus), [window] { window->canvas()->changeSize(-kSpPerPoint); });

    const Qt::KeyboardModifiers cmdCtrl = Platform::commandControl();
    QMenu *position = format->addMenu(QObject::tr("Position"));
    add(position, QObject::tr("Raise"), key(cmdCtrl, Qt::Key_Up), [window] { window->canvas()->shiftCharacters(1, 0); });
    add(position, QObject::tr("Lower"), key(cmdCtrl, Qt::Key_Down), [window] { window->canvas()->shiftCharacters(-1, 0); });
    add(position, QObject::tr("Tighten (Space After)"), key(cmdCtrl, Qt::Key_Left),
        [window] { window->canvas()->shiftCharacters(0, -1); });
    add(position, QObject::tr("Loosen (Space After)"), key(cmdCtrl, Qt::Key_Right),
        [window] { window->canvas()->shiftCharacters(0, 1); });
    position->addSeparator();
    add(position, QObject::tr("Reset Position and Spacing"), {}, [window] { window->canvas()->resetPosition(); });
    format->addSeparator();
    add(format, QObject::tr("Paragraph Settings…"), {},
        [window] { window->showParagraphSettings(window->canvas()->caretParagraph()); });
    add(format, QObject::tr("Character Settings…"), key(Cmd | Opt, Qt::Key_T),
        [window] { window->showCharacterSettings(); });
    add(format, QObject::tr("Remove Character Settings"), {}, [window] { window->canvas()->removeCharacterSettings(); });
    format->addSeparator();
    add(format, QObject::tr("Hyphenation…"), {}, [window] { window->canvas()->showHyphenation(); });
    add(format, QObject::tr("Drop Cap"), {}, [window] { window->canvas()->toggleDropCap(); });
    format->addSeparator();
    QMenu *style = format->addMenu(QObject::tr("Style"));
    add(style, QObject::tr("Body Text"), key(Cmd | Opt, Qt::Key_0), [window] { window->canvas()->setHeading(0); });
    add(style, QObject::tr("Heading 1"), key(Cmd | Opt, Qt::Key_1), [window] { window->canvas()->setHeading(1); });
    add(style, QObject::tr("Heading 2"), key(Cmd | Opt, Qt::Key_2), [window] { window->canvas()->setHeading(2); });
    add(style, QObject::tr("Heading 3"), key(Cmd | Opt, Qt::Key_3), [window] { window->canvas()->setHeading(3); });
    add(style, QObject::tr("Chapter"), key(cmdCtrl, Qt::Key_0), [window] { window->canvas()->setHeading(4); });
    add(style, QObject::tr("Section"), key(cmdCtrl, Qt::Key_1), [window] { window->canvas()->setHeading(5); });
    add(style, QObject::tr("Subsection"), key(cmdCtrl, Qt::Key_2), [window] { window->canvas()->setHeading(6); });
    add(style, QObject::tr("Subsubsection"), key(cmdCtrl, Qt::Key_3), [window] { window->canvas()->setHeading(7); });
    style->addSeparator();
    add(style, QObject::tr("Unnumbered"), {}, [window] { window->canvas()->toggleUnnumbered(); });
    style->addSeparator();
    add(style, QObject::tr("Edit Style…"), {}, [window] { window->editStyle(); });
    add(style, QObject::tr("Use This Look for the Style"), {}, [window] { window->useLookForStyle(); });

    // ---- View
    QMenu *view = bar->addMenu(QObject::tr("&View"));
    QAction *guides = add(view, QObject::tr("Hide Margin Guides"), key(Qt::Key_F2), [window] { window->toggleMarginGuides(); });
    view->addSeparator();
    add(view, QObject::tr("Fit Page"), key(Cmd, Qt::Key_1), [window] { window->fitPage(); });
    add(view, QObject::tr("Fit Width"), key(Cmd, Qt::Key_2), [window] { window->fitWidth(); });
    add(view, QObject::tr("Actual Size"), key(Cmd, Qt::Key_0), [window] { window->actualSize(); });
    view->addSeparator();
    QAction *invisibles = add(view, QObject::tr("Show Invisibles"), key(Qt::Key_F1), [window] {
        window->canvas()->setShowInvisibles(!window->canvas()->showInvisibles());
    });
    // The title flips between Show and Hide, as in the Swift TX: set it each time the menu opens.
    QObject::connect(view, &QMenu::aboutToShow, [window, guides, invisibles] {
        guides->setText(window->canvas()->showMarginGuides() ? QObject::tr("Hide Margin Guides")
                                                             : QObject::tr("Show Margin Guides"));
        invisibles->setText(window->canvas()->showInvisibles() ? QObject::tr("Hide Invisibles")
                                                               : QObject::tr("Show Invisibles"));
    });
    add(view, QObject::tr("Hide Overfull Marks"), key(Qt::Key_F4));

    // ---- Document
    QMenu *document = bar->addMenu(QObject::tr("&Document"));
    add(document, QObject::tr("Document Settings…"), key(Cmd | Shift, Qt::Key_Comma),
        [window] { window->showDocumentSettings(); });
    add(document, QObject::tr("Headers and Footers…"), {}, [window] { window->showHeadersAndFooters(); });

    // ---- Window
    QMenu *windowMenu = bar->addMenu(QObject::tr("&Window"));
    add(windowMenu, QObject::tr("Minimize"), key(Cmd, Qt::Key_M), [window] { window->showMinimized(); });
    add(windowMenu, QObject::tr("Zoom"), {}, [window] {
        window->isMaximized() ? window->showNormal() : window->showMaximized();
    });

    // ---- Help (the Mac adds its search field to a menu named Help by itself)
    QMenu *help = bar->addMenu(QObject::tr("&Help"));
    add(help, QObject::tr("Show TX Shortcuts"), key(Qt::Key_F5),
        [bar] { ShortcutsPanel::shared()->toggle(bar, Platform::commandControl()); });
    QAction *about = add(help, QObject::tr("About TX"), {}, [app] { app->showAbout(); });
    about->setMenuRole(QAction::AboutRole);
}
