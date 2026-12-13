#include "app/SingleInstance.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QElapsedTimer>
#include <QLocalSocket>
#include <QThread>
#include <windows.h>

SingleInstance::SingleInstance(const QString& profile, QObject* parent) : QObject(parent) {
    name_ = "WallPlayer-" + QString::fromLatin1(
                                QCryptographicHash::hash(profile.toLower().toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
    // The mutex decides: several files opened at once start several programs at the same moment.
    mutex_ = CreateMutexW(nullptr, FALSE, reinterpret_cast<const wchar_t*>(name_.utf16()));
    primary_ = GetLastError() != ERROR_ALREADY_EXISTS;
    if (!primary_) return;
    connect(&server_, &QLocalServer::newConnection, this, &SingleInstance::accept);
    server_.setSocketOptions(QLocalServer::UserAccessOption);
    server_.listen(name_);
}

SingleInstance::~SingleInstance() {
    if (mutex_) CloseHandle(mutex_);
}

bool SingleInstance::send(const QStringList& files) {
    QLocalSocket socket;
    QElapsedTimer timer;
    timer.start();
    do {
        socket.connectToServer(name_);
        if (socket.waitForConnected(200)) break;
        QThread::msleep(100);  // the first program is still starting
    } while (timer.elapsed() < 5000);
    if (socket.state() != QLocalSocket::ConnectedState) return false;
    // This process was started by the person's click, so it may pass the foreground on.
    AllowSetForegroundWindow(ASFW_ANY);
    QByteArray block;
    QDataStream out(&block, QIODevice::WriteOnly);
    out << files;
    socket.write(block);
    socket.waitForBytesWritten(2000);
    socket.disconnectFromServer();
    if (socket.state() != QLocalSocket::UnconnectedState) socket.waitForDisconnected(2000);
    return true;
}

void SingleInstance::accept() {
    while (QLocalSocket* socket = server_.nextPendingConnection()) {
        const auto read = [this, socket] {
            QDataStream in(socket);
            in.startTransaction();
            QStringList files;
            in >> files;
            if (in.commitTransaction()) emit received(files);
        };
        connect(socket, &QLocalSocket::readyRead, this, read);
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        if (socket->bytesAvailable()) read();
    }
}
