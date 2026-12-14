// Help > About TX > Licenses…: who made what TX is built on, and the license texts
// that go with TX: its own (the GPL), Qt's (the LGPL) and the notices of the software
// inside Qt, and the built-in fonts' (the GUST Font License and the LPPL). The texts
// are compiled into the program (resources/licenses, resources/fonts, LICENSE).

#pragma once

#include <QDialog>

class QListWidget;
class QTextBrowser;

class LicensesDialog : public QDialog
{
    Q_OBJECT

public:
    explicit LicensesDialog(QWidget *parent = nullptr);

    // The credits that open the window, as HTML.
    static QString credits();

private:
    void showEntry(int row);           // the credits or one license, on the right

    QListWidget *m_list = nullptr;
    QTextBrowser *m_text = nullptr;
};
