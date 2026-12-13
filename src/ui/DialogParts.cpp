#include "ui/DialogParts.h"

#include "layout/FontCatalog.h"

#include <QApplication>
#include <QBoxLayout>
#include <QButtonGroup>
#include <QRadioButton>
#include <QComboBox>
#include <QFontDialog>
#include <QLabel>
#include <QDebug>
#include <QLineEdit>

#include <cmath>

namespace DialogParts {

const QList<double> &fontSizes()
{
    // C++ idiom: a `static` local is made once, the first time through (like a C
    // static, but it may be built by code).
    static const QList<double> sizes = {6, 7, 8, 9, 10, 11, 12, 13, 14, 16, 18, 20, 24, 28, 32, 36, 48, 60, 72};
    return sizes;
}

QString indentWarning()
{
    return QObject::tr("Some words won't fit between these indents: those lines will stick out past the right margin.");
}

QString pt(Scaled value)
{
    return Length::format(value, Unit::pt);
}

Scaled timesRounded(Scaled length, double factor)
{
    const double points = std::round(Length::fromSp(length, Unit::pt) * factor * 100) / 100;
    return Length::toSp(points, Unit::pt);
}

std::optional<double> parsePoints(const QString &text)
{
    QString s = text.trimmed();
    s.replace(',', '.');
    bool ok = false;
    const double value = s.toDouble(&ok);    // ok is false for "12pt" or "": no units here
    if (!ok || !std::isfinite(value))
        return std::nullopt;
    return value;
}

QLineEdit *numberBox(const QString &name)
{
    auto *box = new QLineEdit;     // `auto` lets the compiler write the type (QLineEdit *)
    box->setObjectName(name);
    box->setAlignment(Qt::AlignRight);
    box->setFixedWidth(100);
    return box;
}

QComboBox *comboBox(const QString &name)
{
    auto *box = new QComboBox;
    box->setObjectName(name);
    box->setEditable(true);
    box->setInsertPolicy(QComboBox::NoInsert);     // typing doesn't add to the list
    box->lineEdit()->setAlignment(Qt::AlignRight);
    box->setMaxVisibleItems(12);
    box->setFixedWidth(100);
    return box;
}

QComboBox *popup(const QString &name, const QStringList &items)
{
    auto *box = new QComboBox;
    box->setObjectName(name);
    box->addItems(items);
    return box;
}

RadioChoice::RadioChoice(const QString &name, const QStringList &items, Qt::Orientation direction)
{
    setObjectName(name);
    // Qt idiom: a QButtonGroup makes its buttons exclusive (one on at a time) and
    // numbers them, so a click reports which one by its number.
    m_group = new QButtonGroup(this);
    auto *layout = new QBoxLayout(direction == Qt::Horizontal ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom, this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(direction == Qt::Horizontal ? 16 : 4);
    for (int i = 0; i < items.size(); ++i) {
        auto *button = new QRadioButton(items[i]);
        m_group->addButton(button, i);
        layout->addWidget(button);
    }
    if (!items.isEmpty())
        m_group->button(0)->setChecked(true);
    connect(m_group, &QButtonGroup::idClicked, this, &RadioChoice::activated);
}

int RadioChoice::currentIndex() const
{
    return m_group->checkedId();
}

void RadioChoice::setCurrentIndex(int index)
{
    if (QAbstractButton *b = m_group->button(index))
        b->setChecked(true);
}

QRadioButton *RadioChoice::button(int index) const
{
    return qobject_cast<QRadioButton *>(m_group->button(index));
}

QLabel *label(const QString &text)
{
    auto *l = new QLabel(text);
    l->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return l;
}

void setRed(QWidget *widget, bool red)
{
    // Changing the palette's text colors works on every system, for labels and boxes.
    QPalette p = widget->palette();
    const QColor color = red ? QColor(0xd0, 0x20, 0x20) : QApplication::palette().color(QPalette::Text);
    const QColor label = red ? color : QApplication::palette().color(QPalette::WindowText);
    p.setColor(QPalette::Text, color);
    p.setColor(QPalette::WindowText, label);
    widget->setPalette(p);
}

void readablePlaceholder(QLineEdit *box)
{
    QPalette p = box->palette();
    const bool dark = p.color(QPalette::Base).lightness() < 128;
    p.setColor(QPalette::PlaceholderText, dark ? QColor(190, 190, 190) : QColor(80, 80, 80));
    box->setPalette(p);
}

void setBold(QWidget *widget, bool bold)
{
    QFont font = widget->font();
    font.setBold(bold);
    widget->setFont(font);
}

QString displayName(const QString &postScriptName)
{
    const FontFace face = FontCatalog::resolve(postScriptName);
    QString name = face.family;
    if (face.bold)
        name += QObject::tr(" Bold");
    if (face.italic)
        name += QObject::tr(" Italic");
    if (face.substituted)
        return QObject::tr("%1 (not installed: %2 is used)").arg(postScriptName, name);
    return name;
}

bool chooseFont(QWidget *parent, QString &postScriptName, Scaled &size)
{
    const FontFace face = FontCatalog::resolve(postScriptName);
    QFont current(face.family);
    current.setPointSizeF(Length::fromSp(size, Unit::pt));
    current.setBold(face.bold);
    current.setItalic(face.italic);
    bool ok = false;
    // Qt's own font dialog on every system. The Mac's Fonts panel, which Qt would
    // otherwise use there, is meant to stay open beside the window and didn't report
    // the font chosen when opened from a dialog.
    const QFont chosen = QFontDialog::getFont(&ok, current, parent, QObject::tr("Font"),
                                              QFontDialog::DontUseNativeDialog);
    if (!ok)
        return false;
    const QString name = FontCatalog::postScriptName(chosen.family(), chosen.bold(), chosen.italic());
    // For finding trouble: shown in VS Code's Debug Console (or the terminal).
    qInfo().noquote() << "Font chosen:" << chosen.family() << (chosen.bold() ? "bold" : "")
                      << (chosen.italic() ? "italic" : "") << chosen.pointSizeF() << "pt ->" << name
                      << "->" << FontCatalog::resolve(name).family;
    if (name.isEmpty()) {
        QApplication::beep();          // a font TX can't read (a bitmap font, say)
        return false;
    }
    postScriptName = name;
    size = Length::toSp(chosen.pointSizeF(), Unit::pt);
    return true;
}

}  // namespace DialogParts
