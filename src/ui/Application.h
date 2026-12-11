// The application: one object for the whole program, as NSApplication plus its
// delegate are in the Swift TX. It makes document windows and opens files.

#pragma once

#include <QApplication>

class DocumentWindow;     // a forward declaration, as in C: "this class exists"

// C++ idiom: `class Application : public QApplication` is a subclass, like
// @interface Application : NSApplication. "public" means QApplication's public
// methods stay public on Application.
class Application : public QApplication
{
    Q_OBJECT   // Qt's moc reads this and adds signals, slots and run-time type info

public:
    // `int &argc` is a C++ reference: a pointer that is never null and needs no *.
    Application(int &argc, char **argv);

    // The one Application, already cast to our class (qApp is a QApplication *).
    static Application *instance() { return static_cast<Application *>(QCoreApplication::instance()); }

    // Slots are ordinary methods that signals (a menu item chosen, a button
    // clicked) can be connected to, like an action method in Cocoa.
public slots:
    void newDocument();
    void openDocument();                  // asks for a file with the Open dialog
    void openFile(const QString &path);   // `const QString &`: passed by reference, never copied or changed
    void showAbout();

protected:
    // The Mac asks the app to open a file (double-click in Finder) with an event.
    bool event(QEvent *e) override;

private:
    DocumentWindow *makeWindow();
};
