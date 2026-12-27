#pragma once

#include "archive.h"
#include <QNetworkAccessManager>
#include <QQueue>

namespace dl
{

class Sync : public QObject
{
    Q_OBJECT
  public:
    Sync(Archive &archive, QNetworkAccessManager &network, QObject *parent = nullptr);
    ~Sync() override;
    // If account is set, refresh that exact player even after a rename.
    void start(const QString &platform, const QString &name, const QByteArray &key,
               const QString &account = {});
    void cancel();
    bool running() const { return m_running; }
  signals:
    void identified(const dl::Player &player, int total);
    void progress(int processed, int total);
    void finished(const QString &message, bool problem);

  private:
    struct Job {
        QString id;
        int attempt = 0;
    };
    void request(const QNetworkRequest &req, const Job &job);
    void receiveProfile(const QJsonObject &doc);
    void pump();
    void stop(const QString &message, bool problem);
    Archive &m_archive;
    QNetworkAccessManager &m_net;
    Player m_player;
    QSet<QNetworkReply *> m_replies;
    QQueue<Job> m_pending;
    bool m_running = false;
    int m_total = 0, m_saved = 0, m_failed = 0, m_cached = 0;
    qint64 m_reset = 0;
};
} // namespace dl
