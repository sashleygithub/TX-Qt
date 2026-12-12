// The symbol palette: a small window of math symbols that appears beside the document
// while math mode is on (and goes away when it ends). A click puts the symbol, or a
// structure such as a root or a fraction, into the formula, as typing would. The keys
// that type math symbols (+ − = < > and the rest) are on it too, so it shows all
// that can be typed.
//
// Large symbols, yellow on navy, at full strength, for easy reading.

#pragma once

#include "ui/PageCanvas.h"

#include <QLabel>
#include <QWidget>

class MathPalette : public QWidget
{
    Q_OBJECT

public:
    // One palette for all of TX's windows: it works on the window in front.
    static MathPalette *shared();

    // Shown beside `window` (to its right, if the screen has room), or hidden.
    void showBeside(QWidget *window, bool display);

private:
    MathPalette();
    void add(class QGridLayout *grid, int &row, int &column, const QString &label, const QString &tip,
             PageCanvas::MathAction action, const MathSymbol &symbol = {});
    void heading(class QVBoxLayout *layout, const QString &title);
    QLabel *m_mode = nullptr;
};
