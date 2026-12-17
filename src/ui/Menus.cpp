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
        [bar] { ShortcutsPanel::shared()->toggle(bar, Platform::commandControl(), Platform::optionKey()); });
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
    add(file, QObject::tr("Export as PDF…"), {}, [window] { window->exportAsPdf(); });
    QAction *exportBook = add(file, QObject::tr("Export Book as PDF…"), {}, [window] { window->exportBookAsPdf(); });
    QObject::connect(file, &QMenu::aboutToShow, exportBook, [exportBook, window] { exportBook->setEnabled(window->isBook()); });
    add(file, QObject::tr("Export as LaTeX…"), {}, [window] { window->exportAsLaTeX(); });
    QAction *exportBookTeX = add(file, QObject::tr("Export Book as LaTeX…"), {}, [window] { window->exportBookAsLaTeX(); });
    QObject::connect(file, &QMenu::aboutToShow, exportBookTeX, [exportBookTeX, window] { exportBookTeX->setEnabled(window->isBook()); });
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
    // Option-Shift-Command-V, as in the Mac's own programs (Ctrl+Alt+Shift+V elsewhere).
    add(edit, QObject::tr("Paste and Match Style"), key(Cmd | Opt | Shift, Qt::Key_V),
        [window] { window->canvas()->pasteAndMatchStyle(); });
    add(edit, QObject::tr("Select All"), QKeySequence::SelectAll, [window] { window->canvas()->selectAll(); });
    // Type TeX Commands: checked or not, for every window (each window's menus show
    // the setting as it is when opened).
    QAction *texCommands = add(edit, QObject::tr("Type TeX Commands"), {}, [] {
        Application::setTypesTeXCommands(!Application::typesTeXCommands());
    });
    texCommands->setCheckable(true);
    texCommands->setChecked(Application::typesTeXCommands());
    QObject::connect(edit, &QMenu::aboutToShow, texCommands,
                     [texCommands] { texCommands->setChecked(Application::typesTeXCommands()); });
    // Check Spelling While Typing: red wavy lines under misspelled words, in every
    // window; dimmed where the system has no checker (Linux without Hunspell).
    QAction *spelling = add(edit, QObject::tr("Check Spelling While Typing"), {}, [] {
        PageCanvas::setChecksSpelling(!Application::checksSpelling());
    });
    spelling->setCheckable(true);
    QObject::connect(edit, &QMenu::aboutToShow, spelling, [spelling] {
        spelling->setEnabled(Platform::canCheckSpelling());
        spelling->setChecked(Application::checksSpelling() && Platform::canCheckSpelling());
    });
    edit->addSeparator();
    QMenu *find = edit->addMenu(QObject::tr("Find"));
    add(find, QObject::tr("Find…"), key(Cmd, Qt::Key_F), [] { FindPanel::shared()->showPanel(false); });
    // Find and Replace: Ctrl+H on Linux and Windows, as in Word and LibreOffice
    // (QKeySequence::Replace, which the Mac has none of: there Command-H hides TX, so
    // it is Shift-Command-H, as in Word for the Mac).
    QAction *replace = add(find, QObject::tr("Find and Replace…"), {}, [] { FindPanel::shared()->showPanel(true); });
    {
        QList<QKeySequence> keys = QKeySequence::keyBindings(QKeySequence::Replace);
        replace->setShortcuts(keys.isEmpty() ? QList<QKeySequence>{key(Cmd | Shift, Qt::Key_H)} : keys);
    }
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
    // Option-Tab on the Mac; Ctrl+Tab elsewhere, where Alt+Tab switches programs.
    const Qt::KeyboardModifiers option = Platform::optionKey();
    add(edit, QObject::tr("Insert Fill"), key(option, Qt::Key_Tab),
        [window] { window->canvas()->insertSpecial(LineBuilder::fill, QObject::tr("Insert Fill")); });
    add(edit, QObject::tr("Insert Vertical Fill"), key(option | Shift, Qt::Key_Tab),
        [window] { window->canvas()->insertVerticalFill(); });
    add(edit, QObject::tr("Insert Horizontal Space…"), {}, [window] { window->canvas()->insertHorizontalSpace(); });
    add(edit, QObject::tr("Insert Vertical Space…"), {}, [window] { window->canvas()->insertVerticalSpace(); });
    edit->addSeparator();
    add(edit, QObject::tr("Insert Table of Contents"), QKeySequence(), [window] { window->canvas()->insertContents(false); });
    add(edit, QObject::tr("Insert Index Entry…"), key(Qt::Key_F6), [window] { window->canvas()->insertIndexEntry(); });
    add(edit, QObject::tr("Insert Index"), QKeySequence(), [window] { window->canvas()->insertContents(true); });
    QMenu *logo = edit->addMenu(QObject::tr("Insert Logo"));
    // Command-Control T, L and X (Ctrl+Alt+Shift on Linux and Windows).
    const Qt::KeyboardModifiers logoKeys = Platform::commandControl();
    add(logo, QObject::tr("TeX"), key(logoKeys, Qt::Key_T), [window] { window->canvas()->insertLogo("TeX"); });
    add(logo, QObject::tr("LaTeX"), key(logoKeys, Qt::Key_L), [window] { window->canvas()->insertLogo("LaTeX"); });
    add(logo, QObject::tr("TX"), key(logoKeys, Qt::Key_X), [window] { window->canvas()->insertLogo("TX"); });
    QAction *footnote = add(edit, QObject::tr("Insert Footnote…"), key(Qt::Key_F7), [window] { window->canvas()->insertNote(false); });
    footnote->setShortcuts({key(Qt::Key_F7), key(Cmd | Opt, Qt::Key_F)});   // and Word's key
    add(edit, QObject::tr("Insert Marginal Note…"), key(Qt::Key_F8), [window] { window->canvas()->insertNote(true); });
    edit->addSeparator();
    QAction *include = add(edit, QObject::tr("Include Chapter File…"), {}, [window] { window->includeChapterFile(); });
    QObject::connect(edit, &QMenu::aboutToShow, include, [include, window] { include->setEnabled(window->isBook()); });
    add(edit, QObject::tr("Start Main Matter Here"), {}, [window] { window->canvas()->toggleMainMatter(); });
    QAction *plainPage = add(edit, QObject::tr("No Header or Footer on This Page"), {},
                             [window] { window->canvas()->togglePlainPage(); });
    plainPage->setCheckable(true);       // a check mark while the paragraph has it
    QObject::connect(edit, &QMenu::aboutToShow, plainPage,
                     [plainPage, window] { plainPage->setChecked(window->canvas()->isPlainPageHere()); });
    edit->addSeparator();
    add(edit, QObject::tr("Insert Line Break"), key(Shift, Qt::Key_Return),
        [window] { window->canvas()->insertSpecial(LineBuilder::newline, QObject::tr("Insert Line Break")); });
    add(edit, QObject::tr("Insert Line Break, Stretched"), key(Shift | Opt, Qt::Key_Return),
        [window] { window->canvas()->insertSpecial(LineBuilder::lineBreak, QObject::tr("Insert Line Break")); });
    // A dollar sign, without the $ key (which will become a command of its own):
    // Command-4, 4 being the key under $ on most keyboards (Control-Command-4 is the
    // Mac's screenshot to the clipboard).
    add(edit, QObject::tr("Insert Dollar Sign"), key(Cmd, Qt::Key_4),
        [window] { window->canvas()->insertSpecial(u'$', QObject::tr("Insert Dollar Sign")); });
    edit->addSeparator();
    add(edit, QObject::tr("Insert Lorem Ipsum"), key(Qt::Key_F12),
        [window] { window->insertParagraphs(PageCanvas::loremIpsum(), QObject::tr("Insert Lorem Ipsum")); });
    // An Easter egg, in no menu and not in the Shortcuts panel: Command-Option-G, then
    // 8 and 7 ("Four score and seven years ago"). A QKeySequence can hold up to four
    // keys pressed one after another, as Emacs's and WordStar's Ctrl+K B do.
    auto *gettysburg = new QAction(window);
    gettysburg->setShortcut(QKeySequence(QKeyCombination(Cmd | Opt, Qt::Key_G), QKeyCombination(Qt::Key_8),
                                         QKeyCombination(Qt::Key_7)));
    QObject::connect(gettysburg, &QAction::triggered, window, [window] {
        window->insertParagraphs(PageCanvas::gettysburgAddress(), QObject::tr("Insert Gettysburg Address"));
    });
    window->addAction(gettysburg);

    // ---- Format
    QMenu *format = bar->addMenu(QObject::tr("F&ormat"));
    QMenu *font = format->addMenu(QObject::tr("Font"));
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
    // ⌘= too, without Shift, and Word's ⌘].
    bigger->setShortcuts({key(Cmd, Qt::Key_Plus), key(Cmd, Qt::Key_Equal), key(Cmd, Qt::Key_BracketRight)});
    QAction *smaller = add(font, QObject::tr("Smaller"), key(Cmd, Qt::Key_Minus), [window] { window->canvas()->changeSize(-kSpPerPoint); });
    smaller->setShortcuts({key(Cmd, Qt::Key_Minus), key(Cmd, Qt::Key_BracketLeft)});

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
    // Paragraph Settings: Command-Option-P. Character Settings (the font, size and
    // the rest): Command-T, the Mac's Show Fonts, and Command-D, Word's Font dialog.
    add(format, QObject::tr("Paragraph Settings…"), key(Cmd | Opt, Qt::Key_P),
        [window] { window->showParagraphSettings(window->canvas()->caretParagraph()); });
    QAction *character = add(format, QObject::tr("Character Settings…"), key(Cmd, Qt::Key_T),
                             [window] { window->showCharacterSettings(); });
    character->setShortcuts({key(Cmd, Qt::Key_T), key(Cmd, Qt::Key_D)});
    // Alignment of the selected paragraphs, with Google Docs' keys (the same on every
    // system, and clear of Command-E, Use Selection for Find).
    QMenu *align = format->addMenu(QObject::tr("Alignment"));
    add(align, QObject::tr("Justified"), key(Cmd | Shift, Qt::Key_J),
        [window] { window->canvas()->setAlignment(Alignment::Justified, QObject::tr("Justify")); });
    add(align, QObject::tr("Flush Left (Ragged Right)"), key(Cmd | Shift, Qt::Key_L),
        [window] { window->canvas()->setAlignment(Alignment::RaggedRight, QObject::tr("Flush Left")); });
    add(align, QObject::tr("Centered"), key(Cmd | Shift, Qt::Key_E),
        [window] { window->canvas()->setAlignment(Alignment::Centered, QObject::tr("Center")); });
    add(align, QObject::tr("Flush Right (Ragged Left)"), key(Cmd | Shift, Qt::Key_R),
        [window] { window->canvas()->setAlignment(Alignment::RaggedLeft, QObject::tr("Flush Right")); });
    add(format, QObject::tr("Remove Character Settings"), {}, [window] { window->canvas()->removeCharacterSettings(); });
    format->addSeparator();
    add(format, QObject::tr("Hyphenation…"), {}, [window] { window->canvas()->showHyphenation(); });
    add(format, QObject::tr("Drop Cap"), {}, [window] { window->canvas()->toggleDropCap(); });
    format->addSeparator();
    QMenu *style = format->addMenu(QObject::tr("Style"));
    // The numbered levels are a book's or paper's bones, used most: Command-Option-1
    // to 4, as Word and Google Docs put Heading 1 to 4 there. Body Text is
    // Command-Option-0, as Google Docs' Normal Text. The display headings, never
    // numbered, are Command-Control-1 to 3.
    add(style, QObject::tr("Body Text"), key(Cmd | Opt, Qt::Key_0), [window] { window->canvas()->setHeading(0); });
    add(style, QObject::tr("Heading 1"), key(cmdCtrl, Qt::Key_1), [window] { window->canvas()->setHeading(1); });
    add(style, QObject::tr("Heading 2"), key(cmdCtrl, Qt::Key_2), [window] { window->canvas()->setHeading(2); });
    add(style, QObject::tr("Heading 3"), key(cmdCtrl, Qt::Key_3), [window] { window->canvas()->setHeading(3); });
    // Book: a chapter that reads "Book 1", Command-Option-B.
    add(style, QObject::tr("Book"), key(Cmd | Opt, Qt::Key_B),
        [window] { window->canvas()->setHeading(HeadingStyle::bookLevel); });
    add(style, QObject::tr("Chapter"), key(Cmd | Opt, Qt::Key_1), [window] { window->canvas()->setHeading(4); });
    add(style, QObject::tr("Section"), key(Cmd | Opt, Qt::Key_2), [window] { window->canvas()->setHeading(5); });
    add(style, QObject::tr("Subsection"), key(Cmd | Opt, Qt::Key_3), [window] { window->canvas()->setHeading(6); });
    add(style, QObject::tr("Subsubsection"), key(Cmd | Opt, Qt::Key_4), [window] { window->canvas()->setHeading(7); });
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
    add(view, QObject::tr("Magnification"), key(Cmd, Qt::Key_3), [window] { window->chooseMagnification(); });
    view->addSeparator();
    QAction *invisibles = add(view, QObject::tr("Show Invisibles"), key(Qt::Key_F1), [window] {
        window->canvas()->setShowInvisibles(!window->canvas()->showInvisibles());
    });
    invisibles->setShortcuts({key(Qt::Key_F1), key(Cmd, Qt::Key_8)});      // and Word's ⌘8 (show ¶)
    // The title flips between Show and Hide, as in the Swift TX: set it each time the menu opens.
    QAction *overfull = add(view, QObject::tr("Hide Overfull Marks"), key(Qt::Key_F4), [window] {
        window->canvas()->setShowOverfullMarks(!window->canvas()->showOverfullMarks());
    });
    // Tabs (the Mac's own; AppKit adds Show Previous Tab, Show Next Tab, Move Tab to New
    // Window and Merge All Windows to the Window menu by itself).
    QAction *tabBar = nullptr;
    if (Platform::hasWindowTabs()) {
        view->addSeparator();
        tabBar = add(view, QObject::tr("Show Tab Bar"), {},
                     [window] { Platform::tabCommand(window, Platform::TabCommand::ToggleTabBar); });
        add(view, QObject::tr("Show All Tabs"), key(Cmd | Shift, Qt::Key_Backslash),
            [window] { Platform::tabCommand(window, Platform::TabCommand::ShowAllTabs); });
    }
    view->addSeparator();
    // Show Advanced Settings: checked or not. Qt idiom: the ApplicationSpecificRole
    // makes Qt move the item into the TX menu on the Mac (beside About and Settings);
    // on Linux and Windows it stays here, at the end of the View menu.
    QAction *advanced = add(view, QObject::tr("Show Advanced Settings"), {}, [] {
        Application::setShowsAdvancedSettings(!Application::showsAdvancedSettings());
    });
    advanced->setObjectName("showAdvancedSettings");   // so each window can find it (DocumentWindow::changeEvent)
    advanced->setCheckable(true);
    advanced->setChecked(Application::showsAdvancedSettings());
    advanced->setMenuRole(QAction::ApplicationSpecificRole);
    QObject::connect(view, &QMenu::aboutToShow, [window, guides, invisibles, overfull, tabBar] {
        if (tabBar)
            tabBar->setText(Platform::tabBarShown(window) ? QObject::tr("Hide Tab Bar") : QObject::tr("Show Tab Bar"));
        guides->setText(window->canvas()->showMarginGuides() ? QObject::tr("Hide Margin Guides")
                                                             : QObject::tr("Show Margin Guides"));
        invisibles->setText(window->canvas()->showInvisibles() ? QObject::tr("Hide Invisibles")
                                                               : QObject::tr("Show Invisibles"));
        overfull->setText(window->canvas()->showOverfullMarks() ? QObject::tr("Hide Overfull Marks")
                                                                : QObject::tr("Show Overfull Marks"));
    });

    // ---- Document
    QMenu *document = bar->addMenu(QObject::tr("&Document"));
    // Command-comma, where Mac programs keep their settings (TX's settings are the
    // document's); Shift-Command-comma, the old key, still works.
    QAction *settings = add(document, QObject::tr("Document Settings…"), key(Cmd, Qt::Key_Comma),
                            [window] { window->showDocumentSettings(); });
    settings->setShortcuts({key(Cmd, Qt::Key_Comma), key(Cmd | Shift, Qt::Key_Comma)});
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
        [bar] { ShortcutsPanel::shared()->toggle(bar, Platform::commandControl(), Platform::optionKey()); });
    QAction *about = add(help, QObject::tr("About TX"), {}, [app] { app->showAbout(); });
    about->setMenuRole(QAction::AboutRole);
}
