#include "instance.h"

#include <QCryptographicHash>
#include <QDir>
#include <QElapsedTimer>
#include <QLocalSocket>
#include <QThread>
#include <QTimer>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace dl
{
namespace
{
constexpr int timeout = 5000;

QString endpoint(const QString &profile)
{
    auto identity = QDir::cleanPath(QDir(profile).absolutePath()).toUtf8();
#ifdef Q_OS_WIN
    DWORD session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &session);
    identity = identity.toLower() + '/' + QByteArray::number(quint32(session));
#elif defined(Q_OS_LINUX)
    identity +=
        '/' + qgetenv("XDG_SESSION_ID") + '/' + qgetenv("WAYLAND_DISPLAY") + '/' + qgetenv("DISPLAY");
#endif
    auto digest = QCryptographicHash::hash(identity, QCryptographicHash::Sha256);
    return "droplog-" + QString::fromLatin1(digest.toHex().left(24));
}

QString lockFile(const QString &directory, const QString &name)
{
    QDir path(directory);
    path.mkpath(".");
    return path.filePath(name + ".lock");
}
} // namespace

Instance::Instance(const QString &profile)
    : m_endpoint(endpoint(profile)), m_lock(lockFile(profile, m_endpoint))
{
    // Age alone never invalidates the lock. Qt checks whether the owning process still exists.
    m_lock.setStaleLockTime(0);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    connect(&m_server, &QLocalServer::newConnection, this, &Instance::acceptPending);
}

Instance::Result Instance::start()
{
    QElapsedTimer clock;
    clock.start();
    while (clock.elapsed() < timeout) {
        if (m_lock.tryLock()) {
#ifdef Q_OS_UNIX
            // Only the elected owner may clean up a socket left after a crash.
            QLocalServer::removeServer(m_endpoint);
#endif
            return m_server.listen(m_endpoint) ? Result::Owner : Result::Error;
        }
        if (m_lock.error() != QLockFile::LockFailedError)
            break;

        QLocalSocket peer;
        peer.connectToServer(m_endpoint);
        if (!peer.waitForConnected(150)) {
            // The owner can still be starting up, or about to release its lock.
            QThread::msleep(35);
            continue;
        }
#ifdef Q_OS_WIN
        qint64 pid = 0;
        QString host, app;
        if (m_lock.getLockInfo(&pid, &host, &app) && pid > 0)
            AllowSetForegroundWindow(DWORD(pid));
#endif
        if (peer.write("A", 1) != 1)
            break;
        peer.flush();
        if (!peer.bytesAvailable())
            peer.waitForReadyRead(qMax(1, timeout - int(clock.elapsed())));
        if (peer.read(1) == "Y")
            return Result::Forwarded;
        break;
    }
    return Result::Error;
}

void Instance::acceptPending()
{
    while (auto *client = m_server.nextPendingConnection()) {
        client->setReadBufferSize(2);
        connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
        QTimer::singleShot(timeout, client, &QObject::deleteLater);
        auto receive = [this, client] {
            if (client->bytesAvailable() == 0)
                return;
            if (client->read(2) != "A")
                return client->abort();
            client->write("Y", 1);
            client->disconnectFromServer();
            emit activateRequested();
        };
        connect(client, &QLocalSocket::readyRead, this, receive);
        receive();
    }
}
} // namespace dl
