#include "archive.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QTimeZone>

namespace dl
{
Archive::Archive() : m_db(QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString()))
{
}

Archive::~Archive()
{
    const auto name = m_db.connectionName();
    m_db.close();
    m_db = {};
    QSqlDatabase::removeDatabase(name);
}

bool Archive::exec(const QString &sql, const QVariantList &values)
{
    QSqlQuery query(m_db);
    if (query.prepare(sql)) {
        for (const auto &v : values)
            query.addBindValue(v);
        if (query.exec())
            return true;
    }
    m_error = query.lastError().text();
    return false;
}

bool Archive::open(const QString &path)
{
    if (path != ":memory:" && !QDir().mkpath(QFileInfo(path).absolutePath())) {
        m_error = "无法创建本地存储目录";
        return false;
    }
    m_db.setDatabaseName(path);
    m_db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=3000");
    if (!m_db.open()) {
        m_error = m_db.lastError().text();
        return false;
    }
    return exec("PRAGMA foreign_keys=ON") &&
           exec("CREATE TABLE IF NOT EXISTS player("
                " platform TEXT, account TEXT, name TEXT NOT NULL, synced INTEGER,"
                " pinned INTEGER NOT NULL DEFAULT 0, PRIMARY KEY(platform,account))") &&
           exec(
               "CREATE TABLE IF NOT EXISTS game("
               " platform TEXT, account TEXT, match_id TEXT, played INTEGER, detail BLOB NOT NULL,"
               " PRIMARY KEY(platform,account,match_id),"
               " FOREIGN KEY(platform,account) REFERENCES player(platform,account) ON DELETE CASCADE)") &&
           exec("CREATE INDEX IF NOT EXISTS game_time ON game(platform,account,played DESC)");
}

bool Archive::savePlayer(const Player &p)
{
    return exec("INSERT INTO player(platform,account,name,synced) VALUES(?,?,?,?) "
                "ON CONFLICT(platform,account) DO UPDATE SET name=excluded.name, synced=excluded.synced",
                {p.platform, p.id, p.name, p.synced.toMSecsSinceEpoch()});
}

bool Archive::saveMatch(const Player &p, const Match &m)
{
    return exec("INSERT OR REPLACE INTO game(platform,account,match_id,played,detail) VALUES(?,?,?,?,?)",
                {p.platform, p.id, m.id, m.played.toMSecsSinceEpoch(), m.pack()});
}

bool Archive::remove(const Player &p)
{
    return exec("DELETE FROM player WHERE platform=? AND account=?", {p.platform, p.id});
}

bool Archive::pin(const Player &p, bool pinned)
{
    return exec("UPDATE player SET pinned=? WHERE platform=? AND account=?", {pinned, p.platform, p.id});
}

QList<Player> Archive::players() const
{
    QList<Player> rows;
    QSqlQuery q(m_db);
    if (!q.exec("SELECT p.platform,p.account,p.name,p.synced,count(g.match_id),p.pinned FROM player p "
                "LEFT JOIN game g ON p.platform=g.platform AND p.account=g.account "
                "GROUP BY p.platform,p.account ORDER BY p.pinned DESC,p.synced DESC")) {
        m_error = q.lastError().text();
        return {};
    }
    while (q.next()) {
        rows.append({q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                     QDateTime::fromMSecsSinceEpoch(q.value(3).toLongLong(), QTimeZone::utc()),
                     q.value(4).toInt(), q.value(5).toBool()});
    }
    return rows;
}

QList<Match> Archive::matches(const Player &p) const
{
    QList<Match> rows;
    QSqlQuery q(m_db);
    q.prepare("SELECT detail FROM game WHERE platform=? AND account=? ORDER BY played DESC,match_id");
    q.addBindValue(p.platform);
    q.addBindValue(p.id);
    if (!q.exec()) {
        m_error = q.lastError().text();
        return {};
    }
    while (q.next()) {
        const auto m = Match::unpack(q.value(0).toByteArray());
        if (m)
            rows.append(*m);
    }
    return rows;
}
} // namespace dl
