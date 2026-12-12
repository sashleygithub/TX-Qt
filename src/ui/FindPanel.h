// Edit > Find: a small floating panel, shared by every document, that searches the
// document that last had the keyboard (as BBEdit's and Pages' Find windows do). It has
// a Find box and a Replace box, Ignore case, and buttons to find the next or previous
// match, replace the selected match, or replace every match. On the Mac the text to
// find is shared with other apps through the find pasteboard, as TextEdit shares it.
// (FindPanel.swift.)

#pragma once

#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;

class FindPanel : public QWidget
{
    Q_OBJECT

public:
    // The one panel (made the first time it is asked for), as a +sharedPanel method.
    static FindPanel *shared();

    // Show the panel with the Find box (or the Replace box) ready for typing.
    void showPanel(bool replacing);
    void find(bool backwards);
    void useSelection();                     // Use Selection for Find

private:
    FindPanel();
    QString findString();                    // the Find box, shared with other apps
    void replace();
    void replaceAndFind();
    void replaceAll();

    QLineEdit *m_find;
    QLineEdit *m_replace;
    QCheckBox *m_ignoreCase;
    QLabel *m_status;
};
