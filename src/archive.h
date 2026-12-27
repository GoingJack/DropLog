#pragma once

#include "records.h"
#include <QSqlDatabase>
#include <QSet>

namespace dl
{

class Archive
{
  public:
    Archive();
    ~Archive();
    Q_DISABLE_COPY_MOVE(Archive)
    bool open(const QString &path);
    bool savePlayer(const Player &player);
    bool saveMatch(const Player &player, const Match &match);
    bool remove(const Player &player);
    bool pin(const Player &player, bool pinned);
    QList<Player> players() const;
    QList<Match> matches(const Player &player) const;
    QString error() const { return m_error; }

  private:
    bool exec(const QString &sql, const QVariantList &values = {});
    QSqlDatabase m_db;
    mutable QString m_error;
};
} // namespace dl
