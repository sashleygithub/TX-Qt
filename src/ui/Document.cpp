#include "ui/Document.h"

#include "model/TeXQuotes.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QUndoCommand>
#include <QUndoStack>

// One change on the undo stack: the document before and after. Simpler than undoing
// each kind of change its own way, and cheap, since a document is a few hundred
// kilobytes at most and Qt's strings share their memory until one is changed.
// (Qt's QUndoCommand plays the part of NSUndoManager's registered undo actions.)
class SnapshotCommand : public QUndoCommand
{
public:
    SnapshotCommand(Document *document, const QString &title, const TXFile &before, const TXFile &after)
        : QUndoCommand(title), m_document(document), m_before(before), m_after(after)
    {
    }

    // The stack calls redo() as the command is pushed, and again on each Redo.
    void redo() override { m_document->setFile(m_after); }
    void undo() override { m_document->setFile(m_before); }

private:
    Document *m_document;
    TXFile m_before, m_after;
};

Document::Document(QObject *parent)
    : QObject(parent)
{
    // A new document starts with the settings used last time.
    // C++ idiom: `if (auto x = f(); x)`, a declaration inside the if, kept to its block.
    if (std::optional<DocumentSettings> last = DocumentSettings::loadSaved(); last)
        m_file.settings = *last;
    m_undo = new QUndoStack(this);
    // A lambda connected to a signal: the stack's "clean" state is "saved".
    connect(m_undo, &QUndoStack::cleanChanged, this, [this](bool clean) { emit modifiedChanged(!clean); });
}

bool Document::isModified() const
{
    return !m_undo->isClean();
}

void Document::change(const QString &title, const TXFile &changed)
{
    m_undo->push(new SnapshotCommand(this, title, m_file, changed));   // the stack owns it now
}

void Document::setFile(const TXFile &file)
{
    m_file = file;
    emit changed();
}

bool Document::load(const QString &path, QString *error)
{
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly)) {
        *error = in.errorString();
        return false;
    }
    QString why;
    std::optional<TXFile> read = TXFile::fromBytes(in.readAll(), &why);
    if (!read) {
        *error = why;
        return false;
    }
    // TeX's `` and '' (typed before TX made quotes curly) become curly now.
    TeXQuotes::convert(*read);
    m_file = *read;
    m_undo->clear();
    m_undo->setClean();
    const QString canonical = QFileInfo(path).canonicalFilePath();
    if (canonical != m_path) {
        m_path = canonical;
        emit pathChanged(m_path);
    }
    emit changed();
    return true;
}

bool Document::saveAs(const QString &path, QString *error)
{
    // QSaveFile writes to a temporary file beside the real one and swaps it in at
    // commit(), so a failed save never leaves half a document (NSDocument's safe save).
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly) || out.write(m_file.toBytes()) < 0 || !out.commit()) {
        *error = out.errorString();
        return false;
    }
    m_undo->setClean();
    const QString canonical = QFileInfo(path).canonicalFilePath();
    if (canonical != m_path) {
        m_path = canonical;
        emit pathChanged(m_path);
    }
    return true;
}
