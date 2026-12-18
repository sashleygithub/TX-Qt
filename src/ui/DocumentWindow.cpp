#include "ui/DocumentWindow.h"

#include "platform/Platform.h"
#include "ui/Application.h"
#include "ui/Document.h"
#include "ui/DocumentSettingsDialog.h"
#include "ui/ParagraphSettingsDialog.h"
#include "ui/CharacterSettingsDialog.h"
#include "ui/PageSettingsDialog.h"
#include "ui/HeadersFootersDialog.h"
#include "ui/HeadingStyleDialog.h"
#include "layout/LaTeXExport.h"
#include "model/Book.h"
#include "model/TextEditor.h"
#include "ui/MagnificationPopup.h"
#include "ui/MathPalette.h"
#include "ui/Menus.h"
#include "ui/PageCanvas.h"
#include "ui/RecentFiles.h"
#include "ui/StartWindow.h"

#include <QApplication>
#include <QAction>
#include <QMenuBar>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QUrl>
#include <QFileDialog>
#include <QFileInfo>
#include <QSaveFile>
#include <QLabel>
#include <QLayout>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QShortcut>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>

DocumentWindow::DocumentWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setAttribute(Qt::WA_DeleteOnClose);          // free the window (and all its children) when it closes

    m_document = new Document(this);             // the window owns its document
    m_canvas = new PageCanvas;
    m_scroll = new QScrollArea(this);            // `this` is the parent: Qt deletes children with their parent
    m_scroll->setWidget(m_canvas);               // the scroll area now owns the canvas
    m_scroll->setWidgetResizable(true);          // the canvas grows with the window (see PageCanvas::sizeHint)
    m_scroll->setFrameShape(QFrame::NoFrame);

    // Above the pages: a note naming the fonts the document asks for that this
    // computer doesn't have, and the built-in look-alikes TX sets them in. Hidden
    // while every font is here.
    m_fontNote = new QLabel;
    m_fontNote->setWordWrap(true);
    m_fontNote->setContentsMargins(10, 6, 10, 6);
    m_fontNote->setStyleSheet("background: #fff4c2; color: #3a3000; border-bottom: 1px solid #e0cf7a;");
    m_fontNote->hide();
    connect(m_canvas, &PageCanvas::substitutionsChanged, this, &DocumentWindow::showFontNote);
    auto *central = new QWidget;
    auto *column = new QVBoxLayout(central);     // the note, and the pages below it
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(m_fontNote);
    column->addWidget(m_scroll, 1);              // 1: the pages take all the room left
    setCentralWidget(central);

    // Qt idiom: connect(sender, signal, receiver, slot-or-lambda). When the document
    // is saved or edited, the title shows it.
    connect(m_document, &Document::modifiedChanged, this, &QWidget::setWindowModified);
    connect(m_document, &Document::pathChanged, this, [this] {
        updateTitle();
        numberAsInBook();
    });

    Menus::build(menuBar(), this);
    // F3 steps through Fit Page, Fit Width and Actual Size: no menu item, as in the Swift TX, so a
    // shortcut of the window's own. (QShortcut: a key that runs code while the window
    // is in front, like a menu item's key equivalent with no menu item.)
    auto *f3 = new QShortcut(QKeySequence(Qt::Key_F3), this);
    connect(f3, &QShortcut::activated, this, &DocumentWindow::toggleFit);
    m_canvas->setMagnification(QSettings().value("magnification", 2.0).toDouble());
    m_canvas->setViewSize(PageCanvas::ViewSize(QSettings().value("viewSize", 0).toInt()));

    // Two thirds of the screen's height, with the shape of a page and a bit of room.
    const QRect screen = this->screen()->availableGeometry();
    const int h = screen.height() * 2 / 3;
    resize(h * 85 / 100, h);

    m_canvas->setDocument(m_document);
    connect(m_canvas, &PageCanvas::paragraphButtonClicked, this, &DocumentWindow::showParagraphSettings);
    connect(m_canvas, &PageCanvas::characterSettingsRequested, this, &DocumentWindow::showCharacterSettings);
    connect(m_canvas, &PageCanvas::pageButtonClicked, this, &DocumentWindow::showPageSettings);
    m_canvas->setFocus();
    updateTitle();

    // The math light: blue while math mode is on, pale blue when off. A click on it
    // starts or ends math mode, as $ does. On the Mac it sits in the title bar, level
    // with the red, yellow and green window buttons and their size, so the window needs
    // no toolbar. Elsewhere the system draws the title bar, so it goes in a toolbar
    // kept as thin as it can be, in the middle.
    const bool inTitleBar = Platform::addTitleBarLight(this, [this] { m_canvas->toggleMathMode(); });
    if (!inTitleBar) {
        QToolBar *bar = addToolBar(tr("Math"));
        bar->setMovable(false);
        bar->setFloatable(false);
        bar->toggleViewAction()->setVisible(false);
        bar->setContentsMargins(0, 0, 0, 0);
        bar->layout()->setContentsMargins(0, 0, 0, 0);
        // Qt idiom: an empty widget that may grow takes the room on each side (as a
        // flexible space item does in an NSToolbar), so the light sits in the middle.
        auto spacer = [] {
            auto *w = new QWidget;
            w->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            return w;
        };
        bar->addWidget(spacer());
        m_mathLight = new QToolButton;
        m_mathLight->setToolButtonStyle(Qt::ToolButtonIconOnly);
        m_mathLight->setAutoRaise(true);
        m_mathLight->setIconSize(QSize(12, 12));
        m_mathLight->setFocusPolicy(Qt::NoFocus);
        connect(m_mathLight, &QToolButton::clicked, m_canvas, &PageCanvas::toggleMathMode);
        bar->addWidget(m_mathLight);
        bar->addWidget(spacer());
    }
    connect(m_canvas, &PageCanvas::mathModeChanged, this, &DocumentWindow::showMathMode);
    showMathMode(false, false);

    // The spot zooming keeps in the middle is forgotten when the user scrolls: any move
    // of the scroll bars that isn't a zoom's own.
    for (QScrollBar *bar : {m_scroll->verticalScrollBar(), m_scroll->horizontalScrollBar()}) {
        connect(bar, &QScrollBar::valueChanged, this, [this] {
            if (!m_movingToSpot)
                m_haveZoomSpot = false;
        });
    }
    // View > Magnification: a floating panel, made the first time it is wanted.
    connect(m_canvas, &PageCanvas::magnificationChanged, this, &DocumentWindow::showMagnification);
}

void DocumentWindow::showFontNote(const QStringList &substitutions)
{
    if (substitutions.isEmpty()) {
        m_fontNote->hide();
        return;
    }
    const QString text = substitutions.size() == 1
        ? tr("This computer doesn't have a font this document uses, so TX sets it in a look-alike: %1.")
        : tr("This computer doesn't have some fonts this document uses, so TX sets them in look-alikes: %1.");
    m_fontNote->setText(text.arg(substitutions.join(", ")));
    m_fontNote->show();
}

void DocumentWindow::showMagnification()
{
    if (m_zoomPopup && m_zoomPopup->isVisible())
        m_zoomPopup->showMagnification(m_canvas->currentMagnification());
}

void DocumentWindow::zoomTo(double times)
{
    keepingPlace([&] {
        m_canvas->setMagnification(times);
        m_canvas->setViewSize(PageCanvas::ViewSize::Magnified);
        QSettings().setValue("magnification", m_canvas->magnification());
        QSettings().setValue("viewSize", int(PageCanvas::ViewSize::Magnified));
    });
}

void DocumentWindow::showMathMode(bool on, bool display)
{
    // The light: a blue disc when on, a pale blue one when off, with no outline.
    const QColor color = on ? QColor(10, 110, 255) : QColor(165, 200, 255);
    const QString tip = !on ? tr("Math mode ($): a formula in the line, or a displayed formula in an empty paragraph")
                            : display ? tr("Math mode: a displayed formula ($ or a click ends it)")
                                      : tr("Math mode: a formula in the line ($ or a click ends it)");
    if (m_mathLight) {
        // In the toolbar: 12 points across, drawn at twice that for high-resolution screens.
        QPixmap light(24, 24);
        light.setDevicePixelRatio(2);
        light.fill(Qt::transparent);
        {
            QPainter p(&light);
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            p.drawEllipse(QPointF(6, 6), 6, 6);
        }
        m_mathLight->setIcon(QIcon(light));
        m_mathLight->setToolTip(tip);
    } else {
        Platform::setTitleBarLight(this, color, tip);
    }
    if (on)
        MathPalette::shared()->showBeside(this, display);
    else
        MathPalette::shared()->hide();
}

void DocumentWindow::changeEvent(QEvent *event)
{
    // The palette follows the window in front: shown if its document is in math mode.
    if (event->type() == QEvent::ActivationChange && isActiveWindow()) {
        if (m_canvas->inMathMode())
            MathPalette::shared()->showBeside(this, m_canvas->mathIsDisplay());
        else
            MathPalette::shared()->hide();
        // Each window has its own menus: its Show Advanced Settings check mark may be
        // out of date if it was changed in another window.
        if (auto *advanced = menuBar()->findChild<QAction *>("showAdvancedSettings"))
            advanced->setChecked(Application::showsAdvancedSettings());
    }
    QMainWindow::changeEvent(event);
}

QString DocumentWindow::filePath() const
{
    return m_document->path();
}

bool DocumentWindow::load(const QString &path, QString *error)
{
    if (!m_document->load(path, error))
        return false;
    RecentFiles::note(path);
    return true;
}

void DocumentWindow::updateTitle()
{
    // setWindowFilePath shows the file's name as the title; on the Mac it also gives
    // the title bar the document's icon and its Command-click path menu.
    // "[*]" is where Qt shows the edited mark (a dot in the close button on the Mac).
    const QString path = m_document->path();
    if (path.isEmpty()) {
        setWindowFilePath(QString());
        setWindowTitle(tr("Untitled") + "[*]");
    } else {
        setWindowTitle(QString());
        setWindowFilePath(path);
    }
}

void DocumentWindow::showError(const QString &message, const QString &detail)
{
    // A window-modal message box: a sheet on the Mac, a dialog over the window elsewhere.
    QMessageBox box(QMessageBox::Warning, tr("TX"), message, QMessageBox::Ok, this);
    box.setInformativeText(detail);
    box.setWindowModality(Qt::WindowModal);
    box.exec();
}

bool DocumentWindow::save()
{
    // A document that has never been saved has no file yet: Save asks where to put it.
    if (m_document->path().isEmpty())
        return saveAs();
    QString error;
    if (!m_document->save(&error)) {
        showError(tr("The document could not be saved."), error);
        return false;
    }
    RecentFiles::note(m_document->path());
    return true;
}

bool DocumentWindow::saveAs()
{
    QString start = m_document->path();
    if (start.isEmpty())
        start = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/" + tr("Untitled") + ".tx";
    QString path = QFileDialog::getSaveFileName(this, tr("Save As"), start, tr("TX documents (*.tx)"));
    if (path.isEmpty())
        return false;                                    // Cancel
    if (!path.endsWith(".tx", Qt::CaseInsensitive))     // Linux's dialog doesn't add it
        path += ".tx";
    QString error;
    if (!m_document->saveAs(path, &error)) {
        showError(tr("The document could not be saved."), error);
        return false;
    }
    RecentFiles::note(m_document->path());
    return true;
}

void DocumentWindow::revertToSaved()
{
    if (m_document->path().isEmpty() || !m_document->isModified())
        return;
    QMessageBox box(QMessageBox::Warning, tr("TX"),
                    tr("Do you want to revert to the version of “%1” saved on disk?")
                        .arg(QFileInfo(m_document->path()).fileName()),
                    QMessageBox::NoButton, this);
    box.setInformativeText(tr("Your changes since then will be lost; you can’t undo this."));
    QAbstractButton *revert = box.addButton(tr("Revert"), QMessageBox::DestructiveRole);
    box.addButton(QMessageBox::Cancel);
    box.setWindowModality(Qt::WindowModal);
    box.exec();
    if (box.clickedButton() != revert)
        return;
    QString error;
    if (!m_document->revert(&error))
        showError(tr("The document could not be read."), error);
}

// Document > Document Settings…: a window-modal dialog (a sheet on the Mac). open()
// returns at once, as beginSheet: does in Cocoa; `finished` reports the answer.
void DocumentWindow::showDocumentSettings()
{
    auto *dialog = new DocumentSettingsDialog(m_document->file().settings, m_document->file().text, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);     // freed when closed (like autorelease)
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        TXFile changed = m_document->file();
        changed.settings = dialog->settings();
        if (changed.settings == m_document->file().settings)
            return;                                 // OK without a change: nothing to undo
        m_document->change(tr("Change Document Settings"), changed);
        changed.settings.save();                    // the starting point for new documents
    });
    dialog->open();
}

// Document > Headers and Footers…: window-modal, applied on OK as one Undo step.
void DocumentWindow::showHeadersAndFooters()
{
    const DocumentSettings &settings = m_document->file().settings;
    auto *dialog = new HeadersFootersDialog(settings.headers, settings.fontName, settings.fontSize, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        TXFile changed = m_document->file();
        changed.settings.headers = dialog->headers();
        if (!(changed == m_document->file()))
            m_document->change(tr("Headers and Footers"), changed);
    });
    dialog->open();
}

// The heading level of the paragraph at the insertion point; nothing for body text.
std::optional<int> DocumentWindow::currentLevel() const
{
    const TXFile &file = m_document->file();
    const int p = m_canvas->caretParagraph();
    if (p < file.paragraphs.size() && file.paragraphs[p] && file.paragraphs[p]->heading)
        return file.paragraphs[p]->heading;
    return std::nullopt;
}

// Format > Style > Edit Style…: the style of the paragraph at the insertion point,
// for the whole document. Body Text's style is Document Settings.
void DocumentWindow::editStyle()
{
    const std::optional<int> level = currentLevel();
    if (!level) {
        showDocumentSettings();
        return;
    }
    const DocumentSettings &settings = m_document->file().settings;
    auto *dialog = new HeadingStyleDialog(settings.headings, *level, settings.fontName, settings.fontSize,
                                         settings.lineSpacing, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    const int l = *level;
    connect(dialog, &QDialog::accepted, this, [this, dialog, l] {
        TXFile changed = m_document->file();
        changed.settings.headings = dialog->headings();
        if (!(changed == m_document->file()))
            m_document->change(tr("Edit %1 Style").arg(HeadingStyle::names().value(l - 1)), changed);
    });
    dialog->open();
}

// Format > Style > Use This Look for the Style: the paragraph's own font, size,
// alignment and space above become its style's, for every paragraph of that style,
// and the paragraph goes back to the style.
void DocumentWindow::useLookForStyle()
{
    const std::optional<int> level = currentLevel();
    const int p = m_canvas->caretParagraph();
    TXFile changed = m_document->file();
    if (!level || p >= changed.paragraphs.size() || !changed.paragraphs[p]) {
        QApplication::beep();
        return;
    }
    changed.settings.headings = HeadingStyle::complete(changed.settings.headings);
    ParagraphOverrides &own = *changed.paragraphs[p];
    HeadingStyle &style = changed.settings.headings[*level - 1];
    CharacterOverrides font = style.font.value_or(CharacterOverrides());
    if (own.fontName) {
        // The paragraph's typeface, made bold as a heading is.
        font.fontName = *own.fontName;
        font.bold.reset();
        font.italic.reset();
    }
    if (own.fontSize)
        font.fontSize = *own.fontSize;
    style.font = font.isEmpty() ? CharStyle() : CharStyle(font);
    if (own.alignment)
        style.alignment = *own.alignment;
    if (own.paragraphSpacing)
        style.spaceAbove = *own.paragraphSpacing;
    own.fontName.reset();
    own.fontSize.reset();
    own.alignment.reset();
    own.paragraphSpacing.reset();
    if (own.isEmpty())
        changed.paragraphs[p].reset();
    if (!(changed == m_document->file()))
        m_document->change(tr("Use This Look for the Style"), changed);
}

// A paragraph's own settings, in a dialog beside its button. Changes show at once; the
// whole visit to the dialog is one step for Undo (as a run of typing is).
void DocumentWindow::showParagraphSettings(int paragraph)
{
    const TXFile &file = m_document->file();
    const QStringList paragraphs = file.text.split('\n');
    if (paragraph < 0 || paragraph >= paragraphs.size())
        return;
    const ParagraphStyle current = paragraph < file.paragraphs.size() ? file.paragraphs[paragraph] : std::nullopt;
    if (current && current->included) {
        QApplication::beep();          // a book's chapter: change it in its own file
        return;
    }
    auto *dialog = new ParagraphSettingsDialog(file.settings, current, paragraphs[paragraph],
                                               m_canvas->measureOf(paragraph), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    m_document->endTyping();           // a fresh Undo step starts here
    connect(dialog, &ParagraphSettingsDialog::changed, this, [this, paragraph](const ParagraphStyle &style) {
        TXFile changed = m_document->file();
        while (changed.paragraphs.size() <= paragraph)
            changed.paragraphs.append(std::nullopt);
        if (changed.paragraphs[paragraph] == style)
            return;
        changed.paragraphs[paragraph] = style;
        // Trailing paragraphs with no settings aren't kept (as the file has them).
        while (!changed.paragraphs.isEmpty() && !changed.paragraphs.last())
            changed.paragraphs.removeLast();
        m_document->change(tr("Paragraph Settings"), changed, true);
    });
    connect(dialog, &QDialog::finished, m_document, &Document::endTyping);

    placeBeside(dialog, m_canvas->paragraphButtonRect(paragraph));
    dialog->open();
}

// Format > Character Settings…: for the selected characters, or what is typed next,
// in a dialog beside the insertion point. Changes show at once; one step for Undo.
void DocumentWindow::showCharacterSettings()
{
    PageCanvas *canvas = m_canvas;
    const QString title = canvas->hasSelection() ? tr("Selected Characters") : tr("Text Typed Next");
    auto *dialog = new CharacterSettingsDialog(title, tr("paragraph"),
                                               [canvas] { return canvas->characterInfo(); }, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    canvas->beginCharacterSettings();
    connect(dialog, &CharacterSettingsDialog::fontChanged, canvas, &PageCanvas::setCharacterFont);
    connect(dialog, &CharacterSettingsDialog::styleChanged, canvas, &PageCanvas::setCharacterStyle);
    connect(dialog, &CharacterSettingsDialog::decorationsChanged, canvas, &PageCanvas::setCharacterDecorations);
    connect(dialog, &CharacterSettingsDialog::removeRequested, canvas, &PageCanvas::removeCharacterSettings);
    connect(dialog, &CharacterSettingsDialog::kerningChanged, canvas, &PageCanvas::setCharacterKerning);
    // TX's kerning percentage is an advanced setting: shown when advanced settings are
    // on, or when the characters already have one (so it can be seen and taken off).
    dialog->setKerningShown(Application::showsAdvancedSettings() || canvas->characterInfo().kerning >= 0);
    connect(dialog, &QDialog::finished, canvas, [canvas](int result) {
        canvas->endCharacterSettings(result == QDialog::Accepted);
    });
    placeBeside(dialog, canvas->caretRectInCanvas());
    dialog->open();
}

// One page's own margins, columns and header (page 0 = the first), from its button.
// Changes show at once; the visit is one step for Undo.
void DocumentWindow::showPageSettings(int page)
{
    const int number = page + 1;                // pages count from 1 in the file
    auto *dialog = new PageSettingsDialog(m_document->file().settings, number, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    m_document->endTyping();
    // Each change: a copy of the settings with this page's entry replaced.
    auto changeSettings = [this](const std::function<void(DocumentSettings &)> &change) {
        TXFile changed = m_document->file();
        change(changed.settings);
        if (!(changed == m_document->file()))
            m_document->change(tr("Page Settings"), changed, true);
    };
    connect(dialog, &PageSettingsDialog::marginsChanged, this, [=](const std::optional<Margins> &margins) {
        changeSettings([&](DocumentSettings &s) {
            // C++20 idiom: erase_if removes every element the lambda says yes to.
            erase_if(s.pageMargins, [&](const PageMargins &m) { return m.page == number; });
            if (margins) {
                s.pageMargins.append({number, *margins});
                std::sort(s.pageMargins.begin(), s.pageMargins.end(),
                          [](const PageMargins &a, const PageMargins &b) { return a.page < b.page; });
            }
        });
    });
    connect(dialog, &PageSettingsDialog::columnsChanged, this, [=](const std::optional<Columns> &columns) {
        changeSettings([&](DocumentSettings &s) {
            erase_if(s.pageColumns, [&](const PageColumns &c) { return c.page == number; });
            if (columns) {
                s.pageColumns.append({number, *columns});
                std::sort(s.pageColumns.begin(), s.pageColumns.end(),
                          [](const PageColumns &a, const PageColumns &b) { return a.page < b.page; });
            }
        });
    });
    connect(dialog, &PageSettingsDialog::plainChanged, this, [=](bool plain) {
        changeSettings([&](DocumentSettings &s) {
            s.plainPages.removeAll(number);
            if (plain) {
                s.plainPages.append(number);
                std::sort(s.plainPages.begin(), s.plainPages.end());
            }
        });
    });
    connect(dialog, &QDialog::finished, m_document, &Document::endTyping);
    placeBeside(dialog, m_canvas->pageButtonRect(page));
    dialog->open();
}

// Put a dialog beside a place on the page (a paragraph's button, the insertion point):
// to its left if there is room, else to its right, and on the screen.
void DocumentWindow::placeBeside(QDialog *dialog, const QRect &place)
{
    dialog->adjustSize();
    if (place.isEmpty() || !m_canvas->visibleRegion().boundingRect().intersects(place))
        return;                        // not in view: the system centers it on the window
    const QPoint middle = m_canvas->mapToGlobal(place.center());
    QPoint at(m_canvas->mapToGlobal(place.topLeft()).x() - dialog->width() - 12, middle.y() - dialog->height() / 2);
    if (at.x() < 0)
        at.setX(m_canvas->mapToGlobal(place.topRight()).x() + 12);
    if (QScreen *screen = this->screen()) {
        const QRect area = screen->availableGeometry();
        at.setX(std::clamp(at.x(), area.left(), std::max(area.left(), area.right() - dialog->width())));
        at.setY(std::clamp(at.y(), area.top(), std::max(area.top(), area.bottom() - dialog->height())));
    }
    dialog->move(at);
}

void DocumentWindow::insertParagraphs(const QStringList &paragraphs, const QString &title)
{
    m_canvas->insertParagraphs(paragraphs, title);
}

bool DocumentWindow::closeDocument()
{
    // Unsaved changes: ask, as Mac, Linux and Windows programs usually do.
    if (!m_document->isModified())
        return true;
    const QString name = m_document->path().isEmpty() ? tr("Untitled")
                                                      : QFileInfo(m_document->path()).fileName();
    QMessageBox box(QMessageBox::Warning, tr("TX"),
                    tr("Do you want to save the changes you made to “%1”?").arg(name),
                    QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    box.setInformativeText(tr("Your changes will be lost if you don’t save them."));
    box.setDefaultButton(QMessageBox::Save);
    box.setWindowModality(Qt::WindowModal);
    switch (box.exec()) {
    case QMessageBox::Save:    return save();      // Save As… for an untitled document
    case QMessageBox::Discard: return true;
    default:                   return false;
    }
}

void DocumentWindow::closeEvent(QCloseEvent *event)
{
    if (!closeDocument()) {
        event->ignore();         // the window stays open
        return;
    }
    // The last document closing: the start window takes its place (shown before this
    // one goes, so that Linux and Windows don't see "no windows left" and quit).
    Application *app = Application::instance();
    if (!app->isQuitting() && !app->hasDocumentWindow(this))
        StartWindow::showWindow(isMaximized() ? QRect() : geometry());   // filling the screen, if this did
    event->accept();
}

void DocumentWindow::fitPage()       { setViewSize(int(PageCanvas::ViewSize::FitPage)); }
void DocumentWindow::fitWidth()      { setViewSize(int(PageCanvas::ViewSize::FitWidth)); }
void DocumentWindow::actualSize()    { setViewSize(int(PageCanvas::ViewSize::ActualSize)); }

void DocumentWindow::chooseMagnification()
{
    if (!m_zoomPopup) {
        m_zoomPopup = new MagnificationPopup(PageCanvas::kLeastMagnification, PageCanvas::kMostMagnification, this);
        connect(m_zoomPopup, &MagnificationPopup::magnificationChosen, this, &DocumentWindow::zoomTo);
        connect(m_zoomPopup, &MagnificationPopup::nextViewSizeRequested, this, &DocumentWindow::toggleFit);
    }
    m_zoomPopup->showMagnification(m_canvas->currentMagnification());
    // At the top of the pages, in the middle, a little below the toolbar.
    QWidget *view = m_scroll->viewport();
    m_zoomPopup->popUpAt(view->mapToGlobal(QPoint(view->width() / 2, 8)));
}

void DocumentWindow::toggleFit()
{
    // F3: Fit Page, Fit Width, Actual Size, and round again. (The chosen magnification
    // is ⌘3's; from it, F3 goes to Fit Page.)
    const int next = (int(m_canvas->viewSize()) + 1) % 3;
    setViewSize(next);
}

void DocumentWindow::setViewSize(int size)
{
    keepingPlace([&] {
        m_canvas->setViewSize(PageCanvas::ViewSize(size));
        QSettings().setValue("viewSize", size);    // remembered for the next window
    });
}

void DocumentWindow::keepingPlace(const std::function<void()> &change)
{
    // Switching puts the insertion point in the middle of the window (or as near as the
    // first and last pages let it come), rather than going back to the first page.
    // Through a run of steps (dragging the slider, pressing F3 again), each goes back
    // to the spot the run began at, until the user scrolls (see the scroll bars'
    // signals in the constructor).
    if (!m_haveZoomSpot) {
        m_zoomSpot = m_canvas->pagePoint(QRectF(m_canvas->caretRectInCanvas()).center());
        m_haveZoomSpot = true;
    }
    m_movingToSpot = true;
    change();
    // Qt idiom: the scroll area takes the canvas's new size when it handles a "layout
    // request" event, which normally waits in the event queue; handled now, the scroll
    // bars have their new ranges before they are set.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    moveToZoomSpot();
    m_movingToSpot = false;
    // And once more after anything else the change set going (a repaint, a resize).
    QTimer::singleShot(0, this, [this] {
        m_movingToSpot = true;
        moveToZoomSpot();
        m_movingToSpot = false;
    });
}

void DocumentWindow::moveToZoomSpot()
{
    const QPointF spot = m_canvas->pointAt(m_zoomSpot);
    m_scroll->verticalScrollBar()->setValue(int(std::lround(spot.y() - m_scroll->viewport()->height() / 2.0)));
    m_scroll->horizontalScrollBar()->setValue(int(std::lround(spot.x() - m_scroll->viewport()->width() / 2.0)));
}
void DocumentWindow::toggleMarginGuides() { m_canvas->setShowMarginGuides(!m_canvas->showMarginGuides()); }

QString DocumentWindow::documentName() const
{
    const QString path = m_document->path();
    return path.isEmpty() ? tr("Untitled") : QFileInfo(path).completeBaseName();
}

QString DocumentWindow::exportPath(const QString &title, const QString &suffix, const QString &filter)
{
    const QString path = m_document->path();
    const QString folder = path.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                                          : QFileInfo(path).absolutePath();
    QString chosen = QFileDialog::getSaveFileName(this, title, folder + "/" + documentName() + "." + suffix, filter);
    if (!chosen.isEmpty() && !chosen.endsWith("." + suffix, Qt::CaseInsensitive))
        chosen += "." + suffix;                 // Linux's dialog doesn't add it
    return chosen;
}

// File > Export as PDF…: the pages as they will print, with their fonts embedded,
// then shown in the system's PDF viewer (Preview on the Mac), as the Swift TX does.
void DocumentWindow::exportAsPdf()
{
    const QString path = exportPath(tr("Export as PDF"), "pdf", tr("PDF documents (*.pdf)"));
    if (path.isEmpty())
        return;
    if (!m_canvas->writePdf(path, documentName()) || !QFileInfo::exists(path)) {
        showError(tr("The PDF could not be written."), path);
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void DocumentWindow::print()
{
    m_canvas->print(documentName());
}

bool DocumentWindow::isBook() const
{
    return Book::isBookFile(m_document->path());
}

// A chapter file of a book: its chapters numbered from where it stands in the book
// (B, listed after A, is chapter 2). Looked at when the file is opened or saved.
void DocumentWindow::numberAsInBook()
{
    const QString path = m_document->path();
    m_canvas->setBookNumbering(path.isEmpty() || isBook() ? 0 : Book::chaptersBefore(path).value_or(0), QString());
}

// Edit > Include Chapter File… (in a book's file, book.tx): choose TX documents in the
// book's folder; their names go in as lines of the list at the insertion point.
void DocumentWindow::includeChapterFile()
{
    const QString bookPath = m_document->path();
    if (!isBook()) {
        QMessageBox::information(this, tr("Include Chapter File"),
                                 tr("Chapter files are included in a book\u2019s file: a TX document named "
                                    "\u201Cbook\u201D in the book\u2019s folder, listing its files one per line."));
        return;
    }
    const QStringList files = QFileDialog::getOpenFileNames(
        this, tr("Choose the files to include in the book, from the book\u2019s folder"),
        QFileInfo(bookPath).absolutePath(), tr("TX documents (*.tx)"));
    QStringList names;
    for (const QString &f : files) {
        if (QFileInfo(f).canonicalFilePath() != QFileInfo(bookPath).canonicalFilePath())
            names.append(Book::pathFor(f, bookPath));
    }
    if (names.isEmpty())
        return;
    m_canvas->insertLines(names, tr("Include Chapter File"));
}

// A book's file (book.tx): its files read and set as one text with the book file's
// settings, as the Chicago Manual of Style lays a book out (Book::bookSettings).
// Nothing, after a message, if this isn't a book's file or a line names no file.
// `title` names the command, for the messages.
std::optional<TXFile> DocumentWindow::assembledBook(const QString &title)
{
    const QString bookPath = m_document->path();
    if (!isBook()) {
        QMessageBox::information(this, title,
                                 tr("%1 works in a book\u2019s file: a TX document named "
                                    "\u201Cbook\u201D in the book\u2019s folder, listing its files one per line.").arg(title));
        return std::nullopt;
    }
    const QString folder = QFileInfo(bookPath).absolutePath();
    const QString bookCanonical = QFileInfo(bookPath).canonicalFilePath();
    const Book::Assembled book = Book::assemble(
        m_document->file().text, m_document->file().settings,
        [&](const QString &line) -> std::optional<Book::Chapter> {
            const std::optional<QString> name = Book::fileName(line, folder);
            const QString path = name ? QDir(folder).filePath(*name) : QString();
            if (!name || QFileInfo(path).canonicalFilePath() == bookCanonical)
                return std::nullopt;
            return Book::load(path);
        });
    if (!book.missing.isEmpty()) {
        QMessageBox box(QMessageBox::Warning, title,
                        tr("Some lines of the book name no file in its folder"), QMessageBox::Ok, this);
        box.setInformativeText(book.missing.join('\n') + "\n\n" + tr("Correct them (or remove them), then export again."));
        box.exec();
        return std::nullopt;
    }
    TXFile file = book.file;
    bool hasMainMatter = false;
    for (const ParagraphStyle &o : file.paragraphs)
        hasMainMatter = hasMainMatter || (o && o->mainMatter == true);
    file.settings = Book::bookSettings(file.settings, hasMainMatter);
    return file;
}

// File > Export Book as PDF… (in book.tx): the whole book, laid out as above: left and
// right pages with mirrored margins; front matter numbered in roman numerals and the main
// matter in arabic from 1; the contents, each chapter and the index opening on a right
// page (unless Document Settings says otherwise), with a blank left page before them
// if need be.
void DocumentWindow::exportBookAsPdf()
{
    const std::optional<TXFile> file = assembledBook(tr("Export Book as PDF"));
    if (!file)
        return;
    const QString folder = QFileInfo(m_document->path()).absolutePath();
    QString path = QFileDialog::getSaveFileName(this, tr("Export Book as PDF"),
                                                QDir(folder).filePath(QDir(folder).dirName() + ".pdf"),
                                                tr("PDF documents (*.pdf)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(".pdf", Qt::CaseInsensitive))
        path += ".pdf";
    PageCanvas pages;                          // never shown: only laid out and drawn
    pages.setBookNumbering(0, tr("Contents"));
    pages.layOut(*file);
    if (!pages.writePdf(path, QDir(folder).dirName()) || !QFileInfo::exists(path)) {
        showError(tr("The PDF could not be written."), path);
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

// File > Export as LaTeX… and Export Book as LaTeX…: a .tex file for LuaLaTeX or
// XeLaTeX (LaTeXExport), then opened in the app the system opens .tex files with (a TeX
// editor such as TeXShop, if one is installed), as Export as PDF opens the PDF.
void DocumentWindow::exportAsLaTeX()
{
    const QString path = exportPath(tr("Export as LaTeX"), "tex", tr("LaTeX documents (*.tex)"));
    if (path.isEmpty())
        return;
    LaTeXExport::Options options;
    options.title = documentName();
    writeLaTeX(path, LaTeXExport::write(m_document->file(), options));
}

void DocumentWindow::exportBookAsLaTeX()
{
    const std::optional<TXFile> file = assembledBook(tr("Export Book as LaTeX"));
    if (!file)
        return;
    const QString folder = QFileInfo(m_document->path()).absolutePath();
    QString path = QFileDialog::getSaveFileName(this, tr("Export Book as LaTeX"),
                                                QDir(folder).filePath(QDir(folder).dirName() + ".tex"),
                                                tr("LaTeX documents (*.tex)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(".tex", Qt::CaseInsensitive))
        path += ".tex";
    LaTeXExport::Options options;
    options.book = true;
    options.title = QDir(folder).dirName();
    writeLaTeX(path, LaTeXExport::write(*file, options));
}

void DocumentWindow::writeLaTeX(const QString &path, const QString &tex)
{
    QSaveFile out(path);                 // written in full before it replaces the old file
    if (!out.open(QIODevice::WriteOnly) || out.write(tex.toUtf8()) < 0 || !out.commit()) {
        showError(tr("The LaTeX file could not be written."), path);
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}
