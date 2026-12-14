// The symbol palette: a small window of math symbols that appears beside the document
// while math mode is on (and goes away when it ends). A click puts the symbol, or a
// structure such as a root or a fraction, into the formula, as typing would. The keys
// that type math symbols (+ − = < > and the rest) are on it too, so it shows all
// that can be typed.
//
// Large symbols, yellow on navy, at full strength, for easy reading.
//
// Its red button doesn't end math mode: it shrinks the palette to a small tab in the
// bottom-right corner of the screen, and a click on the tab brings it back.

#pragma once

#include "ui/PageCanvas.h"

#include <QLabel>
#include <QPointer>
#include <QWidget>

class QToolButton;

class MathPalette : public QWidget
{
    Q_OBJECT

public:
    // One palette for all of TX's windows: it works on the window in front.
    static MathPalette *shared();

    // Shown beside `window` (to its right, if the screen has room), or hidden.
    void showBeside(QWidget *window, bool display);
    bool isCollapsed() const { return m_collapsed; }

protected:
    void closeEvent(QCloseEvent *event) override;    // the red button: shrink to the tab

private:
    void collapse();                    // to the tab in the screen's corner
    void expand();                      // back to the whole palette, beside the window
    void setCollapsed(bool collapsed);  // which of the two the window holds
    void placeBeside(QWidget *window);
    MathPalette();
    void add(class QGridLayout *grid, int &row, int &column, const QString &label, const QString &tip,
             PageCanvas::MathAction action, const MathSymbol &symbol = {});
    void heading(class QVBoxLayout *layout, const QString &title);
    QLabel *m_mode = nullptr;
    QWidget *m_content = nullptr;       // everything but the tab
    QToolButton *m_tab = nullptr;       // "Σ Math Symbols", while collapsed
    bool m_collapsed = false;
    // Qt idiom: a QPointer is a pointer that becomes null by itself when its object is
    // deleted (a zeroing weak reference, in Objective-C terms).
    QPointer<QWidget> m_window;         // the window it was last shown beside
};
