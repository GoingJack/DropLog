#include "archive.h"
#include "fixture.h"
#include <QtTest>

using namespace dl;

class CoreTests : public QObject
{
    Q_OBJECT
  private slots:
    void parseRoster()
    {
        const auto doc = QJsonDocument::fromJson(testdata::match()).object();
        auto game = parseMatch(doc, "demo-1", "account.sample");
        QVERIFY(game);
        QCOMPARE(game->rank, 1);
        QCOMPARE(game->teams, 2);
        QCOMPARE(game->self.damage, 423.25);
        QCOMPARE(game->self.knocks, 2);
        QCOMPARE(game->self.survived, 1426);
        QCOMPARE(game->teammates.size(), 1);
        QCOMPARE(game->teammates.first().name, "Echo");
        QCOMPARE(game->teammates.first().account, "account.mate");
        QCOMPARE(game->teammates.first().platform, "steam");
        QCOMPARE(game->modeLabel(), "四排 FPP");
        QCOMPARE(game->mapLabel(), "泰戈");
        QCOMPARE(game->typeLabel(), "竞技");
        QCOMPARE(game->played.time().msec(), 125);
        auto copy = Match::unpack(game->pack());
        QVERIFY(copy);
        QCOMPARE(copy->pack(), game->pack());
        auto old =
            Match::unpack(R"({"version":1,"played":1,"id":"legacy","self":{},"team":[{"name":"Echo"}]})");
        QVERIFY(old && old->teammates.first().queryable());
        QVERIFY(old->teammates.first().account.isEmpty());
        old->teammates.first().account = "ai.example";
        QVERIFY(!old->teammates.first().queryable());
        QVERIFY(!parseMatch(doc, "wrong", "account.sample"));
        QVERIFY(!parseMatch(doc, "demo-1", "account.unknown"));
        QVERIFY(!parseMatch({}, "demo-1", "account.sample"));
        QVERIFY(!Match::unpack("{broken"));
        QCOMPARE(mapLabel("Future_Main"), "Future");
    }

    void storage()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto path = dir.filePath("nested/archive.sqlite");
        Player p{"steam", "account.sample", "Alias", QDateTime::currentDateTimeUtc()};
        Player other{"psn", p.id, p.name, p.synced};
        auto rows = exampleMatches(p.synced);
        {
            Archive store;
            QVERIFY(store.open(path));
            QVERIFY(!store.saveMatch(p, rows.first()));
            QVERIFY(store.savePlayer(p));
            QVERIFY(store.savePlayer(other));
            QVERIFY(store.pin(p, true));
            QVERIFY(store.saveMatch(p, rows.first()));
            QVERIFY(store.saveMatch(other, rows.first()));
            for (const auto &m : rows)
                QVERIFY(store.saveMatch(p, m));
            p.name = "Renamed";
            QVERIFY(store.savePlayer(p));
            QCOMPARE(store.players().size(), 2);
            QCOMPARE(store.players().first().name, p.name);
            QVERIFY(store.players().first().pinned);
            QCOMPARE(store.players().first().count, rows.size());
        }
        {
            Archive store;
            QVERIFY(store.open(path));
            QCOMPARE(store.matches(p).size(), rows.size());
            QCOMPARE(store.matches(p).first().id, rows.first().id);
            QVERIFY(store.remove(p));
            QVERIFY(store.matches(p).empty());
            QCOMPARE(store.matches(other).size(), 1);
        }
    }

    void filtersAndStats()
    {
        const auto now = QDateTime::currentDateTimeUtc();
        auto list = exampleMatches(now);
        Filter f;
        f.team = 4;
        f.map = "艾伦格";
        f.perspective = "TPP";
        f.kind = "普通";
        f.days = 14;
        QVERIFY(f.accepts(list[0], now));
        QVERIFY(!f.accepts(list[1], now));
        QVERIFY(!f.accepts(list[0], now.addDays(15)));
        f.teammate = "Drift-42";
        f.result = Filter::FiveKills;
        QVERIFY(f.accepts(list[0], now));
        f.result = Filter::TenKills;
        QVERIFY(!f.accepts(list[0], now));
        f.result = Filter::Win;
        f.teammate = "NotATeammate";
        QVERIFY(!f.accepts(list[0], now));
        QVERIFY(Filter{}.accepts(list[0], now.addDays(30)));
        list[2].rank = 0;
        const auto summary = summarize(list.mid(0, 3));
        QCOMPARE(summary.played, 3);
        QCOMPARE(summary.wins, 1);
        QCOMPARE(summary.top10, 2);
        QCOMPARE(summary.damage, list[0].self.damage + list[1].self.damage + list[2].self.damage);
        QCOMPARE(Overview{}.average(8), 0.0);
        QCOMPARE(duration(367), "06:07");
        QCOMPARE(formatRank(0), "—");
    }

    void inputAndExport()
    {
        QVERIFY(acceptableName("A-b_c"));
        QVERIFY(!acceptableName("  "));
        QVERIFY(!acceptableName("aa,bb"));
        QVERIFY(!acceptableName("a\nb"));
        auto g = exampleMatches(QDateTime::currentDateTimeUtc()).first();
        g.self.name = " =SUM(2,3)\"";
        const auto bytes = csv(Player{"steam", "a", "b", {}}, {g});
        QVERIFY(bytes.startsWith(QByteArray::fromHex("efbbbf")));
        QVERIFY(bytes.contains("\"' =SUM(2,3)\"\"\""));
        QVERIFY(bytes.contains("example-1"));
        const auto iso = QRegularExpression("[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9:.+Z-]+")
                             .match(QString::fromUtf8(bytes))
                             .captured();
        const auto timestamp = QDateTime::fromString(iso, Qt::ISODateWithMs);
        QVERIFY(timestamp.isValid());
        QVERIFY(timestamp.timeSpec() != Qt::LocalTime);
        QCOMPARE(timestamp.toMSecsSinceEpoch(), g.played.toMSecsSinceEpoch());
        QCOMPARE(bytes.count("\r\n"), 2);
    }
};

QTEST_GUILESS_MAIN(CoreTests)
#include "test_core.moc"
