#include "ui/MagnificationPopup.h"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>

#include <algorithm>
#include <cmath>

MagnificationPopup::MagnificationPopup(double least, double most, QWidget *parent)
    // Qt idiom: a widget with the Qt::Popup flag is a window of its own that closes by
    // itself when the user clicks anywhere outside it, as a menu does.
    : QFrame(parent, Qt::Popup), m_least(least)
{
    setFrameShape(QFrame::StyledPanel);
    setObjectName("magnification");

    // The slider's value is 1000 times the number of doublings above `least`: fine
    // enough that every whole percentage can be reached.
    m_slider = new QSlider(Qt::Horizontal);
    m_slider->setObjectName("slider");
    m_slider->setRange(0, sliderValue(most));
    m_slider->setFixedWidth(220);
    connect(m_slider, &QSlider::valueChanged, this, [this](int value) {
        double times = m_least * std::pow(2.0, value / 1000.0);
        if (std::abs(std::log2(times)) < 0.03)
            times = 1;                         // close to 100%: exactly 100%
        times = std::round(times * 100) / 100; // a whole percentage
        const QSignalBlocker quiet(m_percent);
        m_percent->setValue(int(std::lround(times * 100)));
        emit magnificationChosen(times);
    });

    m_percent = new QSpinBox;
    m_percent->setObjectName("percent");
    m_percent->setRange(int(std::lround(least * 100)), int(std::lround(most * 100)));
    m_percent->setSuffix("%");
    m_percent->setSingleStep(25);
    m_percent->setKeyboardTracking(false);     // one change when typing is done, not per key
    connect(m_percent, &QSpinBox::valueChanged, this, [this](int percent) {
        const QSignalBlocker quiet(m_slider);
        m_slider->setValue(sliderValue(percent / 100.0));
        emit magnificationChosen(percent / 100.0);
    });
    // Return in the percentage: take what was typed, and put the panel away.
    connect(m_percent->findChild<QLineEdit *>(), &QLineEdit::returnPressed, this, &QWidget::hide);

    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(12, 8, 12, 8);
    row->setSpacing(10);
    row->addWidget(m_slider);
    row->addWidget(m_percent);
}

void MagnificationPopup::keyPressEvent(QKeyEvent *event)
{
    // Keys the percentage box doesn't use come here, as unhandled events pass from a
    // widget to its parent (the responder chain, in Cocoa).
    if (event->key() == Qt::Key_F3) {
        hide();
        emit nextViewSizeRequested();
        return;
    }
    QFrame::keyPressEvent(event);    // Escape closes the panel
}

int MagnificationPopup::sliderValue(double times) const
{
    return int(std::lround(1000 * std::log2(std::max(times, m_least) / m_least)));
}

void MagnificationPopup::showMagnification(double times)
{
    const QSignalBlocker quietSlider(m_slider);
    const QSignalBlocker quietPercent(m_percent);
    m_slider->setValue(sliderValue(times));
    m_percent->setValue(int(std::lround(times * 100)));
}

void MagnificationPopup::popUpAt(const QPoint &place)
{
    adjustSize();
    move(place.x() - width() / 2, place.y());
    show();
    m_percent->setFocus();                     // ready to type a percentage, or press Escape
    m_percent->selectAll();
}
