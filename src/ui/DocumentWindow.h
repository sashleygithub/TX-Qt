// A document window: the menus and the gray work area with the pages on it
// (DocumentViewController and the window in the Swift TX).

#pragma once

#include <QMainWindow>

#include "ui/PageCanvas.h"

#include <functional>
#include <optional>

class Document;
class QDialog;
class PageCanvas;
class QScrollArea;
class MagnificationPopup;
class QToolButton;
class QLabel;

class DocumentWindow : public QMainWindow
{
    Q_OBJECT

public:
    // `explicit` stops C++ from using this constructor to convert a QWidget * into a
    // DocumentWindow behind your back. `= nullptr` is a default argument.
    explicit DocumentWindow(QWidget *parent = nullptr);

    Document *document() const { return m_document; }
    QString filePath() const;          // empty for a new, untitled document
    PageCanvas *canvas() const { return m_canvas; }

    // Read a .tx file into this window's document. On failure `error` says why.
    bool load(const QString &path, QString *error);

    // Close the window, first saving or asking as TX does (see closeEvent). Returns
    // false if the user chose Cancel.
    bool closeDocument();

public slots:
    bool save();                       // bool: false if it wasn't saved
    bool saveAs();
    void revertToSaved();
    void showDocumentSettings();
    void showHeadersAndFooters();
    void editStyle();
    void useLookForStyle();
    void showParagraphSettings(int paragraph);
    void showCharacterSettings();
    void showPageSettings(int page);
    void insertParagraphs(const QStringList &paragraphs, const QString &title);
    void fitPage();
    void fitWidth();
    void actualSize();
    void chooseMagnification();        // View > Magnification: the floating slider
    void toggleFit();                  // F3: Fit Page, Fit Width, Actual Size in turn
    void toggleMarginGuides();
    void exportAsPdf();                // File > Export as PDF…
    void print();                      // File > Print…
    void includeChapterFile();         // Edit > Include Chapter File… (in book.tx)
    void exportBookAsPdf();            // File > Export Book as PDF… (in book.tx)
    void exportAsLaTeX();              // File > Export as LaTeX…
    void exportBookAsLaTeX();          // File > Export Book as LaTeX… (in book.tx)
    bool isBook() const;               // whether this is a book's file, book.tx

protected:
    void closeEvent(QCloseEvent *event) override;    // windowShouldClose: in Cocoa
    void changeEvent(QEvent *event) override;        // here: the window coming to the front

private:
    void updateTitle();
    std::optional<TXFile> assembledBook(const QString &title);   // book.tx's whole book
    void writeLaTeX(const QString &path, const QString &tex);
    // The red light on the toolbar while math mode is on, and the symbol palette.
    void showMathMode(bool on, bool display);
    QString documentName() const;      // the file's name without .tx, or "Untitled"
    void numberAsInBook();             // a chapter file: its chapters numbered as in its book
    // Ask where to export (`suffix` "pdf"), beside the document; empty on Cancel.
    QString exportPath(const QString &title, const QString &suffix, const QString &filter);
    void setViewSize(int size);        // a PageCanvas::ViewSize, kept for next time
    // Runs `change` (a new view size or magnification), keeping the same spot of the
    // page in the middle of the window.
    void keepingPlace(const std::function<void()> &change);
    // The spot kept in the middle through a run of zoom steps. Each step goes back to
    // it, not to wherever the last step left the view: at a small size the page may be
    // too small to scroll, and the spot would be lost. Forgotten when the user scrolls.
    PageCanvas::PagePoint m_zoomSpot;
    bool m_haveZoomSpot = false;
    bool m_movingToSpot = false;       // the scroll bars are being moved by a zoom, not the user
    void moveToZoomSpot();
    void showError(const QString &message, const QString &detail);
    void placeBeside(QDialog *dialog, const QRect &place);
    std::optional<int> currentLevel() const;

    // Qt's convention: m_ for member variables (instance variables).
    Document *m_document = nullptr;     // C++11: a member's starting value, written where it is declared
    QScrollArea *m_scroll = nullptr;
    PageCanvas *m_canvas = nullptr;
    QToolButton *m_mathLight = nullptr;
    // View > Magnification's floating panel, once it has been shown.
    MagnificationPopup *m_zoomPopup = nullptr;
    void showMagnification();          // the panel follows the view while it is open
    // The note above the pages: the fonts this computer lacks and their stand-ins.
    QLabel *m_fontNote = nullptr;
    void showFontNote(const QStringList &substitutions);
    void zoomTo(double times);         // from the slider: Magnified, at `times` Actual Size
};
