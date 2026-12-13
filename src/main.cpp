// main.cpp: TX's entry point, as main() is in a C program.

#include "ui/Application.h"
#include "ui/SingleInstance.h"

#include <QTimer>

int main(int argc, char *argv[])
{
    // C++ idiom: `app` is an object on the stack, like a C struct variable, but with a
    // constructor that runs here and a destructor that runs when main returns. Qt
    // programs make exactly one application object, first.
    Application app(argc, argv);

    // Files named on the command line (Linux and Windows open documents this way; the
    // Mac sends a QFileOpenEvent instead, see Application::event).
    const QStringList files = app.arguments().mid(1);

    // Only one TX at a time: if one is running, give it the files and stop here.
    SingleInstance single;
    if (single.sendToRunning(files))
        return 0;
    single.listen();
    QObject::connect(&single, &SingleInstance::filesReceived, &app, &Application::openFromAnotherLaunch);
    if (files.isEmpty()) {
        // Once the event loop is running (a Mac app opened by double-clicking a document
        // learns of the document from the first events), reopen the last document if
        // nothing else was opened. QTimer::singleShot(0, ...) is performSelector:
        // withObject:afterDelay:0 in Cocoa.
        QTimer::singleShot(0, &app, [&app] {
            if (!app.hasDocumentWindow())
                app.openStartingDocument();
        });
    }
    for (const QString &file : files)      // C++11 range-for: like a for loop over an array
        app.openFile(file);

    return app.exec();                     // run the event loop until the last window closes or Quit
}
