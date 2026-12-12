// The window with no document (EmptyWindowController in the Swift TX). When the last
// document closes, TX shows this in its place: the gray of the work area, and in the
// middle, quietly, buttons to start a new document or open one, and the documents
// used most recently. Opening a document puts it in this window's place.
//
// Closing this window too quits TX on Linux and Windows; on the Mac TX keeps running
// with its menu bar, as Mac apps do, and clicking TX in the Dock brings the window back.

#pragma once

#include <QMainWindow>

class StartWindow : public QMainWindow
{
    Q_OBJECT

public:
    // Show the start window, making it if need be; at `place` if one is given (where
    // the last document was), otherwise filling the screen (maximized: on the Mac,
    // the screen less the menu bar and the Dock, as the Swift TX's empty window).
    static void showWindow(const QRect &place = QRect());

    // A document window is opening and takes the start window's place on the screen:
    // where that is (an empty rectangle if the start window isn't showing), and then,
    // once the document is showing, closing the start window. (Static methods are
    // class methods: StartWindow::place(), as [StartWindow place].)
    static QRect place();
    static bool fillsScreen();          // showing, and maximized
    static void dismiss();

protected:
    void showEvent(QShowEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    StartWindow();
    void rebuild();          // the buttons and the recent list, as they are now
};
