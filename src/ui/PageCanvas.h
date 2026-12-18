// The gray work area with the pages on it (PageCanvasView in the Swift TX): the
// document's pages, one below the other, with their text, the insertion point and
// the selection. Typing, clicking and the arrow keys edit the text right on the page.
//
// The drawing is in PageCanvas.cpp and the editing in PageCanvasEditing.cpp: C++ lets
// one class's methods be written in several files, as an Objective-C category does.

#pragma once

#include "layout/Typesetter.h"
#include "model/Find.h"
#include "model/TeXCommands.h"
#include "ui/CharacterSettingsDialog.h"

#include <QTimer>
#include <QElapsedTimer>
#include <QPageLayout>
#include <QWidget>

class Document;

class QMenu;
class QPagedPaintDevice;

class PageCanvas : public QWidget
{
    Q_OBJECT

public:
    // C++11 idiom: an `enum class` keeps its names inside it (ViewSize::FitPage), and
    // won't silently turn into an int, unlike a C enum.
    // Magnified: a chosen percentage of Actual Size (View > Magnification…).
    enum class ViewSize { FitPage, FitWidth, ActualSize, Magnified };

    explicit PageCanvas(QWidget *parent = nullptr);

    ViewSize viewSize() const { return m_viewSize; }
    void setViewSize(ViewSize size);
    // The magnification for ViewSize::Magnified, as a multiple of Actual Size (2 is
    // 200%); and how magnified the pages are now, at any view size.
    static constexpr double kLeastMagnification = 0.1, kMostMagnification = 16;
    double magnification() const { return m_magnification; }
    void setMagnification(double times);
    double currentMagnification() const;

    // A place on the pages that doesn't depend on the view size: which page, and how
    // far down it (0 to 1). From and to a y in the canvas.
    std::pair<int, double> pageOffset(double y) const;
    double yAt(std::pair<int, double> place) const;
    // The same across and down: which page, and how far across and down it as fractions
    // of its width and height (outside 0 to 1 in the margins around it). From and to a
    // point in the canvas.
    struct PagePoint {
        int page = 0;
        double across = 0.5, down = 0;
    };
    PagePoint pagePoint(QPointF at) const;
    QPointF pointAt(const PagePoint &place) const;

    bool showMarginGuides() const { return m_showMarginGuides; }
    // Whether the guides, the paragraph and page buttons and the overfull marks are on
    // the page: only with the invisibles (F1). With F1 off the page looks exactly as
    // it prints; only the selection and the insertion point show.
    bool guidesShown() const { return m_showMarginGuides && m_showInvisibles; }
    // View > Show Invisibles (F1), in PageCanvasInvisibles.cpp.
    bool showInvisibles() const { return m_showInvisibles; }
    void setShowInvisibles(bool show);
    void setShowMarginGuides(bool show);
    // View > Hide Overfull Marks (F4): the red bar beside a line too wide for its room.
    bool showOverfullMarks() const { return m_showOverfull; }
    void setShowOverfullMarks(bool show);

    // The document shown and edited. The canvas lays it out again each time it changes.
    void setDocument(Document *document);

    // Edit menu: Cut, Copy, Paste, Paste and Match Style, Select All; F11 and F12's
    // sample text, at the insertion point.
    void cut();
    void copy();
    void paste();
    void pasteAndMatchStyle();
    void selectAll();
    void insertParagraphs(const QStringList &paragraphs, const QString &title);
    // Edit > Find (PageCanvasFind.cpp): the canvas the Find panel works on (the one
    // that last had the keyboard), finding and replacing.
    static PageCanvas *current();
    bool findNext(const QString &target, bool backwards, bool ignoreCase);
    bool replaceSelection(const QString &target, const QString &replacement, bool ignoreCase);
    int replaceAll(const QString &target, const QString &replacement, bool ignoreCase);
    QString selectedPlainText() const;
    // Edit > Insert Footnote… and Insert Marginal Note…: the dialog, then the mark.
    void insertNote(bool margin);
    // Lay out a text and settings (the document's, or a whole book's for Export Book
    // as PDF, on a canvas never shown).
    void layOut(const TXFile &file);
    // A book's chapter numbers and contents title (see Typesetter::setChaptersBefore):
    // set, and the pages laid out again.
    void setBookNumbering(int chaptersBefore, const QString &contentsTitle);
    // File > Export as PDF (false if there was nothing to write) and Print
    // (PageCanvasPrint.cpp). `title` is the document's name.
    bool writePdf(const QString &path, const QString &title);
    void print(const QString &title);
    // Edit and Format menus' smaller commands (PageCanvasCommands.cpp).
    void insertPageBreak(PageBreak kind);
    void insertVerticalFill();
    void insertSpecial(char16_t character, const QString &title);   // a fill or a line break
    void insertVerticalSpace();
    void insertHorizontalSpace();
    void toggleMainMatter();
    void togglePlainPage();             // Edit > No Header or Footer on This Page
    bool isPlainPageHere() const;
    void shiftCharacters(int raise, int kern);       // Format > Position, a twentieth of an em
    void resetPosition();
    void insertLogo(const QString &logo);            // "TeX", "LaTeX" or "TX"
    // The logo's letters, measured for the type at the insertion point; empty if there
    // is no type there yet. (The footnote dialog's logo buttons use them too.)
    QList<LogoLetter> logoLetters(const QString &logo);
    void insertLines(const QStringList &lines, const QString &title);
    void setAlignment(Alignment alignment, const QString &title);   // Format > Alignment
    // Edit > Insert Table of Contents, Insert Index, and Insert Index Entry….
    void insertContents(bool index);
    void insertIndexEntry();
    // Format > Style.
    void setHeading(int level);
    void toggleUnnumbered();
    void toggleDropCap();                            // Format > Drop Cap
    // Format > Hyphenation…: the word at the insertion point (or at `position`) in the
    // Hyphenation dialog; on Save every document is broken into lines again.
    void showHyphenation(int position = -1);
    // Format > Font.
    void makeRoman();
    void toggleBold();
    void toggleItalic();
    void toggleUnderline();
    void toggleStrikethrough();
    void toggleCaps(Caps caps);
    void changeSize(Scaled by);                      // Bigger and Smaller: a point at a time
    void removeCharacterSettings();

    // Math mode (PageCanvasMath.cpp): TeX's $. In a paragraph with text, $ starts a
    // formula in the line (TeX's $...$); in an empty paragraph, a displayed formula
    // (TeX's $$...$$). $ again (or Escape, or Return) leaves it. Beside the formula
    // just before or after the insertion point, $ goes back into that formula.
    enum class MathAction { Symbol, BigOperator, BigOperatorLimits, Radical, RootWithDegree, Fraction, Superscript,
                            Subscript, Matrix, BracketMatrix, AugmentedMatrix };
    bool inMathMode() const { return m_math.has_value(); }
    bool mathIsDisplay() const;
    void toggleMathMode();
    // The symbol palette's buttons: a symbol or a structure at the insertion point.
    void mathCommand(MathAction action, const MathSymbol &symbol = {});

    // Character Settings: what the first selected character (or the typing) is, and
    // the changes the dialog asks for. Between begin and end, every change is one step
    // for Undo; end(false) puts the characters back as they were (Cancel).
    CharacterInfo characterInfo() const;
    void beginCharacterSettings();
    void endCharacterSettings(bool keep);
    void setCharacterFont(const std::optional<QString> &name, std::optional<Scaled> size);
    void setCharacterStyle(bool bold, bool italic);
    void setCharacterDecorations(Caps caps, bool underline, bool strikethrough);
    void setCharacterKerning(int percent);           // -1: the font's own kerning
    QRect caretRectInCanvas() const { return caretRect().toAlignedRect(); }
    bool hasSelection() const { return m_caret != m_anchor; }

    // Paragraph Settings: the paragraph the insertion point is in, its round button in
    // the left margin (in canvas pixels; empty if it isn't laid out), and the width of
    // its column.
    int caretParagraph() const;
    QRect paragraphButtonRect(int paragraph) const;
    QRect pageButtonRect(int page) const;
    Scaled measureOf(int paragraph) const;

signals:
    // A paragraph's button was clicked: the window opens its settings.
    void paragraphButtonClicked(int paragraph);
    // A page's "Page N" button (page 0 = the first): the window opens its settings.
    void pageButtonClicked(int page);
    // A brace (with the invisibles shown) selected its characters: open their settings.
    void characterSettingsRequested();
    // Math mode began or ended (the window's red light and the symbol palette follow it).
    void mathModeChanged(bool on, bool display);
    // How magnified the pages are changed: a new view size or magnification, or, at
    // Fit Page and Fit Width, a new window size (the toolbar's slider follows it).
    void magnificationChanged();
    // The fonts the document names that this computer lacks, and their stand-ins
    // ("Optima-Regular → TeX Gyre Heros"), changed: the window's note follows them.
    void substitutionsChanged(const QStringList &substitutions);

public:

    // Edit > Insert Lorem Ipsum (F12) and Insert Gettysburg Address (F11): real text
    // to try the spacing and hyphenation on.
    static QStringList loremIpsum();
    static QStringList gettysburgAddress();

protected:
    void paintEvent(QPaintEvent *event) override;    // drawRect: in Cocoa
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;   // keyDown: in Cocoa
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;     // mouseUp: in Cocoa
    void focusInEvent(QFocusEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    // Text from the input method: accented letters (Option-E, then E on the Mac),
    // and the characters of languages typed through one.
    void inputMethodEvent(QInputMethodEvent *event) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;
    bool focusNextPrevChild(bool next) override { Q_UNUSED(next); return false; }   // Tab is for the text

private:
    QSize visibleSize() const;
    double scale() const;                            // screen pixels per big point
    QRectF pageRect(int page) const;                 // where page n is (0 = the first), in widget pixels
    void updateMinimumSize();
    // The text (`onlyPage`: that page alone, at the painter's origin, for printing).
    void drawText(QPainter &p, double k, const QRect &visible, int onlyPage = -1);
    void drawSelection(QPainter &p, double k);
    void drawOverfullMarks(QPainter &p, double k);
    // Check Spelling While Typing: a red wavy line under each misspelled word in view
    // (on the screen only), but not the word being typed (PageCanvasSpelling.cpp).
    void drawSpelling(QPainter &p, double k, const QRect &visible);
    // The misspelled word at `position` (its characters [from, to)), if there is one.
    std::optional<std::pair<int, int>> misspelledWordAt(int position) const;
    // Right-click on a misspelled word: its guesses, Learn Spelling, Ignore Spelling.
    void addSpellingItems(QMenu &menu, int position);
public:
    // Edit > Check Spelling While Typing: on or off, in every window.
    static void setChecksSpelling(bool on);
private:
    void drawCaret(QPainter &p, double k);
    void drawParagraphButtons(QPainter &p);
    // While text is selected (with the guides): a small red circle in the right margin,
    // level with the selection's last line, that opens Character Settings.
    QRectF characterButtonRect() const;
    void drawCharacterButton(QPainter &p);

    // Dragging the margin guides (PageCanvasMargins.cpp). A guide is grabbed by a side
    // (one margin) or a corner (two); it changes that page's margins, or with Shift the
    // document's, on every page.
    enum class Edge { Left, Right, Top, Bottom };
    QRectF textAreaRect(int page) const;             // the margins' rectangle, in widget pixels
    QList<Edge> edgesAt(const QPointF &point, int *page) const;
    bool startMarginDrag(const QPointF &point, bool everyPage);
    void dragMargins(const QPointF &point, bool fine);
    void endMarginDrag();
    // The pointer moved with no button down: its shape, what it is over (drawn
    // stronger) and a label saying what a click or drag there does.
    void updatePointer(const QPointF &point);
    void leaveEvent(QEvent *event) override;
    void drawLabel(QPainter &p, const QString &text, const QPointF &point);
    // Footnotes and marginal notes: the one at a point (its mark's place in the text;
    // -1 for none; with `aboveBaseline`, only on its letters), and changing or removing it.
    int noteAt(const QPointF &point, bool aboveBaseline = false) const;
    void editNote(int character);
    // The invisibles: drawn, clicked, and an index entry changed.
    void drawInvisibles(QPainter &p, double k);
    bool invisiblesClick(const QPointF &point);
    void editIndexEntry(int character);
    QPointF screenPoint(int position) const;        // a text position's x and baseline, in widget pixels
    struct BraceHit {
        QRectF rect;
        int from, to;                               // the characters it encloses
    };
    struct IndexHit {
        QRectF rect;
        int character;
    };
    QList<BraceHit> m_braceHits;
    QList<IndexHit> m_indexHits;
    QList<IndexHit> m_hyphenHits;                   // with the invisibles: the places a word may break
    QList<IndexHit> m_spaceHits;                    // ... vertical spaces (`character`: their paragraph's start)
    // With the invisibles: the ends of each vertical space (\vbox) and the brackets of
    // each horizontal space (\hbox), which can be dragged to change its size.
    struct EndHit {
        QRectF rect;
        int index;                                  // the vertical space's paragraph, or the box's character
        bool far;                                   // the top end, or the right bracket
    };
    QList<EndHit> m_vboxEnds, m_hboxEnds;
    // A space being dragged: which, by which end, its size when the drag began, and
    // where the pointer was then.
    struct SpaceDrag {
        bool vertical;
        int index;
        bool far;
        Scaled size;
        QPointF from;
    };
    std::optional<SpaceDrag> m_spaceDrag;
    bool startSpaceDrag(const QPointF &point);
    void dragSpace(const QPointF &point, bool fine);
    bool endSpaceDrag();
    // What the pointer is over, for drawing it stronger, and the label beside it.
    std::pair<int, int> m_hoveredBrace{-1, -1};     // the run of characters whose brace it is over
    int m_hoveredPage = -1;                         // the page whose button it is over
    QRectF m_hoveredHyphen;                         // the hyphen (at a line's end, or a mark) it is over
    QString m_hoverLabel;
    QPointF m_hoverPoint;
    bool m_showInvisibles = false;
    // Find: the last match it showed in a note, while its mark stays selected.
    std::optional<Find::Match> m_noteMatch;
    std::optional<Find::Match> currentNoteMatch() const;
    void drawNoteMatch(QPainter &p, double k);
    void becomeCurrent();
    QPageLayout pageLayout() const;
    void paintPages(QPagedPaintDevice &device, int resolution, int from, int to);
    void paragraphCommand(const QString &title, const std::function<void(ParagraphOverrides &)> &change);
    bool askLength(const QString &title, const QString &message, const QString &label, bool offerUnderline,
                   Scaled &length, bool &underline);       // the pointer's shape over a guide
    void drawDragLabel(QPainter &p);

    // Math mode (PageCanvasMath.cpp).
    struct MathEditing {
        int character = 0;                      // the formula's character in the text
        MathPlace place;                        // the insertion point in the formula
        QString command;                        // a TeX name being typed: "\alph"
    };
    std::optional<MathEditing> m_math;
    int m_mathVisits = 0;                        // counts entries into math mode, for leaveLater
    bool mathKeyPress(QKeyEvent *event);         // false: not for math mode (a menu's key)
    void mathTyped(const QString &text);
    void finishMathCommand();
    void mathEdit(const QString &title, const std::function<bool(MathEditor &)> &change);
    void enterMath(int character, const MathPlace &place);
    void leaveMathMode(bool forward);
    void leaveLater(bool forward);               // after the edit in progress
    void checkMathMode();                        // after Undo: is the formula still there?
    // Where a formula is drawn: its box, and its origin (left end of its baseline) in
    // widget pixels.
    struct MathSpot {
        MathBoxPtr box;
        QPointF origin;
    };
    std::optional<MathSpot> mathSpot(int character) const;
    int mathAt(const QPointF &point, MathPlace *place) const;
    QRectF mathCaretRect() const;
    void drawMathBox(QPainter &p, const MathBox &box, const QPointF &origin, double k, bool screen, bool editing) const;
    void drawMathEditing(QPainter &p, double k);

    // TeX commands typed in the text (PageCanvasTeX.cpp): \newpage, \bfseries, \%.
    // The name being typed ("\newp"), shown above the insertion point; empty if none.
    QString m_texCommand;
    bool texKeyPress(QKeyEvent *event);          // false: not for a command being typed
    void texTyped(const QString &text);
    bool finishTeXCommand();                     // false: no such command (the name stays)
    void runTeXCommand(const TeXCommands::Command &command);
    void drawTeXCommand(QPainter &p);

    // Each paragraph's round button, level with its first line in the left margin.
    struct ParagraphButton {
        int paragraph;
        QRectF rect;
    };
    QList<ParagraphButton> paragraphButtons() const;
    void drawPageButton(QPainter &p, int page);

    // Finding things on the pages.
    int lineOf(int position) const;                  // the line the insertion point at `position` is on
    Scaled xOf(int position, const Typesetter::PlacedLine &line) const;   // from the line's column
    int positionAtX(Scaled x, const Typesetter::PlacedLine &line) const;
    int positionAt(const QPointF &point) const;      // a point in the canvas: the nearest place in the text
    QRectF caretRect() const;                        // in widget pixels
    QRectF lineRect(const Typesetter::PlacedLine &line, Scaled x0, Scaled x1, double k) const;

    // Editing: the change made by `edit` on a copy of the document, made undoable.
    // C++ idiom: std::function is a callable (here, a lambda) passed in; it gets the
    // editor to work with, as a block would.
    void edit(const QString &title, bool typing, const std::function<bool(class TextEditor &)> &edit);
    void pasteClipboard(bool matchStyle);         // Paste, or Paste and Match Style
    void moveCaret(int position, bool extend);
    void showCaret();                                // scrolled into view, and not blinking for a moment
    int lineMove(int position, int lines);           // up or down a line, keeping the column
    int wordBoundary(int position, bool forward) const;
    const LineBuilder *builderAt(int position) const;    // the font a character is set in
    CharacterOverrides firstStyle() const;          // the first selected character's (or the typing)
    void changeStyles(const QString &title, const std::function<void(CharacterOverrides &, int)> &change);

    // The page's size in big points (1/72 inch, the screen's points), from the
    // document's settings in TeX's scaled points.
    double m_pageWidth = 612, m_pageHeight = 792;

    Typesetter m_typesetter;                    // the text, set in lines
    QStringList m_shownSubstitutions;           // as last sent with substitutionsChanged
    Document *m_document = nullptr;
    TXFile m_file;                              // the document as last laid out
    int m_caret = 0;                            // the insertion point (UTF-16 units into the text)
    int m_anchor = 0;                           // the selection's other end (= m_caret: none)
    Scaled m_goalX = -1;                        // the column Up and Down keep to
    // When and where the last double-click was: a third click soon after, close to
    // it, selects the paragraph. (QElapsedTimer is a monotonic clock, as mach_absolute_time.)
    QElapsedTimer m_doubleClickTime;
    QPointF m_doubleClickAt;
    bool m_caretOn = true;                      // blinking
    QTimer m_blink;
    QString m_preedit;                          // what the input method is composing
    std::optional<CharStyle> m_typingStyle;     // Bold etc. chosen with nothing selected
    // The insertion point is outside a closing brace (see TextEditor::atClosingBrace):
    // drawn after the brace, and what is typed has no settings of its own.
    bool m_outsideBrace = false;
    bool m_spaceTyped = false;                  // see TextEditor::spaceTyped
    bool atClosingBrace() const;
    void stepOutsideBrace(bool outside);
    QList<Edge> m_dragEdges;                    // being dragged (none: no drag)
    int m_grabbedPage = 0;
    std::optional<int> m_dragPage;              // the page whose margins change; none: every page
    QString m_dragLabel;                        // the readout beside the pointer
    QPointF m_dragPoint;
    bool m_inCharacterSettings = false;         // the Character Settings dialog is open
    CharStyles m_savedStyles;                   // the characters' settings when it opened
    std::optional<CharStyle> m_savedTypingStyle;

    ViewSize m_viewSize = ViewSize::FitPage;
    double m_magnification = 2;
    bool m_showMarginGuides = true;
    bool m_showOverfull = true;
    // Where the overfull marks were drawn last, and how much each line is too wide,
    // for the label over them.
    QList<std::pair<QRectF, Scaled>> m_overfullTips;
};
