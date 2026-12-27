#pragma once

#include <QLocalServer>
#include <QLockFile>

namespace dl
{
// One owner per local profile and desktop session. The only IPC operation is activation.
class Instance final : public QObject
{
    Q_OBJECT
  public:
    enum class Result { Owner, Forwarded, Error };
    explicit Instance(const QString &profile);
    Result start();

  signals:
    void activateRequested();

  private:
    void acceptPending();
    const QString m_endpoint;
    QLockFile m_lock;
    QLocalServer m_server;
};
} // namespace dl
