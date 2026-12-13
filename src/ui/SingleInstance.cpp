#include "ui/SingleInstance.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>

namespace {

// One name per user: two people logged in at once each get their own TX. The name is
// a hash of the home folder, so it has no spaces or slashes.
QString serverName()
{
    const QByteArray home = QDir::homePath().toUtf8();
    return "TX-" + QString::fromLatin1(QCryptographicHash::hash(home, QCryptographicHash::Sha1).toHex().left(16));
}

// The message: "TX\n" and then one absolute path per line, in UTF-8.
const QByteArray kHeader = "TX\n";

}  // namespace

SingleInstance::SingleInstance(QObject *parent)
    : QObject(parent)
{
}

bool SingleInstance::sendToRunning(const QStringList &files)
{
    QLocalSocket socket;
    socket.connectToServer(serverName());
    if (!socket.waitForConnected(500))     // nobody listening: this is the first TX
        return false;

    QByteArray message = kHeader;
    for (const QString &file : files)
        message += QFileInfo(file).absoluteFilePath().toUtf8() + '\n';
    socket.write(message);
    socket.flush();
    socket.waitForBytesWritten(2000);
    socket.disconnectFromServer();
    if (socket.state() != QLocalSocket::UnconnectedState)
        socket.waitForDisconnected(2000);
    return true;
}

bool SingleInstance::listen()
{
    m_server = new QLocalServer(this);
    m_server->setSocketOptions(QLocalServer::UserAccessOption);   // only this user may connect
    if (!m_server->listen(serverName())) {
        // A TX that crashed leaves its socket file behind (Mac and Linux). Nobody
        // answered on it (sendToRunning came first), so take it over.
        QLocalServer::removeServer(serverName());
        if (!m_server->listen(serverName()))
            return false;
    }

    connect(m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *socket = m_server->nextPendingConnection()) {
            // Collect what arrives until the other TX hangs up, then act on it. A lambda
            // connected to a signal is like a block given to an Objective-C method.
            auto *data = new QByteArray;
            connect(socket, &QLocalSocket::readyRead, socket, [socket, data] {
                *data += socket->readAll();
            });
            connect(socket, &QLocalSocket::disconnected, this, [this, socket, data] {
                *data += socket->readAll();
                if (data->startsWith(kHeader)) {
                    QStringList files;
                    for (const QByteArray &line : data->mid(kHeader.size()).split('\n'))
                        if (!line.isEmpty())
                            files += QString::fromUtf8(line);
                    emit filesReceived(files);
                }
                delete data;
                socket->deleteLater();       // like -autorelease: freed after this event
            });
        }
    });
    return true;
}
