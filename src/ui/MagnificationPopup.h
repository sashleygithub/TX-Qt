// View > Magnification (⌘3 on the Mac, Ctrl+3 elsewhere): a small floating panel with a
// slider and a percentage, so the magnification can be changed while looking at the
// text, without taking room from the window when it isn't wanted.
//
// The slider is logarithmic: each stretch of the same length doubles the size, so
// 100%-200% gets as much room as 400%-800%. A click anywhere outside the panel,
// Escape, or Return in the percentage puts it away.

#pragma once

#include <QFrame>

class QSlider;
class QSpinBox;

class MagnificationPopup : public QFrame
{
    Q_OBJECT

public:
    // `least` and `most`: the range, as multiples of Actual Size (0.1 is 10%).
    MagnificationPopup(double least, double most, QWidget *parent = nullptr);

    // Show the magnification the pages have now (2 is 200%), without sending it back.
    void showMagnification(double times);

    // Open just below `place` (a point on the screen), its top centered on it.
    void popUpAt(const QPoint &place);

signals:
    void magnificationChosen(double times);
    // F3 while the panel is open (it has the keyboard then): on to the next view size.
    void nextViewSizeRequested();

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    int sliderValue(double times) const;
    double m_least;
    QSlider *m_slider = nullptr;
    QSpinBox *m_percent = nullptr;
};
