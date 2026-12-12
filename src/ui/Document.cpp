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
    // `run` is the typing run the change belongs to, or -1 if it isn't typing.
    SnapshotCommand(Document *document, const QString &title, const TXFile &before, const TXFile &after, int run)
        : QUndoCommand(title), m_document(document), m_before(before), m_after(after), m_run(run)
    {
    }

    // The stack offers each new command to the one before it, if both have the same
    // id (not -1). Typing in the same run joins the command before: one Undo for all.
    int id() const override { return m_run >= 0 ? 1 : -1; }
    bool mergeWith(const QUndoCommand *other) override
    {
        // static_cast: we know it is one of ours, as a C cast would assume.
        const auto *next = static_cast<const SnapshotCommand *>(other);
        if (next->m_run != m_run)
            return false;
        m_after = next->m_after;
        // Back where it started (Cancel in Paragraph Settings): no change left to undo,
        // so the stack drops this command.
        if (m_after == m_before)
            setObsolete(true);
        return true;
    }

    // The stack calls redo() as the command is pushed, and again on each Redo.
    void redo() override { m_document->setFile(m_after); }
    void undo() override
    {
        m_document->setFile(m_before);
        m_document->endTyping();        // typing after an Undo starts a change of its own
    }

private:
    Document *m_document;
    TXFile m_before, m_after;
    int m_run;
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

void Document::change(const QString &title, const TXFile &changed, bool typing)
{
    if (!typing)
        endTyping();
    // The stack owns the command now.
    m_undo->push(new SnapshotCommand(this, title, m_file, changed, typing ? m_typingRun : -1));
    if (!typing)
        endTyping();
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

void Document::startWith(const TXFile &file)
{
    setFile(file);
    m_undo->resetClean();               // never "saved": the stack can't be clean again
    emit modifiedChanged(true);
}
