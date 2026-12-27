#include "art.h"
#include "window.h"
#include "network.h"
#include "fixture.h"
#include "dialogs.h"
#include <QCheckBox>

#include <QNetworkProxyFactory>
#include <QScrollBar>
#include <QtTest>

using namespace dl;
namespace
{
void capture(QWidget &window, const QString &name)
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

    void rowHover()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        Window window(archive);
        window.resize(1380, 846);
        window.show();
        QTest::qWait(60);
        auto *table = window.findChild<HistoryView *>("games");
        QVERIFY(table);
        auto *viewport = table->viewport();
        const auto cell = [&](int row, int column) {
            return table->visualRect(table->model()->index(row, column));
        };
        const auto sampleRow = [&](int row) {
            const auto px = viewport->grab();
            const auto img = px.toImage();
            QList<QColor> colors;
            for (int c = 0; c < HistoryModel::Columns; ++c) {
                const QRect area = cell(row, c);
                const QPoint point(area.center().x(), area.top() + 6);
                colors.append(img.pixelColor(point * px.devicePixelRatio()));
            }
            return colors;
        };
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(viewport, &leave);
        const auto initial = sampleRow(1);
        const auto selected = sampleRow(0);
        // The offscreen screen can be smaller than the window under fractional DPI.
        // Deliver a real QPA move to the window instead of moving the desktop cursor.
        const auto moveTo = [&](int row, int column) {
            QTest::mouseMove(window.windowHandle(), viewport->mapTo(&window, cell(row, column).center()));
        };
        moveTo(1, HistoryModel::Map);
        QTRY_COMPARE(table->hoveredRow(), 1);
        const auto hover = sampleRow(1);
        for (int c = 0; c < HistoryModel::Columns; ++c) {
            QVERIFY(hover[c] != initial[c]);
            QCOMPARE(hover[c], hover.first());
        }
        QCOMPARE(sampleRow(0), selected);
        moveTo(1, HistoryModel::Survival);
        QCOMPARE(sampleRow(1), hover);
        capture(window, "hover");
        moveTo(2, HistoryModel::Kills);
        QTRY_COMPARE(table->hoveredRow(), 2);
        QCOMPARE(sampleRow(1), initial);
        QCOMPARE(sampleRow(2), hover);
        table->verticalScrollBar()->setValue(table->rowHeight(0));
        QTRY_COMPARE(table->hoveredRow(), 3);
        QCOMPARE(sampleRow(3), hover);
        QApplication::sendEvent(viewport, &leave);
        QCOMPARE(table->hoveredRow(), -1);
        QCOMPARE(sampleRow(3), initial);
    }

    void demoNavigation()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        testdata::Network network;
        Window window(archive, "testing", &network);
        window.resize(1380, 846);
        window.show();
        QTest::qWait(60);
        auto *list = window.findChild<QListWidget *>("squad");
        auto *table = window.findChild<QTableView *>("games");
        auto *back = window.findChild<QPushButton *>("previousPlayer");
        QVERIFY(list && table && back);
        const auto row = list->visualItemRect(list->item(0));
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, {row.right() - 14, row.center().y()});
        QCOMPARE(window.rows().size(), 30);
        const auto name = list->item(0)->text();
        table->selectRow(2);
        const auto id = window.rows()[2].id;
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, {26, row.center().y()});
        QCOMPARE(window.rows().first().self.name, name);
        QCOMPARE(window.rows().size(), 30);
        QVERIFY(back->isVisible());
        QTest::keyClick(&window, Qt::Key_Left, Qt::AltModifier);
        QTRY_COMPARE(window.rows().first().self.name, "Northwind");
        QCOMPARE(window.rows().size(), 30);
        QCOMPARE(list->currentRow(), 0);
        QCOMPARE(window.rows()[table->currentIndex().row()].id, id);
        QVERIFY(!back->isVisible());
        window.findChild<QPushButton *>("resetFilters")->click();
        table->selectRow(0);
        auto *link = window.findChild<QPushButton *>("teammate");
        QVERIFY(link && link->isVisible());
        QTest::mouseClick(link, Qt::LeftButton);
        QCOMPARE(window.rows().first().self.name, name);
        back->click();
        QCOMPARE(window.rows().size(), 36);
        QVERIFY(network.seen.empty());
        QVERIFY(archive.players().empty());
    }

    void teammateRequests_data()
    {
        QTest::addColumn<bool>("legacy");
        QTest::addColumn<QString>("origin");
        QTest::newRow("right-panel") << false << QString("panel");
        QTest::newRow("narrow-dialog") << false << QString("dialog");
        QTest::newRow("old-archive-name") << true << QString("sidebar");
        QTest::newRow("sidebar-account") << false << QString("sidebar");
    }

    void teammateRequests()
    {
        QFETCH(bool, legacy);
        QFETCH(QString, origin);
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        const Player first{"xbox", "account.sample", "Alias",
                           QDateTime::currentDateTimeUtc().addDays(-1)};
        QVERIFY(archive.savePlayer(first));
        auto game = parseMatch(QJsonDocument::fromJson(testdata::match()).object(), "demo-1", first.id);
        QVERIFY(game);
        auto &mate = game->teammates.first();
        mate.platform = legacy ? "" : "psn";
        if (legacy)
            mate.account.clear();
        QVERIFY(archive.saveMatch(first, *game));
        testdata::Network network;
        const auto response = testdata::profile()
                                  .replace("account.sample", "account.mate")
                                  .replace("Alias", legacy ? "Echo" : "NowEcho");
        network.script = {{200, response}, {200, testdata::match()}, {200, testdata::match("demo-2")}};
        Window window(archive, "test-session", &network);
        window.resize(origin == "dialog" ? 940 : 1380, 846);
        window.show();
        QTest::qWait(60);
        QSignalSpy done(&window, &Window::syncComplete);
        auto *table = window.findChild<QTableView *>("games");
        auto *name = window.findChild<QLineEdit *>("nickname");
        auto *platform = window.findChild<QComboBox *>("platform");
        auto *list = window.findChild<QListWidget *>("squad");
        auto *back = window.findChild<QPushButton *>("previousPlayer");
        QVERIFY(table && name && platform && list && back);
        QCOMPARE(window.rows().size(), 1);
        if (origin == "dialog") {
            bool clicked = false;
            QTimer::singleShot(60, &window, [&] {
                auto *popup = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!popup)
                    return;
                auto *link = popup->findChild<QPushButton *>("teammate");
                if (!link || !link->isVisible()) {
                    popup->reject();
                    return;
                }
                capture(*popup, "detail");
                clicked = true;
                QTest::mouseClick(link, Qt::LeftButton);
            });
            QTest::keyClick(table, Qt::Key_Return);
            QVERIFY(clicked);
            QVERIFY(!QApplication::activeModalWidget());
        } else if (origin == "sidebar") {
            QTest::mouseClick(list->viewport(), Qt::LeftButton, {},
                              {29, list->visualItemRect(list->item(0)).center().y()});
        } else {
            auto *link = window.findChild<QPushButton *>("teammate");
            QVERIFY(link && link->isVisible());
            QCOMPARE(link->text(), "Echo");
            QTest::mouseClick(link, Qt::LeftButton);
        }
        QTRY_COMPARE(done.count(), 1);
        QVERIFY(!done.first()[1].toBool());
        QCOMPARE(network.seen.size(), 3);
        const auto req = network.seen.first().url();
        QCOMPARE(req.path(), legacy ? "/shards/xbox/players" : "/shards/psn/players/account.mate");
        if (legacy)
            QVERIFY(req.toEncoded().contains("filter%5BplayerNames%5D=Echo"));
        QCOMPARE(window.rows().size(), 2);
        QCOMPARE(window.rows().first().self.kills, 2);
        QCOMPARE(platform->currentData().toString(), legacy ? "xbox" : "psn");
        QCOMPARE(name->text(), legacy ? "Echo" : "NowEcho");
        QVERIFY(back->isVisible());
        back->click();
        QCOMPARE(name->text(), "Alias");
        QCOMPARE(window.rows().size(), 1);
        QCOMPARE(window.rows().first().self.kills, 4);
        QCOMPARE(network.seen.size(), 3);
    }

    void cachedTeammate()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        const auto now = QDateTime::currentDateTimeUtc();
        Player current{"steam", "account.sample", "Alias", now};
        Player other{"steam", "account.mate", "Changed", now.addDays(-2)};
        const auto match = QJsonDocument::fromJson(testdata::match()).object();
        for (const auto &p : {current, other}) {
            QVERIFY(archive.savePlayer(p));
            QVERIFY(archive.saveMatch(p, *parseMatch(match, "demo-1", p.id)));
        }
        testdata::Network network;
        Window window(archive, {}, &network);
        window.resize(1380, 846);
        window.show();
        QTest::qWait(50);
        auto *link = window.findChild<QPushButton *>("teammate");
        QVERIFY(link && link->isVisible());
        QTest::mouseClick(link, Qt::LeftButton);
        QCOMPARE(window.findChild<QLineEdit *>("nickname")->text(), "Changed");
        QVERIFY(network.seen.empty());
        QCOMPARE(window.rows().first().self.kills, 2);
    }

    void layoutAndActivation()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        Window window(archive);
        window.resize(1380, 846);
        window.show();
        auto *table = window.findChild<HistoryView *>("games");
        auto *toggle = window.findChild<QPushButton *>("showSidebar");
        auto *profiles = window.findChild<QWidget *>("side");
        auto *reset = window.findChild<QPushButton *>("resetFilters");
        auto *bar = window.findChild<QWidget *>("titleBar");
        auto *name = window.findChild<QLineEdit *>("nickname");
        QVERIFY(table && toggle && profiles && reset && bar && name);
        if (QGuiApplication::platformName() == "offscreen" &&
            qEnvironmentVariableIsSet("QT_SCALE_FACTOR"))
            QCOMPARE(window.devicePixelRatioF(), qEnvironmentVariable("QT_SCALE_FACTOR").toDouble());
        for (const auto size :
             {QSize(1380, 846), QSize(1204, 704), QSize(1050, 710), QSize(940, 610), QSize(928, 570),
              QSize(880, 540), QSize(740, 460), QSize(640, 350), QSize(1280, 760)}) {
            window.resize(size);
            QTest::qWait(40);
            QCOMPARE(window.size(), size);
            QCOMPARE(table->horizontalScrollBar()->maximum(), 0);
            QVERIFY(table->viewport()->height() >= table->rowHeight(0));
            QVERIFY(window.rect().contains(reset->mapTo(&window, reset->rect().topRight())));
            const auto last = table->visualRect(table->model()->index(0, HistoryModel::Survival));
            QVERIFY(last.right() <= table->viewport()->width());
            for (auto *box : window.findChildren<QComboBox *>()) {
                QVERIFY(box->isVisible());
                QVERIFY(window.rect().contains(box->mapTo(&window, box->rect().topRight())));
            }
            if (size.width() == 740) {
                QVERIFY(window.findChild<QPushButton *>("summaryButton")->isVisible());
                QVERIFY(table->viewport()->height() >= 3 * table->rowHeight(0));
                capture(window, "small");
                QVERIFY(!profiles->isVisible());
                QVERIFY(toggle->isVisible());
                toggle->click();
                QVERIFY(profiles->isVisible());
                capture(window, "drawer");
                QTest::keyClick(&window, Qt::Key_Escape);
                QTRY_VERIFY(!profiles->isVisible());
            }
            if (size.width() == 640)
                capture(window, "tiny");
        }
        QVERIFY(!toggle->isVisible());
        QVERIFY(profiles->isVisible());
        table->selectRow(3);
        name->setText("Unsent");
        window.showMinimized();
        QTRY_VERIFY(window.isMinimized());
        window.activateExisting();
        QTRY_VERIFY(!window.isMinimized());
        QCOMPARE(table->currentIndex().row(), 3);
        QCOMPARE(name->text(), "Unsent");
#ifndef Q_OS_MACOS
        auto *maximize = window.findChild<QPushButton *>("maximizeWindow");
        QVERIFY(maximize);
        maximize->click();
        QTRY_VERIFY(window.isMaximized());
        window.showMinimized();
        window.activateExisting();
        QTRY_VERIFY(window.isMaximized() && !window.isMinimized());
        QTest::mouseDClick(bar, Qt::LeftButton, {}, QPoint(230, 20));
        QTRY_VERIFY(!window.isMaximized());
#endif
        const auto geometry = window.saveGeometry();
        window.restorePlacement(geometry);
        QVERIFY(!window.isMinimized());
        QCOMPARE(name->text(), "Unsent");
    }

    void teammateNeedsKey()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        Player current{"steam", "account.sample", "Alias", QDateTime::currentDateTimeUtc()};
        QVERIFY(archive.savePlayer(current));
        const auto doc = QJsonDocument::fromJson(testdata::match()).object();
        QVERIFY(archive.saveMatch(current, *parseMatch(doc, "demo-1", current.id)));
        testdata::Network network;
        Window window(archive, {}, &network);
        window.resize(1380, 846);
        window.show();
        QTest::qWait(40);
        auto *link = window.findChild<QPushButton *>("teammate");
        QVERIFY(link && link->isVisible());
        bool active = false;
        QTimer::singleShot(40, &window, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            window.activateExisting();
            active = dialog == QApplication::activeModalWidget() && dialog->objectName() == "keyDialog";
            dialog->reject();
        });
        link->click();
        QVERIFY(active);
        QVERIFY(network.seen.empty());
        QCOMPARE(window.rows().first().self.name, "Alias");
        QCOMPARE(window.findChild<QLineEdit *>("nickname")->text(), "Echo");
        QVERIFY(!window.findChild<QPushButton *>("previousPlayer")->isVisible());
    }

    void dialogs()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        Window window(archive);
        window.resize(1200, 760);
        window.show();
        QTest::qWait(40);
        KeyDialog key({}, false, &window);
        key.show();
        QTest::qWait(60);
        auto *edit = key.findChild<QLineEdit *>("apiKey");
        auto *toggle = key.findChild<QCheckBox *>("direct");
        auto *apply = key.findChild<QPushButton *>("primary");
        QVERIFY(edit && toggle && apply);
        QCOMPARE(edit->echoMode(), QLineEdit::Password);
        capture(key, "connection");
        edit->setText("bad value");
        apply->click();
        QVERIFY(key.isVisible());
        edit->setText("  Bearer mock-only  ");
        QTest::mouseClick(toggle, Qt::LeftButton);
        QVERIFY(key.direct());
        QCOMPARE(key.value(), "mock-only");
        apply->click();
        QCOMPARE(key.result(), int(QDialog::Accepted));
        auto dismiss = [&](QString file, bool destructive) {
            QTimer::singleShot(70, &window, [&, file, destructive] {
                auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog)
                    return;
                capture(*dialog, file);
                if (destructive)
                    QTest::keyClick(dialog, Qt::Key_Return);
                if (dialog->isVisible())
                    dialog->reject();
            });
        };
        dismiss("guide", false);
        window.findChild<QPushButton *>("help")->click();
        dismiss("remove", true);
        QVERIFY(!confirmRemoval(&window, Player{"steam", "example", "Northwind", {}, 36}));
        QVERIFY(!QApplication::activeModalWidget());
    }

    void libraryAndFilters()
    {
        Archive archive;
        QVERIFY(archive.open(":memory:"));
        const auto now = QDateTime::currentDateTimeUtc();
        const QStringList handles{"Northwind", "Akari_7", "Drift-42", "Oakley"};
        for (int i = 0; i < handles.size(); ++i) {
            const Player p{"steam", "example-" + QString::number(i), handles[i], now.addSecs(-i * 3600)};
            QVERIFY(archive.savePlayer(p));
            if (i == 0)
                QVERIFY(archive.pin(p, true));
            for (auto game : exampleMatches(now)) {
                if (i > 0) {
                    if (game.teammates.size() < i)
                        continue;
                    std::swap(game.self, game.teammates[i - 1]);
                }
                QVERIFY(archive.saveMatch(p, game));
            }
        }
        Window window(archive);
        window.resize(1430, 900);
        window.show();
        QTest::qWait(50);
        auto *table = window.findChild<HistoryView *>("games");
        auto *names = window.findChild<QListWidget *>("profiles");
        auto *squad = window.findChild<QListWidget *>("squad");
        auto *results = window.findChild<QComboBox *>("result");
        auto *team = window.findChild<QComboBox *>("team");
        auto *back = window.findChild<QPushButton *>("previousPlayer");
        QVERIFY(table && names && squad && results && team && back);
        QCOMPARE(names->count(), 4);
        QCOMPARE(names->verticalScrollBar()->maximum(), 0);
        table->setFocus();
        QTest::mouseMove(
            window.windowHandle(),
            table->viewport()->mapTo(&window, table->visualRect(table->model()->index(2, 2)).center()));
        capture(window, "archive");
        team->setCurrentIndex(1);
        results->setCurrentIndex(1);
        QVERIFY(window.rows().empty());
        QVERIFY(!table->isVisible());
        capture(window, "empty");
        window.findChild<QPushButton *>("emptyAction")->click();
        QCOMPARE(window.rows().size(), 36);
        auto *link = window.findChild<QPushButton *>("teammate");
        QVERIFY(link && link->isVisible());
        team->setCurrentIndex(3);
        results->setCurrentIndex(2);
        const auto id = window.rows().at(0).id;
        const auto sender = window.rows().at(0).self.name;
        const auto target = link->text();
        link->click();
        QVERIFY(back->isVisible());
        QCOMPARE(window.rows().first().self.name, target);
        QCOMPARE(results->currentIndex(), 0);
        QCOMPARE(team->currentIndex(), 0);
        back->click();
        QCOMPARE(results->currentIndex(), 2);
        QCOMPARE(team->currentIndex(), 3);
        QCOMPARE(window.rows()[table->currentIndex().row()].id, id);
        QCOMPARE(window.rows().first().self.name, sender);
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
