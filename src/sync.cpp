#include "sync.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QRegularExpression>

namespace dl
{
namespace
{
constexpr int parallel = 3;
constexpr auto origin = "https://api.pubg.com/shards/";
constexpr qint64 maxDocument = 12 * 1024 * 1024;

bool validId(const QString &id)
{
    static const QRegularExpression pattern(R"(^[A-Za-z0-9_-]+(?:\.[A-Za-z0-9_-]+)*$)");
    return id.size() <= 160 && pattern.match(id).hasMatch();
}

QNetworkRequest makeRequest(const QUrl &url)
{
    QNetworkRequest req(url);
    req.setRawHeader("Accept", "application/vnd.api+json");
    req.setRawHeader("User-Agent", "DropLog/" DROPLOG_VERSION " (Qt desktop match history)");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    req.setTransferTimeout(18000);
    return req;
}

QString problemText(int status, QNetworkReply::NetworkError error)
{
    if (status == 401)
        return "API Key 无效或已失效，请在密钥设置中更新。";
    if (status == 403)
        return "访问被拒绝 (403)，请检查密钥权限或尝试直连。";
    if (status == 404)
        return "找不到玩家，请核对平台和游戏内昵称（区分大小写）。";
    if (status == 429)
        return "已达到 API 频率限制，请稍后再试。";
    if (status >= 500)
        return "官方服务暂时不可用，请稍后再试。";
    if (status >= 300 && status < 400)
        return "接口返回了重定向，为保护密钥已停止。";
    if (status >= 400)
        return QString("请求失败 (HTTP %1)，请检查输入。").arg(status);
    if (error == QNetworkReply::SslHandshakeFailedError)
        return "TLS 连接失败，请检查系统时间和证书。";
    if (error == QNetworkReply::TimeoutError || error == QNetworkReply::OperationCanceledError)
        return "请求超时，请检查网络或代理设置。";
    return "无法连接 PUBG API，请检查网络或尝试切换直连。";
}
} // namespace

Sync::Sync(Archive &archive, QNetworkAccessManager &network, QObject *parent)
    : QObject(parent), m_archive(archive), m_net(network)
{
}

Sync::~Sync()
{
    blockSignals(true);
    cancel();
}

void Sync::start(const QString &platform, const QString &name, const QByteArray &key,
                 const QString &account)
{
    cancel();
    m_running = true;
    m_total = m_saved = m_failed = m_cached = 0;
    const auto nick = name.trimmed();
    if (!platforms().contains(platform) || (!account.isEmpty() && !validId(account)) ||
        !acceptableName(nick)) {
        stop("请输入一个有效的游戏内昵称。", true);
        return;
    }
    if (key.trimmed().isEmpty() || key.contains('\n') || key.contains('\r')) {
        stop("请先设置有效的 API Key。", true);
        return;
    }
    const auto wait = m_reset - QDateTime::currentSecsSinceEpoch();
    if (wait > 0) {
        stop(QString("已达到 API 调用上限，%1 秒后重试。").arg(wait), true);
        return;
    }
    m_player = {platform, account, nick, {}};
    QByteArray url = QByteArray(origin) + platform.toLatin1() + "/players";
    if (account.isEmpty())
        url += "?filter%5BplayerNames%5D=" + QUrl::toPercentEncoding(nick);
    else
        url += "/" + account.toLatin1();
    auto req = makeRequest(QUrl::fromEncoded(url));
    req.setRawHeader("Authorization", "Bearer " + key.trimmed());
    request(req, {});
}

void Sync::request(const QNetworkRequest &req, const Job &job)
{
    auto *reply = m_net.get(req);
    m_replies.insert(reply);
    connect(reply, &QNetworkReply::readyRead, this, [reply] {
        if (reply->bytesAvailable() > maxDocument)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, job] {
        m_replies.remove(reply);
        reply->deleteLater();
        const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto error = reply->error();
        const bool ok =
            error == QNetworkReply::NoError && status == 200 && reply->bytesAvailable() <= maxDocument;
        const auto doc = ok ? QJsonDocument::fromJson(reply->readAll()).object() : QJsonObject();
        if (job.id.isEmpty()) {
            if (status == 429 || reply->rawHeader("X-RateLimit-Remaining") == "0") {
                const auto now = QDateTime::currentSecsSinceEpoch();
                const auto reset = reply->rawHeader("X-RateLimit-Reset").toLongLong();
                m_reset = reset > now && reset <= now + 3600 ? reset : now + 60;
            }
            if (!ok)
                stop(problemText(status, error), true);
            else
                receiveProfile(doc);
            return;
        }
        if (!ok && (status >= 500 || status == 0) && job.attempt == 0) {
            m_pending.enqueue({job.id, 1});
        } else {
            const auto parsed = parseMatch(doc, job.id, m_player.id);
            if (!parsed)
                ++m_failed;
            else if (!m_archive.saveMatch(m_player, *parsed)) {
                stop("本地存档写入失败：" + m_archive.error(), true);
                return;
            } else
                ++m_saved;
            emit progress(m_saved + m_failed + m_cached, m_total);
        }
        pump();
    });
}

void Sync::receiveProfile(const QJsonObject &doc)
{
    auto data = doc["data"];
    if (data.isArray()) {
        const auto entries = data.toArray();
        if (entries.isEmpty()) {
            stop(problemText(404, QNetworkReply::NoError), true);
            return;
        }
        data = entries.first();
    }
    const auto obj = data.toObject();
    const auto playerId = obj["id"].toString();
    const auto nick = obj["attributes"].toObject()["name"].toString();
    const auto refs = obj["relationships"].toObject()["matches"].toObject().value("data");
    if (!validId(playerId) || (!m_player.id.isEmpty() && playerId != m_player.id) ||
        !acceptableName(nick) || !refs.isArray()) {
        stop("官方返回的玩家数据不完整，请稍后重试。", true);
        return;
    }
    m_player.id = playerId;
    m_player.name = nick;
    m_player.synced = QDateTime::currentDateTimeUtc();
    if (!m_archive.savePlayer(m_player)) {
        stop("无法保存玩家档案：" + m_archive.error(), true);
        return;
    }
    QSet<QString> known, seen;
    for (const auto &m : m_archive.matches(m_player))
        known.insert(m.id);
    const auto array = refs.toArray();
    for (const auto &ref : array) {
        const auto id = ref.toObject()["id"].toString();
        if (seen.contains(id))
            continue;
        seen.insert(id);
        if (!validId(id))
            ++m_failed;
        else if (known.contains(id))
            ++m_cached;
        else
            m_pending.enqueue({id});
    }
    m_total = int(seen.size());
    emit identified(m_player, m_total);
    emit progress(m_cached + m_failed, m_total);
    pump();
}

void Sync::pump()
{
    if (!m_running)
        return;
    while (!m_pending.empty() && m_replies.size() < parallel) {
        const auto job = m_pending.dequeue();
        // Match detail is public. Never attach the personal bearer token.
        request(makeRequest(QUrl(origin + m_player.platform + "/matches/" + job.id)), job);
    }
    if (!m_replies.empty())
        return;
    if (!m_total)
        stop("近 14 天没有可查询的对局，已保留本地记录。", false);
    else if (m_failed)
        stop(QString("已更新 %1 场，%2 场暂未获取。刷新可重试。").arg(m_saved).arg(m_failed), true);
    else
        stop(QString("已同步 %1 场 · 新增 %2 场 · 复用 %3 场").arg(m_total).arg(m_saved).arg(m_cached),
             false);
}

void Sync::cancel()
{
    if (m_running)
        stop("已停止同步，已下载的对局已保留。", false);
}

void Sync::stop(const QString &message, bool problem)
{
    m_running = false;
    m_pending.clear();
    const auto outstanding = m_replies;
    m_replies.clear();
    for (auto *reply : outstanding) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    emit finished(message, problem);
}
} // namespace dl
