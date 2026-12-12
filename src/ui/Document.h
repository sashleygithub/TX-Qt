// A document: what a .tx file holds, the file it came from, and its undo history
// (TXDocument, an NSDocument, in the Swift TX).
//
// Every change goes through change(), which records the document before and after, so
// Edit > Undo and Redo work and the window knows it has unsaved changes.

#pragma once

#include "model/TXFile.h"

#include <QObject>

class QUndoStack;

class Document : public QObject
{
    Q_OBJECT

public:
    explicit Document(QObject *parent = nullptr);

    const TXFile &file() const { return m_file; }
    QString path() const { return m_path; }        // empty until it is saved
    QUndoStack *undoStack() const { return m_undo; }
    bool isModified() const;

    // Make a change that Undo can take back. `title` names it in the Edit menu
    // ("Undo Typing"). Typing (`typing` true) goes on adding to one change until
    // endTyping(): a click, an arrow key or another command ends it, so Undo takes
    // back a run of typing at once, as on the Mac.
    void change(const QString &title, const TXFile &changed, bool typing = false);
    void endTyping() { m_typingRun += 1; }

    // A new document's contents, made without Undo but not yet saved (File > Import
    // Text): closing it asks to save.
    void startWith(const TXFile &file);

    // Read a .tx file. On failure `error` says why, for the user, and the document is
    // as it was.
    bool load(const QString &path, QString *error);
    bool revert(QString *error) { return load(m_path, error); }

    // Write the document to `path` (and from then on it is that file). The file on disk
    // is replaced only once the new one is written in full.
    bool saveAs(const QString &path, QString *error);
    bool save(QString *error) { return saveAs(m_path, error); }

    // Qt idiom: signals are declared here, and moc writes their code. `emit changed()`
    // calls every slot connected to it, like posting an NSNotification.
signals:
    void changed();                     // the text or settings changed: lay out again
    void modifiedChanged(bool modified);
    void pathChanged(const QString &path);

private:
    // The undo stack's command calls this to put the document back as it was.
    friend class SnapshotCommand;       // C++ idiom: `friend` lets that class see the private parts
    void setFile(const TXFile &file);

    TXFile m_file;
    int m_typingRun = 0;
    QString m_path;
    QUndoStack *m_undo = nullptr;
};
