#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QStringList>
#include <optional>

namespace dl
{

struct Player {
    QString platform, id, name;
    QDateTime synced;
    int count = 0;
    bool pinned = false;
};

struct Member {
    QString name;
    int kills = 0, assists = 0, knocks = 0, headshots = 0, revives = 0;
    double damage = 0, longest = 0;
    int survived = 0;
    QString account, platform;
    bool queryable() const;
};

struct Match {
    QString id, map, mode, type;
    QDateTime played;
    int rank = 0, teams = 0;
    Member self;
    QList<Member> teammates;
    bool custom = false;
    int squadSize() const;
    QString modeLabel() const;
    QString typeLabel() const;
    QString mapLabel() const;
    QByteArray pack() const;
    static std::optional<Match> unpack(const QByteArray &bytes);
};

struct Overview {
    int played = 0, wins = 0, top10 = 0, kills = 0, playDays = 0;
    double damage = 0, peakDamage = 0;
    double average(double n) const { return played ? n / played : 0; }
};

struct Filter {
    enum Result { Any, Win, TopTen, FiveKills, TenKills, NotTopTen };
    int days = 0;
    QString map, perspective, kind;
    int team = 0;
    Result result = Any;
    QString teammate;
    bool accepts(const Match &, const QDateTime &now) const;
};

QStringList platforms();
QString platformLabel(const QString &id);
QString duration(int seconds);
QString mapLabel(const QString &code);
QString formatRank(int rank);
bool acceptableName(const QString &name);
std::optional<Match> parseMatch(const QJsonObject &root, const QString &matchId, const QString &account);
Overview summarize(const QList<Match> &rows);
QByteArray csv(const Player &, const QList<Match> &rows);
QList<Match> exampleMatches(const QDateTime &now);
} // namespace dl
