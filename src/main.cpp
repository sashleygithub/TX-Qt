// main.cpp: TX's entry point, as main() is in a C program.

#include "ui/Application.h"

int main(int argc, char *argv[])
{
    // C++ idiom: `app` is an object on the stack, like a C struct variable, but with a
    // constructor that runs here and a destructor that runs when main returns. Qt
    // programs make exactly one application object, first.
    Application app(argc, argv);

    // Files named on the command line (Linux and Windows open documents this way; the
    // Mac sends a QFileOpenEvent instead, see Application::event).
    const QStringList files = app.arguments().mid(1);
    if (files.isEmpty())
        app.newDocument();
    for (const QString &file : files)      // C++11 range-for: like a for loop over an array
        app.openFile(file);

    return app.exec();                     // run the event loop until the last window closes or Quit
}
