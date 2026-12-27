#include "sync.h"
#include "fixture.h"

#include <QNetworkReply>
#include <QtTest>
#include <cstring>

using namespace dl;

namespace
{
struct Response {
    int status;
    QByteArray content;
    int delay = 1;
};

class Reply final : public QNetworkReply
{
  public:
    Reply(const QNetworkRequest &req, const Response &r, QObject *parent)
        : QNetworkReply(parent), body(r.content)
    {
        setRequest(req);
        setUrl(req.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, r.status);
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        QTimer::singleShot(r.delay, this, [this] {
            if (isFinished())
                return;
            setFinished(true);
            emit readyRead();
            emit finished();
        });
    }
    void abort() override
    {
        if (isFinished())
            return;
        setError(OperationCanceledError, "cancelled");
        setFinished(true);
        emit finished();
    }
    qint64 bytesAvailable() const override { return body.size() + QNetworkReply::bytesAvailable(); }

  protected:
    qint64 readData(char *dst, qint64 length) override
    {
        if (body.isEmpty())
            return -1;
        const auto n = std::min<qint64>(length, body.size());
        std::memcpy(dst, body.constData(), size_t(n));
        body.remove(0, n);
        return n;
    }

  private:
    QByteArray body;
};

class Network final : public QNetworkAccessManager
{
  public:
    QList<QNetworkRequest> seen;
    QList<Response> script;
    int active = 0, peak = 0;

  protected:
    QNetworkReply *createRequest(Operation, const QNetworkRequest &req, QIODevice *) override
    {
        seen.append(req);
        auto *response = new Reply(req, script.empty() ? Response{500, {}} : script.takeFirst(), this);
        ++active;
        peak = qMax(active, peak);
        connect(response, &QNetworkReply::finished, this, [this] { --active; });
        return response;
    }
};
} // namespace

class SyncTests : public QObject
{
    Q_OBJECT
  private slots:
    void requestAndRefresh()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        Network net;
        net.script = {
            {200, testdata::profile()}, {200, testdata::match()}, {200, testdata::match("demo-2")}};
        Sync sync(archive, net);
        QSignalSpy done(&sync, &Sync::finished);
        sync.start("steam", "Alias+？", "unit-test-only");
        QTRY_COMPARE(done.size(), 1);
        QVERIFY(!done.first()[1].toBool());
        QCOMPARE(net.seen.size(), 3);
        QVERIFY(net.seen[0].url().toEncoded().contains("Alias%2B%EF%BC%9F"));
        QCOMPARE(net.seen[0].rawHeader("Authorization"), "Bearer unit-test-only");
        for (int i = 0; i < net.seen.size(); ++i) {
            auto req = net.seen.at(i);
            QCOMPARE(req.url().scheme(), "https");
            QCOMPARE(req.url().host(), "api.pubg.com");
            QCOMPARE(req.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt(),
                     int(QNetworkRequest::ManualRedirectPolicy));
            if (i)
                QVERIFY(!req.hasRawHeader("Authorization"));
        }
        QCOMPARE(archive.players().first().count, 2);
        auto profile = testdata::profile().replace("Alias", "Renamed");
        const QJsonValue entry = QJsonDocument::fromJson(profile).object()["data"].toArray().at(0);
        net.script = {{200, QJsonDocument(QJsonObject{{"data", entry}}).toJson()}};
        sync.start("steam", "Alias", "unit-test-only", "account.sample");
        QTRY_COMPARE(done.size(), 2);
        QCOMPARE(net.seen.size(), 4);
        QCOMPARE(net.seen.last().url().path(), "/shards/steam/players/account.sample");
        QCOMPARE(archive.players().first().name, "Renamed");
        QCOMPARE(archive.players().first().count, 2);
    }

    void failures_data()
    {
        QTest::addColumn<int>("status");
        QTest::addColumn<QByteArray>("response");
        QTest::addColumn<QString>("hint");
        QTest::newRow("denied") << 403 << QByteArray() << QString("403");
        QTest::newRow("no auth") << 401 << QByteArray() << QString("API Key");
        QTest::newRow("not found") << 404 << QByteArray() << QString("找不到");
        QTest::newRow("redirect") << 302 << QByteArray() << QString("重定向");
        QTest::newRow("rate limit") << 429 << QByteArray() << QString("限制");
        QTest::newRow("bad response") << 200 << QByteArray("not json") << QString("不完整");
        QTest::newRow("no match") << 200 << QByteArray("{\"data\":[]}") << QString("找不到");
        QTest::newRow("service") << 502 << QByteArray() << QString("暂时");
    }

    void failures()
    {
        QFETCH(int, status);
        QFETCH(QByteArray, response);
        QFETCH(QString, hint);
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        Network net;
        net.script = {{status, response}};
        Sync sync(archive, net);
        QSignalSpy done(&sync, &Sync::finished);
        sync.start("steam", "Alias", "private-test");
        QTRY_COMPARE(done.size(), 1);
        QVERIFY(done.first()[1].toBool());
        QVERIFY(done.first()[0].toString().contains(hint));
        QVERIFY(!done.first()[0].toString().contains("private-test"));
        QVERIFY(archive.players().empty());
        if (status == 429) {
            sync.start("steam", "Alias", "private-test");
            QCOMPARE(net.seen.size(), 1);
            QCOMPARE(done.size(), 2);
        }
    }

    void noRecentGamesKeepsArchive()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        const Player p{"steam", "account.sample", "Alias", QDateTime::currentDateTimeUtc()};
        QVERIFY(archive.savePlayer(p));
        QVERIFY(archive.saveMatch(p, exampleMatches(p.synced.addDays(-40)).first()));
        Network net;
        net.script = {
            {200,
             R"({"data":[{"id":"account.sample","attributes":{"name":"Alias"},"relationships":{"matches":{"data":[]}}}]})"}};
        Sync sync(archive, net);
        QSignalSpy done(&sync, &Sync::finished);
        sync.start("steam", "Alias", "test");
        QTRY_COMPARE(done.size(), 1);
        QVERIFY(!done.first()[1].toBool());
        QCOMPARE(net.seen.size(), 1);
        QCOMPARE(archive.matches(p).size(), 1);
    }

    void transientAndPartial()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        Network net;
        net.script = {{200, testdata::profile()}, {502, {}}, {404, {}}, {200, testdata::match()}};
        Sync sync(archive, net);
        QSignalSpy done(&sync, &Sync::finished);
        sync.start("steam", "Alias", "test");
        QTRY_COMPARE(done.size(), 1);
        QVERIFY(done.first()[1].toBool());
        QCOMPARE(archive.players().first().count, 1);
        net.script = {{200, testdata::profile()}, {200, testdata::match("demo-2")}};
        sync.start("steam", "Alias", "test");
        QTRY_COMPARE(done.size(), 2);
        QVERIFY(!done.last()[1].toBool());
        QCOMPARE(archive.players().first().count, 2);
        QCOMPARE(net.seen.size(), 6);
    }

    void cancellationAndConcurrency()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        Network net;
        auto p = testdata::profile().replace(
            "{\"id\":\"demo-2\"}", "{\"id\":\"demo-2\"},{\"id\":\"demo-3\"},{\"id\":\"demo-4\"}");
        net.script = {{200, p}, {200, {}, 600}, {200, {}, 600}, {200, {}, 600}};
        Sync sync(archive, net);
        QSignalSpy done(&sync, &Sync::finished);
        sync.start("steam", "Alias", "test");
        QTRY_COMPARE(net.seen.size(), 4);
        QCOMPARE(net.peak, 3);
        sync.cancel();
        QVERIFY(!sync.running());
        QCOMPARE(net.active, 0);
        QCOMPARE(done.size(), 1);
        QCOMPARE(archive.players().first().count, 0);
        sync.start("invalid", "Alias", "test");
        sync.start("steam", "Alias", "test\nmalformed");
        QCOMPARE(net.seen.size(), 4);
        QCOMPARE(done.size(), 3);
    }
};
QTEST_GUILESS_MAIN(SyncTests)
#include "test_sync.moc"
