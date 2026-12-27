#include "records.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <QTimeZone>
#include <algorithm>
#include <cmath>

namespace dl
{
namespace
{
struct MapInfo {
    const char *id, *zh, *en;
};
constexpr MapInfo maps[] = {
    {"Baltic_Main", "艾伦格", "Erangel"},    {"Erangel_Main", "艾伦格", "Erangel"},
    {"Desert_Main", "米拉玛", "Miramar"},    {"Savage_Main", "萨诺", "Sanhok"},
    {"DihorOtok_Main", "维寒迪", "Vikendi"}, {"Summerland_Main", "卡拉金", "Karakin"},
    {"Chimera_Main", "帕拉莫", "Paramo"},    {"Heaven_Main", "褐湾", "Haven"},
    {"Tiger_Main", "泰戈", "Taego"},         {"Kiki_Main", "帝斯顿", "Deston"},
    {"Neon_Main", "荣都", "Rondo"},          {"Range_Main", "训练场", "Camp Jackal"}};

Member member(const QJsonObject &s)
{
    return {
        s["name"].toString(),        s["kills"].toInt(),          s["assists"].toInt(),
        s["DBNOs"].toInt(),          s["headshotKills"].toInt(),  s["revives"].toInt(),
        s["damageDealt"].toDouble(), s["longestKill"].toDouble(), qRound(s["timeSurvived"].toDouble()),
        s["playerId"].toString(),    s["shardId"].toString()};
}

QJsonObject packMember(const Member &m)
{
    return {{"name", m.name},
            {"playerId", m.account},
            {"shardId", m.platform},
            {"kills", m.kills},
            {"assists", m.assists},
            {"DBNOs", m.knocks},
            {"headshotKills", m.headshots},
            {"revives", m.revives},
            {"damageDealt", m.damage},
            {"longestKill", m.longest},
            {"timeSurvived", m.survived}};
}

QString cell(QString s)
{
    // CSV quoting alone doesn't prevent spreadsheet formula evaluation.
    const auto trimmed = s.trimmed();
    if ((!trimmed.isEmpty() && QString("=+-@＝＋－＠").contains(trimmed.front())) || s.startsWith('\t') ||
        s.startsWith('\n') || s.startsWith('\r'))
        s.prepend('\'');
    return '"' + s.replace('"', "\"\"") + '"';
}
} // namespace

QStringList platforms()
{
    return {"steam", "kakao", "xbox", "psn"};
}

QString platformLabel(const QString &id)
{
    if (id == "steam")
        return "Steam";
    if (id == "kakao")
        return "Kakao";
    if (id == "xbox")
        return "Xbox";
    if (id == "psn")
        return "PlayStation";
    return id;
}

QString mapLabel(const QString &code)
{
    for (const auto &map : maps)
        if (code == map.id)
            return QString::fromUtf8(map.zh);
    return code.isEmpty() ? QString("未知地图") : code.section('_', 0, 0);
}

QString Match::mapLabel() const
{
    return dl::mapLabel(map);
}

QString duration(int seconds)
{
    return QString("%1:%2").arg(seconds / 60, 2, 10, QChar('0')).arg(seconds % 60, 2, 10, QChar('0'));
}

QString formatRank(int rank)
{
    return rank > 0 ? "#" + QString::number(rank) : QString("—");
}

bool acceptableName(const QString &name)
{
    static const QRegularExpression bad("[\\p{Cc}\\p{Cf},]");
    return !name.trimmed().isEmpty() && name.size() <= 64 && !name.contains(bad);
}

bool Member::queryable() const
{
    // Old archives contain only names. Never turn a known bot into a player search.
    return acceptableName(name) && !account.startsWith("ai.", Qt::CaseInsensitive);
}

int Match::squadSize() const
{
    if (mode.contains("solo"))
        return 1;
    if (mode.contains("duo"))
        return 2;
    if (mode.contains("squad"))
        return 4;
    return 0;
}

QString Match::modeLabel() const
{
    const int size = squadSize();
    if (!size)
        return mode.isEmpty() ? QString("未知模式") : mode.toUpper();
    const QString group = size == 1 ? "单排" : size == 2 ? "双排" : "四排";
    return group + (mode.contains("fpp") ? " FPP" : " TPP");
}

QString Match::typeLabel() const
{
    if (custom || type == "custom")
        return "自定义";
    if (type == "competitive" || type == "ranked")
        return "竞技";
    if (type == "official" || type == "normal")
        return "普通";
    if (type == "casual")
        return "休闲";
    if (type == "arcade")
        return "街机";
    if (type == "training")
        return "训练";
    return type.isEmpty() ? QString("其他") : type;
}

bool Filter::accepts(const Match &m, const QDateTime &now) const
{
    if (days && m.played < now.addSecs(-qint64(days) * 86400))
        return false;
    if (!map.isEmpty() && map != m.mapLabel())
        return false;
    if (!kind.isEmpty() && kind != m.typeLabel())
        return false;
    if (team && team != m.squadSize())
        return false;
    if (result == Win && m.rank != 1)
        return false;
    if (result == TopTen && (m.rank <= 0 || m.rank > 10))
        return false;
    if (result == NotTopTen && m.rank <= 10)
        return false;
    if (result == FiveKills && m.self.kills < 5)
        return false;
    if (result == TenKills && m.self.kills < 10)
        return false;
    if (!teammate.isEmpty() && std::none_of(m.teammates.cbegin(), m.teammates.cend(),
                                            [this](const Member &mate) { return mate.name == teammate; }))
        return false;
    return perspective.isEmpty() || m.modeLabel().endsWith(perspective);
}

Overview summarize(const QList<Match> &rows)
{
    Overview stats;
    QSet<QDate> days;
    for (const Match &m : rows) {
        ++stats.played;
        stats.wins += m.rank == 1;
        stats.top10 += m.rank > 0 && m.rank <= 10;
        stats.kills += m.self.kills;
        stats.damage += m.self.damage;
        stats.peakDamage = qMax(stats.peakDamage, m.self.damage);
        days.insert(m.played.toLocalTime().date());
    }
    stats.playDays = int(days.size());
    return stats;
}

std::optional<Match> parseMatch(const QJsonObject &root, const QString &matchId, const QString &account)
{
    const auto data = root["data"].toObject();
    if (account.isEmpty() || data["id"].toString() != matchId || matchId.isEmpty())
        return {};
    const auto a = data["attributes"].toObject();
    Match m;
    m.id = matchId;
    m.played = QDateTime::fromString(a["createdAt"].toString(), Qt::ISODate).toUTC();
    if (!m.played.isValid())
        return {};
    m.map = a["mapName"].toString();
    m.mode = a["gameMode"].toString();
    m.type = a["matchType"].toString();
    m.custom = a["isCustomMatch"].toBool();

    // The participant resource ID is distinct from the player's account ID.
    QHash<QString, QJsonObject> participants;
    QList<QJsonObject> rosters;
    QString selfId;
    const auto included = root["included"].toArray();
    for (const auto &item : included) {
        const auto o = item.toObject();
        const auto id = o["id"].toString();
        if (o["type"] == "participant") {
            const auto attributes = o["attributes"].toObject();
            auto stats = attributes["stats"].toObject();
            stats["shardId"] = attributes["shardId"].toString();
            participants.insert(id, stats);
            if (stats["playerId"].toString() == account)
                selfId = id;
        } else if (o["type"] == "roster") {
            rosters.push_back(o);
        }
    }
    if (selfId.isEmpty())
        return {};
    const auto self = participants.value(selfId);
    m.self = member(self);
    m.rank = self["winPlace"].toInt();
    m.teams = int(rosters.size());
    for (const auto &roster : rosters) {
        const auto refs = roster["relationships"].toObject()["participants"].toObject()["data"].toArray();
        QStringList ids;
        for (const auto &ref : refs)
            ids.append(ref.toObject()["id"].toString());
        if (!ids.contains(selfId))
            continue;
        if (m.rank <= 0)
            m.rank = roster["attributes"].toObject()["stats"].toObject()["rank"].toInt();
        for (const auto &id : ids)
            if (id != selfId && participants.contains(id))
                m.teammates.append(member(participants.value(id)));
        break;
    }
    return m;
}

QByteArray Match::pack() const
{
    QJsonArray team;
    for (const auto &p : teammates)
        team.append(packMember(p));
    return QJsonDocument(QJsonObject{{"version", 1},
                                     {"id", id},
                                     {"map", map},
                                     {"mode", mode},
                                     {"type", type},
                                     {"custom", custom},
                                     {"rank", rank},
                                     {"teams", teams},
                                     {"played", played.toMSecsSinceEpoch()},
                                     {"self", packMember(self)},
                                     {"team", team}})
        .toJson(QJsonDocument::Compact);
}

std::optional<Match> Match::unpack(const QByteArray &bytes)
{
    const auto o = QJsonDocument::fromJson(bytes).object();
    if (o["version"].toInt() != 1 || o["id"].toString().isEmpty() || !o["self"].isObject() ||
        !o["played"].isDouble())
        return {};
    Match m;
    m.id = o["id"].toString();
    m.map = o["map"].toString();
    m.mode = o["mode"].toString();
    m.type = o["type"].toString();
    m.custom = o["custom"].toBool();
    m.rank = o["rank"].toInt();
    m.teams = o["teams"].toInt();
    m.played = QDateTime::fromMSecsSinceEpoch(o["played"].toInteger(), QTimeZone::utc());
    m.self = member(o["self"].toObject());
    const auto team = o["team"].toArray();
    for (const auto &p : team)
        m.teammates.append(member(p.toObject()));
    return m;
}

QByteArray csv(const Player &p, const QList<Match> &rows)
{
    QByteArray bytes = QByteArray::fromHex("efbbbf");
    bytes += QString("平台,昵称,开局时间（含时区）,地图,类型,模式,排名,队伍数,击杀,助攻,伤害,击倒,"
                     "爆头击杀,救援,最远击杀（米）,生存（秒）,对局 ID\r\n")
                 .toUtf8();
    for (const auto &m : rows) {
        const auto &s = m.self;
        // Qt::LocalTime omits the UTC offset in ISODate, so pin it for this specific match.
        const auto local = m.played.toLocalTime();
        const auto timestamp = local.toOffsetFromUtc(local.offsetFromUtc()).toString(Qt::ISODateWithMs);
        const QStringList row = {cell(platformLabel(p.platform)),
                                 cell(s.name.isEmpty() ? p.name : s.name),
                                 cell(timestamp),
                                 cell(m.mapLabel()),
                                 cell(m.typeLabel()),
                                 cell(m.modeLabel()),
                                 m.rank ? QString::number(m.rank) : QString(),
                                 m.teams ? QString::number(m.teams) : QString(),
                                 QString::number(s.kills),
                                 QString::number(s.assists),
                                 QString::number(s.damage, 'f', 2),
                                 QString::number(s.knocks),
                                 QString::number(s.headshots),
                                 QString::number(s.revives),
                                 QString::number(s.longest, 'f', 1),
                                 QString::number(s.survived),
                                 cell(m.id)};
        bytes += row.join(',').toUtf8() + "\r\n";
    }
    return bytes;
}

QList<Match> exampleMatches(const QDateTime &now)
{
    const QStringList locations{"Baltic_Main",    "Tiger_Main",   "Desert_Main",
                                "DihorOtok_Main", "Neon_Main",    "Savage_Main",
                                "Kiki_Main",      "Chimera_Main", "Summerland_Main"};
    const QStringList modes{"squad", "duo-fpp", "squad-fpp", "solo", "duo", "squad"};
    const QStringList names{"Northwind", "Akari_7", "Drift-42", "Oakley"};
    const int positions[] = {1, 7, 15, 21, 3, 8, 11, 24, 17, 2, 4, 12, 6, 32, 5, 9};
    const int scores[] = {8, 2, 0, 3, 5, 2, 1, 4, 1, 7, 5, 1, 3, 0, 2, 4, 6, 1,
                          0, 4, 2, 7, 0, 3, 5, 1, 2, 1, 0, 6, 3, 2, 5, 2, 3, 0};
    QList<Match> rows;
    for (int i = 0; i < 36; ++i) {
        Match m;
        m.id = QString("example-%1").arg(i + 1);
        m.played = now.addSecs(-3600 - (i % 4) * 1980 - (i / 4) * 99540);
        m.map = locations.at(i % locations.size());
        m.mode = modes.at(i % modes.size());
        m.type = (i % 6 == 2 || i % 6 == 5) ? "competitive" : "official";
        m.teams = 100 / m.squadSize();
        m.rank = std::min(m.teams, positions[i % 16]);
        for (int j = 0; j < m.squadSize(); ++j) {
            int n = i * 13 + j * 7;
            int kills = !j ? scores[i] : (n * 11 + i / 3) % 8;
            double damage = kills * 88.5 + (n * 113 + 138) % 185;
            Member s{names[j],           kills, (n + 3) % 4, kills + (n % 3),
                     kills / 3,          n % 3, damage,      kills ? 186.4 + (n % 97) : 0,
                     1712 - m.rank * 42, {},    {}};
            if (j == 0)
                m.self = s;
            else
                m.teammates.append(s);
        }
        rows.append(m);
    }
    return rows;
}
} // namespace dl
