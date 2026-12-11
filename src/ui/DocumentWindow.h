// A document window: the menus and the gray work area with the pages on it
// (DocumentViewController and the window in the Swift TX).

#pragma once

#include <QMainWindow>

class PageCanvas;
class QScrollArea;

class DocumentWindow : public QMainWindow
{
    Q_OBJECT

public:
    // `explicit` stops C++ from using this constructor to convert a QWidget * into a
    // DocumentWindow behind your back. `= nullptr` is a default argument.
    explicit DocumentWindow(QWidget *parent = nullptr);

    QString filePath() const { return m_filePath; }   // `const`: this method doesn't change the window
    void setFilePath(const QString &path);

    PageCanvas *canvas() const { return m_canvas; }

public slots:
    void fitPage();
    void fitWidth();
    void actualSize();
    void toggleMarginGuides();

private:
    void updateTitle();

    // Qt's convention: m_ for member variables (instance variables).
    QString m_filePath;                 // empty for a new, untitled document
    QScrollArea *m_scroll = nullptr;    // C++11: a member's starting value, written where it is declared
    PageCanvas *m_canvas = nullptr;
};
