#pragma once

#include "sync.h"
#include "widgets.h"

#include <QListWidget>
#include <QMainWindow>
#include <QProgressBar>
#include <QScrollArea>
#include <QTableView>

namespace dl
{
class Window : public QMainWindow
{
    Q_OBJECT
  public:
    Window(Archive &archive, QByteArray key = {});
    void showExample();
    void lookup(const QString &platform, const QString &name);
    const QList<Match> &rows() const { return m_model->rows(); }
  signals:
    void syncComplete(const QString &message, bool problem);

  protected:
    void resizeEvent(QResizeEvent *) override;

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
    void query(bool refresh);
    void changeKey();
    void updateKeyLabel();
    void setBusy(bool busy);
    void report(const QString &message, bool error = false);
    void reloadRows(bool reset);
    void filterRows();
    void showRow(int row);
    void focusMatch(const QString &id);
    void openDetails();
    void saveCsv();
    void copyId();
    void about();
    Archive &m_archive;
    QNetworkAccessManager m_network;
    Sync m_sync;
    QByteArray m_key;
    Player m_player;
    QList<Player> m_profiles;
    QList<Match> m_records;
    bool m_example = false;
    bool m_direct = false;
    bool m_loadingPlayer = false;
    bool m_followFirst = false;
    QString m_selected;
    QWidget *m_side = nullptr;
    QListWidget *m_history = nullptr;
    QWidget *m_squadBox = nullptr;
    QListWidget *m_squad = nullptr;
    QPushButton *m_allMates = nullptr;
    QLabel *m_noProfiles = nullptr, *m_keyState = nullptr, *m_message = nullptr;
    QLineEdit *m_name = nullptr;
    Picker *m_platform = nullptr, *m_days = nullptr, *m_map = nullptr, *m_mode = nullptr,
           *m_camera = nullptr, *m_type = nullptr, *m_result = nullptr;
    QLabel *m_heading = nullptr, *m_tag = nullptr, *m_time = nullptr, *m_counter = nullptr;
    QPushButton *m_search = nullptr, *m_keyButton = nullptr, *m_exampleButton = nullptr,
                *m_export = nullptr, *m_refresh = nullptr, *m_view = nullptr;
    QProgressBar *m_progress = nullptr;
    QTableView *m_table = nullptr;
    HistoryModel *m_model = nullptr;
    Metrics *m_summary = nullptr;
    QLabel *m_noGames = nullptr;
    Detail *m_detail = nullptr;
    QScrollArea *m_scroll = nullptr;
};
} // namespace dl
