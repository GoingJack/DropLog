#include "art.h"
#include "window.h"

#include <QNetworkProxyFactory>
#include <QScrollBar>
#include <QtTest>

using namespace dl;
namespace
{
void capture(Window &window, const QString &name)
{
    const auto folder = qEnvironmentVariable("DROPLOG_SCREENSHOTS");
    if (folder.isEmpty())
        return;
    QVERIFY(QDir().mkpath(folder));
    QTest::qWait(150);
    QVERIFY(window.grab().save(QDir(folder).filePath(name + ".png")));
}
} // namespace

class GuiTests : public QObject
{
    Q_OBJECT
  private slots:
    void initTestCase()
    {
        styleApp();
        QNetworkProxyFactory::setUseSystemConfiguration(true);
    }

    void dashboard()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        Window window(archive);
        window.resize(1380, 846);
        window.show();
        QTest::qWait(120);
        QCOMPARE(window.rows().size(), 36);
        QVERIFY(archive.players().empty());
        auto *table = window.findChild<QTableView *>("games");
        QVERIFY(table);
        capture(window, "overview");
        auto *mates = window.findChild<QListWidget *>("squad");
        auto *outcome = window.findChild<QComboBox *>("result");
        QVERIFY(mates && outcome);
        QCOMPARE(mates->count(), 3);
        mates->setCurrentRow(1);
        QVERIFY(window.rows().size() > 0 && window.rows().size() < 36);
        outcome->setCurrentIndex(1);
        QVERIFY(!window.rows().empty());
        for (const auto &m : window.rows())
            QCOMPARE(m.rank, 1);
        window.findChild<QPushButton *>("resetFilters")->click();
        QCOMPARE(window.rows().size(), 36);
        const auto iconPath = qEnvironmentVariable("DROPLOG_GENERATE_ICON");
        if (!iconPath.isEmpty())
            QVERIFY(art::mark(256).save(iconPath, "ICO"));
        auto *search = window.findChild<QLineEdit *>("nickname");
        auto *map = window.findChild<QComboBox *>("map");
        auto *perspective = window.findChild<QComboBox *>("camera");
        QVERIFY(map && perspective && search);
        map->setCurrentText("泰戈");
        QVERIFY(!window.rows().empty());
        for (const auto &m : window.rows())
            QCOMPARE(m.mapLabel(), "泰戈");
        map->setCurrentIndex(0);
        perspective->setCurrentText("FPP");
        for (const auto &m : window.rows())
            QVERIFY(m.mode.endsWith("fpp"));
        window.findChild<QPushButton *>("resetFilters")->click();
        QCOMPARE(window.rows().size(), 36);
        table->sortByColumn(HistoryModel::Kills, Qt::DescendingOrder);
        QTest::qWait(30);
        for (int i = 1; i < window.rows().size(); ++i)
            QVERIFY(window.rows()[i - 1].self.kills >= window.rows()[i].self.kills);
        window.resize(940, 610);
        QTest::qWait(90);
        capture(window, "compact");
        QVERIFY(!table->horizontalScrollBar()->isVisible());
        QCOMPARE(table->horizontalScrollBar()->maximum(), 0);
        auto *pick = window.findChild<QComboBox *>("days");
        QVERIFY(window.rect().contains(pick->mapTo(&window, pick->rect().topRight())));
        QTest::keyClick(&window, Qt::Key_K, Qt::ControlModifier);
        QTRY_VERIFY(search->hasFocus());
        QTest::keyClicks(search, "Name");
        QTimer::singleShot(100, &window, [] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            auto *field = dialog->findChild<QLineEdit *>("apiKey");
            dialog->reject();
            QVERIFY(field);
            QCOMPARE(field->echoMode(), QLineEdit::Password);
        });
        QTest::keyClick(search, Qt::Key_Return);
        QVERIFY(archive.players().empty());
    }

    void offline()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        auto when = QDateTime::currentDateTimeUtc();
        const Player p{"steam", "a", "Delta", when};
        const Player other{"kakao", "b", "Another", when.addSecs(-100)};
        QVERIFY(archive.savePlayer(p));
        QVERIFY(archive.savePlayer(other));
        for (const auto &m : exampleMatches(when))
            QVERIFY(archive.saveMatch(p, m));
        Window window(archive);
        window.show();
        QTest::qWait(100);
        auto *list = window.findChild<QListWidget *>("profiles");
        QCOMPARE(window.rows().size(), 36);
        list->setCurrentRow(1);
        QCOMPARE(window.rows().size(), 0);
        list->setCurrentRow(0);
        QCOMPARE(window.rows().size(), 36);
        auto *days = window.findChild<QComboBox *>("days");
        days->setCurrentIndex(1);
        QCOMPARE(window.rows().size(), 4);
        window.showExample();
        QCOMPARE(window.rows().size(), 36);
        QCOMPARE(archive.players().size(), 2);
    }

    // Opt-in only. No account, real API response or key belongs in a fixture.
    void live()
    {
        const auto name = qEnvironmentVariable("DROPLOG_LIVE_PLAYER");
        const auto key = qgetenv("PUBG_API_KEY");
        if (name.isEmpty() || key.isEmpty())
            QSKIP("No live player/key supplied");
        const auto folder = qEnvironmentVariable("DROPLOG_LIVE_DIR");
        Archive archive;
        QVERIFY(archive.open(folder.isEmpty() ? QString(":memory:")
                                              : QDir(folder).filePath("history.sqlite")));
        Window window(archive, key);
        window.resize(1380, 846);
        window.show();
        QSignalSpy done(&window, &Window::syncComplete);
        window.lookup("steam", name);
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 240000);
        qInfo().noquote() << done.first()[0].toString();
        capture(window, "live");
        const auto &rows = window.rows();
        const auto stats = summarize(rows);
        qInfo() << "Count, wins, top ten, kills, total damage" << stats.played << stats.wins
                << stats.top10 << stats.kills << stats.damage;
        QSet<QString> ids;
        for (int i = 0; i < rows.size(); ++i) {
            const auto &game = rows.at(i);
            QVERIFY(!ids.contains(game.id));
            ids.insert(game.id);
            QVERIFY(game.played.isValid());
            if (i > 0)
                QVERIFY(game.played <= rows.at(i - 1).played);
            if (i < 3)
                qInfo() << game.played.toLocalTime() << game.map << game.rank << game.self.kills
                        << game.self.assists << game.self.damage << game.teammates.size();
        }
        QVERIFY(!done.first()[1].toBool());
        if (!folder.isEmpty() && !rows.empty()) {
            Player current;
            for (const auto &player : archive.players())
                if (player.name == name && player.platform == "steam")
                    current = player;
            QVERIFY(!current.id.isEmpty());
            const auto data = csv(current, rows);
            QVERIFY(!data.contains(key));
            QSaveFile out(QDir(folder).filePath(
                "matches-" + QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss") + ".csv"));
            QVERIFY(out.open(QIODevice::WriteOnly));
            QCOMPARE(out.write(data), data.size());
            QVERIFY(out.commit());
        }
    }
};
QTEST_MAIN(GuiTests)
#include "test_gui.moc"
