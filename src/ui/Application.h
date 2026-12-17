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
    // Is a document window showing (other than `except`)?
    bool hasDocumentWindow(const QWidget *except = nullptr) const;
    bool isQuitting() const { return m_quitting; }
    int topLevelWindowsShown() const;

    static Application *instance() { return static_cast<Application *>(QCoreApplication::instance()); }

    // Show Advanced Settings (a checked item in the TX menu on the Mac, the View menu
    // elsewhere): settings most people never need, such as TX's kerning percentage,
    // appear only while it is on. Remembered from one launch to the next.
    static bool showsAdvancedSettings();
    static void setShowsAdvancedSettings(bool on);
    // Edit > Type TeX Commands: a backslash starts a TeX command (\newpage) in the text.
    static bool typesTeXCommands();
    // Edit > Check Spelling While Typing: misspelled words underlined in red (on by default).
    static bool checksSpelling();
    static void setChecksSpelling(bool on);
    static void setTypesTeXCommands(bool on);

    // Slots are ordinary methods that signals (a menu item chosen, a button
    // clicked) can be connected to, like an action method in Cocoa.
public slots:
    void newDocument();
    void openDocument();                  // asks for a file with the Open dialog
    void openFile(const QString &path);   // `const QString &`: passed by reference, never copied or changed
    // File > Import Text…: a plain text file's text as a new, untitled document, set as
    // a text file is shown (Courier 12pt, ragged right). The text file is never changed.
    void importText();
    void showAbout();
    // File > Quit: close every window (each saves or asks, and may refuse), then quit.
    void quitAfterClosing();
    // At launch with no files named: reopen the most recent document, as the Swift TX
    // does, or start a new one.
    void openStartingDocument();
    // A second TX was started and handed its files to this one: open them, or with
    // none, bring TX to the front (the start window if nothing is open).
    void openFromAnotherLaunch(const QStringList &files);

protected:
    // The Mac asks the app to open a file (double-click in Finder) with an event.
    bool event(QEvent *e) override;

private:
    DocumentWindow *makeWindow();
    void showWindow(DocumentWindow *window);

    bool m_quitting = false;
};
