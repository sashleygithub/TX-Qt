// Pieces the settings dialogs share: their boxes and menus, reading numbers, and
// choosing a font.

#pragma once

#include "engine/Units.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <optional>

class QButtonGroup;
class QComboBox;
class QLabel;
class QLineEdit;
class QRadioButton;

namespace DialogParts {

constexpr Scaled kLargest = 2048 * kSpPerPoint;   // TeX refuses fonts of 2048pt or more

// The font sizes offered in the size lists, in points.
const QList<double> &fontSizes();

// The red note shown when an indent leaves too little room for some words.
QString indentWarning();

// A length in points, as the boxes show it ("10.5").
QString pt(Scaled value);
// A multiple of a length in points, rounded to 0.01pt (for the lists of choices).
Scaled timesRounded(Scaled length, double factor);
// A plain number such as "12" or "10.5" (or "10,5"); nullopt for anything else.
std::optional<double> parsePoints(const QString &text);

// A number box, right-aligned. `name` is its object name, by which tests find it.
QLineEdit *numberBox(const QString &name);
// A number box with a drop-down list of suggestions (NSComboBox in the Swift TX).
QComboBox *comboBox(const QString &name);
// A menu of choices (NSPopUpButton).
QComboBox *popup(const QString &name, const QStringList &items);
// A choice between a few things (two, as a rule) as radio buttons, side by side or one
// above the other: TX's rule is radio buttons, not a pop-up menu, for a choice between
// two things wherever there is room. It works as a pop-up menu does: currentIndex,
// setCurrentIndex (which sends nothing), and `activated` when the user picks one.
class RadioChoice : public QWidget
{
    Q_OBJECT

public:
    RadioChoice(const QString &name, const QStringList &items, Qt::Orientation direction = Qt::Horizontal);
    int currentIndex() const;
    void setCurrentIndex(int index);
    QRadioButton *button(int index) const;

signals:
    void activated(int index);

private:
    QButtonGroup *m_group = nullptr;
};

// A row's label, right-aligned against its control as in Mac dialogs.
QLabel *label(const QString &text);
// Red text (a warning) or the normal color.
void setRed(QWidget *widget, bool red);
// An empty box's placeholder ("None") in a dark gray that is easy to read, not the
// usual faint one.
void readablePlaceholder(QLineEdit *box);
// The text of a box in bold (a value of its own) or not (one that is inherited).
void setBold(QWidget *widget, bool bold);

// How a font's PostScript name is shown: "TeX Gyre Termes Bold". A font this
// computer doesn't have says which look-alike stands in for it.
QString displayName(const QString &postScriptName);

// Opens Qt's font dialog on the font and size given. Its size is read as TeX points: 12 there
// means 12pt, as \documentclass[12pt] does in LaTeX. Returns false if the user
// cancelled, or chose a font TX can't read; then the two are left alone.
//
// C++ idiom: `QString &postScriptName` is a reference parameter, like a pointer in C
// (QString *), but used without * and never null. Setting it sets the caller's string.
bool chooseFont(QWidget *parent, QString &postScriptName, Scaled &size);

}  // namespace DialogParts
