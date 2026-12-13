// One TX at a time. The first TX to start listens on a local socket (a named pipe on
// Windows, a socket file on the Mac and Linux). A second TX connects to it, hands over
// the files it was asked to open, and quits; the first TX opens them and comes to the
// front. On the Mac, Finder and the Dock already send documents to the running TX;
// this also covers TX started from a Terminal or a second copy of the app.

#pragma once

#include <QObject>
#include <QStringList>

class QLocalServer;

class SingleInstance : public QObject
{
    Q_OBJECT

public:
    explicit SingleInstance(QObject *parent = nullptr);

    // Is another TX already running? If so, it has been sent `files` (made absolute
    // here, since the running TX has its own current folder) and this TX should quit.
    bool sendToRunning(const QStringList &files);

    // Become the TX that others send to. Returns false if listening failed, which
    // only means later copies won't find this one.
    bool listen();

signals:
    // Another TX asked this one to open `files` (empty: just come to the front).
    void filesReceived(const QStringList &files);

private:
    QLocalServer *m_server = nullptr;
};
