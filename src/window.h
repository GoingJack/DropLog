#pragma once

#include "desktop.h"
#include "sync.h"
#include "widgets.h"

#include <QListWidget>
#include <QMainWindow>
#include <QProgressBar>
#include <QScrollArea>
#include <QTableView>

namespace dl
{
class Window : public DesktopWindow
{
    Q_OBJECT
  public:
    Window(Archive &archive, QByteArray key = {}, QNetworkAccessManager *network = nullptr);
    void showExample();
    void lookup(const QString &platform, const QString &name);
    const QList<Match> &rows() const { return m_model->rows(); }
  signals:
    void syncComplete(const QString &message, bool problem);

  protected:
    void resizeEvent(QResizeEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

  private:
    QWidget *sidebar();
    QWidget *toolbar();
    QWidget *dashboard();
    QWidget *makeHistory();
    void sizeColumns();
    void refreshProfiles();
    void updateSquad(bool reset);
    void selectProfile(const Player &player, bool updateSearch = true);
    void profileMenu(QPoint point);
    void query(bool refresh, const QString &account = {}, bool fromTeammate = false);
    void visitTeammate(const Member &member);
    void viewExample(const QString &name);
    void rememberPlayer();
    void goBack();
    void setDrawer(bool open);
    void clearNavigation();
    void changeKey();
    void updateKeyLabel();
    void setBusy(bool busy);
    void report(const QString &message, bool error = false);
    void reloadRows(bool reset);
    void filterRows();
    void showRow(int row);
    void focusMatch(const QString &id);
    void openDetails();
    void openStats();
    void saveCsv();
    void copyId();
    void about();
    Archive &m_archive;
    QNetworkAccessManager *m_network;
    Sync m_sync;
    QByteArray m_key;
    Player m_player;
    QList<Player> m_profiles;
    QList<Match> m_records;
    QHash<QString, Member> m_members;
    const QDateTime m_demoTime = QDateTime::currentDateTimeUtc();
    struct Page {
        Player player;
        bool example;
        QString match;
        QString teammate;
        QStringList filters;
        int scroll;
    };
    QList<Page> m_back;
    bool m_fromTeammate = false;
    bool m_example = false;
    bool m_direct = false;
    bool m_loadingPlayer = false;
    bool m_followFirst = false;
    QString m_selected;
    QWidget *m_main = nullptr, *m_searchBox = nullptr;
    QPushButton *m_previous = nullptr, *m_toggle = nullptr, *m_cover = nullptr;
    QLabel *m_historyTitle = nullptr, *m_hint = nullptr;
    QWidget *m_side = nullptr;
    QListWidget *m_history = nullptr;
    QWidget *m_squadBox = nullptr;
    SquadList *m_squad = nullptr;
    QPushButton *m_allMates = nullptr;
    QLabel *m_noProfiles = nullptr, *m_message = nullptr;
    QPushButton *m_keyState = nullptr;
    QLineEdit *m_name = nullptr;
    Picker *m_platform = nullptr, *m_days = nullptr, *m_map = nullptr, *m_mode = nullptr,
           *m_camera = nullptr, *m_type = nullptr, *m_result = nullptr;
    QLabel *m_heading = nullptr, *m_tag = nullptr, *m_time = nullptr, *m_counter = nullptr;
    QPushButton *m_search = nullptr, *m_keyButton = nullptr, *m_exampleButton = nullptr,
                *m_export = nullptr, *m_refresh = nullptr, *m_view = nullptr;
    QProgressBar *m_progress = nullptr;
    HistoryView *m_table = nullptr;
    QPushButton *m_copy = nullptr, *m_reset = nullptr;
    HistoryModel *m_model = nullptr;
    Metrics *m_summary = nullptr;
    QPushButton *m_statsButton = nullptr;
    QWidget *m_toolbar = nullptr;
    QLabel *m_noGames = nullptr;
    QWidget *m_empty = nullptr;
    QPushButton *m_recover = nullptr;
    Detail *m_detail = nullptr;
    QScrollArea *m_scroll = nullptr;
};
} // namespace dl
