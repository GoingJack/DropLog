#include "window.h"
#include "art.h"
#include "dialogs.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFileDialog>
#include <QHeaderView>
#include <QGridLayout>
#include <QScrollBar>
#include <QStyle>
#include <QHBoxLayout>
#include <QMenu>
#include <QNetworkProxy>
#include <QResizeEvent>
#include <QSaveFile>
#include <QScreen>
#include <QShortcut>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>

namespace dl
{
namespace
{
using art::Symbol;

QPushButton *button(const QString &title, Symbol icon, const QString &tip = {}, const QString &style = {})
{
    auto *b = new QPushButton(title);
    b->setObjectName(style);
    b->setToolTip(tip);
    b->setAccessibleName(tip.isEmpty() ? title : tip);
    b->setIcon(art::icon(icon, style == "primary" ? QColor("#ffffff") : QColor("#c1cce5")));
    b->setIconSize({18, 18});
    b->setCursor(Qt::PointingHandCursor);
    b->setFocusPolicy(Qt::StrongFocus);
    if (title.isEmpty())
        b->setFixedSize(35, 35);
    return b;
}

QFrame *line(int h = 1)
{
    auto *r = new QFrame;
    r->setObjectName("rule");
    r->setFixedHeight(h);
    return r;
}

void refill(Picker *picker, const QStringList &values, bool reset)
{
    QSignalBlocker block(picker);
    const auto was = picker->currentText();
    const auto heading = picker->itemText(0);
    picker->clear();
    picker->addItem(heading);
    picker->addItems(values);
    picker->setCurrentIndex(reset ? 0 : qMax(0, picker->findText(was)));
}
} // namespace

Window::Window(Archive &archive, QByteArray key, QNetworkAccessManager *network)
    : m_archive(archive), m_network(network ? network : new QNetworkAccessManager(this)),
      m_sync(archive, *m_network), m_key(std::move(key))
{
    setMinimumSize(640, 350);
    auto *central = new QWidget;
    auto *grid = new QGridLayout(central);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(0);
    m_toggle = button("", Symbol::Archive, "展开或收起玩家侧栏");
    m_toggle->setObjectName("showSidebar");
    m_toggle->hide();
    addTitleAction(m_toggle);
    auto *help = button("", Symbol::Help, "使用说明与快捷键　F1");
    help->setObjectName("help");
    connect(help, &QPushButton::clicked, this, &Window::about);
    addTitleAction(help);
    m_keyButton = button("", Symbol::Settings, "密钥与连接设置　Ctrl+,");
    m_keyButton->setObjectName("settings");
    addTitleAction(m_keyButton);
    connect(m_keyButton, &QPushButton::clicked, this, &Window::changeKey);

    m_main = new QWidget;
    auto *right = new QVBoxLayout(m_main);
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(0);
    m_toolbar = toolbar();
    right->addWidget(m_toolbar);
    right->addWidget(dashboard(), 1);
    grid->addWidget(m_main, 0, 0);
    m_cover = new QPushButton;
    m_cover->setObjectName("cover");
    m_cover->setFocusPolicy(Qt::NoFocus);
    m_cover->setAccessibleName("收起侧栏");
    m_cover->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_cover->hide();
    grid->addWidget(m_cover, 0, 0);
    m_side = sidebar();
    grid->addWidget(m_side, 0, 0, Qt::AlignLeft);
    connect(m_toggle, &QPushButton::clicked, this, [this] { setDrawer(!m_cover->isVisible()); });
    connect(m_cover, &QPushButton::clicked, this, [this] { setDrawer(false); });
    setCentralWidget(central);
    resize(QSize(1410, 905).boundedTo(screen()->availableGeometry().size() - QSize(32, 40)));

    connect(&m_sync, &Sync::identified, this, [this](const Player &pl, int) {
        if (m_fromTeammate)
            rememberPlayer();
        else if (m_example || m_player.id != pl.id || m_player.platform != pl.platform)
            clearNavigation();
        m_loadingPlayer = true;
        selectProfile(pl);
    });
    connect(&m_sync, &Sync::progress, this, [this](int processed, int total) {
        m_progress->setRange(0, qMax(1, total));
        m_progress->setValue(processed);
        report(QString("正在同步对局   %1 / %2").arg(processed).arg(total));
        if (processed == 1 || (processed > 0 && processed % 10 == 0 && processed < total))
            reloadRows(false);
    });
    connect(&m_sync, &Sync::finished, this, [this](const QString &message, bool problem) {
        setBusy(false);
        if (m_loadingPlayer) {
            if (m_followFirst)
                m_selected.clear();
            reloadRows(false);
            refreshProfiles();
        }
        m_loadingPlayer = false;
        report(message, problem);
        emit syncComplete(message, problem);
    });
    auto shortcut = [this](QKeySequence seq, auto handler) {
        auto *action = new QShortcut(seq, this);
        connect(action, &QShortcut::activated, this, handler);
    };
    shortcut(QKeySequence("Ctrl+K"), [this] {
        setDrawer(false);
        m_name->setFocus();
        m_name->selectAll();
    });
    shortcut(QKeySequence("Ctrl+,"), [this] { m_keyButton->click(); });
    shortcut(QKeySequence("Ctrl+E"), [this] { m_export->click(); });
    shortcut(QKeySequence("F5"), [this] { m_refresh->click(); });
    shortcut(QKeySequence("F1"), &Window::about);
    shortcut(QKeySequence("Alt+Left"), &Window::goBack);
    shortcut(QKeySequence(Qt::Key_Escape), [this] {
        if (m_cover->isVisible())
            setDrawer(false);
        else
            m_sync.cancel();
    });
    shortcut(QKeySequence("Ctrl+C"), [this] {
        if (m_table->hasFocus())
            copyId();
    });
    updateKeyLabel();
    refreshProfiles();
    if (m_profiles.empty())
        showExample();
    else
        selectProfile(m_profiles.front());
    m_name->setFocus();
    m_name->selectAll();
}

QWidget *Window::sidebar()
{
    auto *side = new QWidget;
    side->setObjectName("side");
    side->setFixedWidth(218);
    auto *col = new QVBoxLayout(side);
    col->setContentsMargins(12, 15, 12, 12);
    col->setSpacing(5);
    auto section = [&](Symbol glyph, const QString &name) {
        auto *row = new QHBoxLayout;
        row->setContentsMargins(8, 0, 6, 0);
        row->setSpacing(7);
        auto *icon = new QLabel;
        auto image = art::icon(glyph).pixmap(QSize(17, 17), 3);
        icon->setPixmap(image);
        row->addWidget(icon);
        row->addWidget(label(name, 14, "#d5def3", QFont::DemiBold));
        row->addStretch();
        return row;
    };
    col->addLayout(section(Symbol::Archive, "本地档案"));
    col->addSpacing(4);
    m_noProfiles = label("查询玩家后，战绩会自动保存到这台电脑。", 13, "#98a7c2");
    m_noProfiles->setWordWrap(true);
    m_noProfiles->setContentsMargins(9, 5, 9, 9);
    col->addWidget(m_noProfiles);
    m_history = new QListWidget;
    m_history->setObjectName("profiles");
    m_history->setAccessibleName("本地玩家档案");
    m_history->setItemDelegate(new ProfileDelegate(m_history));
    m_history->setMouseTracking(true);
    m_history->setSpacing(0);
    m_history->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_history->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_history->setContextMenuPolicy(Qt::CustomContextMenu);
    m_history->setCursor(Qt::PointingHandCursor);
    connect(m_history, &QListWidget::customContextMenuRequested, this, &Window::profileMenu);
    connect(m_history, &QListWidget::currentRowChanged, this, [this](int i) {
        if (i < 0 || i >= m_profiles.size() || m_sync.running())
            return;
        clearNavigation();
        selectProfile(m_profiles.at(i));
    });
    connect(m_history, &QListWidget::itemClicked, this, [this] { setDrawer(false); });
    col->addWidget(m_history, 2);
    m_squadBox = new QWidget;
    auto *roster = new QVBoxLayout(m_squadBox);
    roster->setContentsMargins(0, 7, 0, 7);
    roster->setSpacing(7);
    roster->addWidget(line());
    auto *caption = section(Symbol::Team, "同队玩家");
    m_allMates = new QPushButton("场次");
    m_allMates->setObjectName("link");
    m_allMates->setFont(uiFont(12));
    m_allMates->setCursor(Qt::PointingHandCursor);
    m_allMates->setToolTip("取消同队玩家筛选");
    caption->addWidget(m_allMates);
    roster->addLayout(caption);
    m_squad = new SquadList;
    roster->addWidget(m_squad, 1);
    col->addWidget(m_squadBox, 4);
    col->addStretch(0);
    connect(m_squad, &SquadList::nameClicked, this, [this](int row) {
        if (auto *item = m_squad->item(row))
            visitTeammate(m_members.value(item->text()));
    });
    connect(m_squad, &QListWidget::currentRowChanged, this, &Window::filterRows);
    connect(m_squad, &QListWidget::itemClicked, this, [this] { setDrawer(false); });
    connect(m_allMates, &QPushButton::clicked, this, [this] {
        m_squad->setCurrentRow(-1);
        m_squad->scrollToTop();
        setDrawer(false);
    });
    col->addWidget(line());
    col->addSpacing(5);
    m_exampleButton = button("  离线示例", Symbol::Sample, "浏览虚构的示例对局", "nav");
    m_exampleButton->setCheckable(true);
    connect(m_exampleButton, &QPushButton::clicked, this, &Window::showExample);
    col->addWidget(m_exampleButton);
    m_keyState = button("  密钥设置", Symbol::Key, "密钥与连接设置　Ctrl+,", "nav");
    connect(m_keyState, &QPushButton::clicked, m_keyButton, &QPushButton::click);
    col->addWidget(m_keyState);
    return side;
}

QWidget *Window::toolbar()
{
    auto *bar = new QWidget;
    bar->setObjectName("toolbar");
    bar->setFixedHeight(66);
    auto *row = new QHBoxLayout(bar);
    row->setContentsMargins(18, 0, 18, 0);
    row->setSpacing(10);
    auto *box = m_searchBox = new QWidget;
    box->setObjectName("searchBox");
    box->setFixedHeight(40);
    box->setMaximumWidth(560);
    box->setMinimumWidth(300);
    auto *field = new QHBoxLayout(box);
    field->setContentsMargins(2, 1, 10, 1);
    field->setSpacing(10);
    m_platform = new Picker("platform", 110);
    m_platform->setAccessibleName("游戏平台");
    for (const auto &id : platforms())
        m_platform->addItem(platformLabel(id), id);
    field->addWidget(m_platform);
    auto *divider = line(20);
    divider->setFixedWidth(1);
    field->addWidget(divider);
    m_name = new QLineEdit;
    m_name->installEventFilter(this);
    m_name->setPlaceholderText("输入游戏昵称");
    m_name->setMaxLength(64);
    m_name->setClearButtonEnabled(true);
    m_name->setObjectName("nickname");
    m_name->setAccessibleName("游戏内昵称");
    m_name->setFont(uiFont(14));
    m_name->setToolTip("使用游戏内昵称，不是 Steam 数字 ID　Ctrl+K");
    connect(m_name, &QLineEdit::returnPressed, this, [this] { query(false); });
    field->addWidget(m_name, 1);
    m_hint = new QLabel("Ctrl K");
    m_hint->setObjectName("hotkey");
    m_hint->setFont(uiFont(11, QFont::Medium, true));
    field->addWidget(m_hint, 0, Qt::AlignVCenter);
    connect(m_name, &QLineEdit::textChanged, this,
            [this](const QString &text) { m_hint->setVisible(text.isEmpty()); });
    row->addWidget(box, 5);
    m_search = button(" 查询", Symbol::Search, "按昵称同步近 14 天对局", "primary");
    m_search->setFixedHeight(40);
    m_search->setFixedWidth(103);
    connect(m_search, &QPushButton::clicked, this, [this] {
        if (m_sync.running())
            m_sync.cancel();
        else
            query(false);
    });
    row->addWidget(m_search);
    row->addStretch(1);
    m_message = label("", 13, "#a4b4cf");
    m_message->setWordWrap(true);
    m_message->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_message->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    row->addWidget(m_message, 4);
    return bar;
}

QWidget *Window::dashboard()
{
    auto *page = new QWidget;
    auto *col = new QVBoxLayout(page);
    col->setContentsMargins(18, 0, 18, 14);
    col->setSpacing(0);
    m_progress = new QProgressBar;
    m_progress->setTextVisible(false);
    m_progress->setFixedHeight(3);
    m_progress->hide();
    col->addWidget(m_progress);
    auto *row = new QHBoxLayout;
    row->setContentsMargins(0, 2, 0, 12);
    row->setSpacing(10);
    m_previous = button("", Symbol::Back, "返回上一位玩家　Alt+←", "previousPlayer");
    m_previous->hide();
    connect(m_previous, &QPushButton::clicked, this, &Window::goBack);
    row->addWidget(m_previous);
    m_heading = label("", 24, "#f3f6fa", QFont::DemiBold);
    m_heading->setFont(uiFont(25, QFont::DemiBold, true));
    m_heading->setMinimumWidth(0);
    m_heading->setMaximumWidth(300);
    m_heading->setTextInteractionFlags(Qt::TextSelectableByMouse);
    row->addWidget(m_heading);
    m_tag = new QLabel;
    m_tag->setObjectName("tag");
    m_tag->setFont(uiFont(12, QFont::Medium));
    row->addWidget(m_tag, 0, Qt::AlignVCenter);
    m_time = label("", 13, "#9aa9c5");
    row->addWidget(m_time);
    row->addStretch();
    m_statsButton = button("", Symbol::Chart, "查看统计和近期击杀", "summaryButton");
    connect(m_statsButton, &QPushButton::clicked, this, &Window::openStats);
    row->addWidget(m_statsButton);
    m_refresh = button(" 刷新", Symbol::Refresh, "按账号刷新并补全记录　F5");
    connect(m_refresh, &QPushButton::clicked, this, [this] { query(true); });
    row->addWidget(m_refresh);
    m_export = button(" 导出 CSV", Symbol::Export, "导出当前筛选和排序结果　Ctrl+E");
    connect(m_export, &QPushButton::clicked, this, &Window::saveCsv);
    row->addWidget(m_export);
    col->addLayout(row);
    m_summary = new Metrics;
    connect(m_summary, &Metrics::jumpTo, this, [this](const QString &id) {
        m_followFirst = false;
        focusMatch(id);
    });
    col->addWidget(m_summary);

    auto *controls = new QHBoxLayout;
    controls->setContentsMargins(0, 14, 0, 10);
    controls->setSpacing(6);
    m_historyTitle = label("历史对局", 17, "#f0f3ff", QFont::DemiBold);
    controls->addWidget(m_historyTitle);
    m_counter = label("", 13, "#95a4b8");
    controls->addWidget(m_counter);
    controls->addStretch();
    m_days = new Picker("days", 105);
    m_days->addItem("全部时间", 0);
    for (int n : {1, 3, 7, 14, 30, 90})
        m_days->addItem(QString("近 %1 天").arg(n), n);
    m_map = new Picker("map", 97);
    m_map->addItem("全部地图");
    m_mode = new Picker("team", 96);
    m_mode->addItem("全部组队", 0);
    m_mode->addItem("单排", 1);
    m_mode->addItem("双排", 2);
    m_mode->addItem("四排", 4);
    m_camera = new Picker("camera", 96);
    m_camera->addItems({"全部视角", "TPP", "FPP"});
    m_type = new Picker("kind", 96);
    m_type->addItem("全部类型");
    m_result = new Picker("result", 101);
    m_result->addItem("全部表现", Filter::Any);
    m_result->addItem("仅胜局", Filter::Win);
    m_result->addItem("前十", Filter::TopTen);
    m_result->addItem("≥ 5 击杀", Filter::FiveKills);
    m_result->addItem("≥ 10 击杀", Filter::TenKills);
    m_result->addItem("十名以外", Filter::NotTopTen);
    for (auto *picker : {m_days, m_map, m_mode, m_camera, m_type, m_result}) {
        picker->setAccessibleName(picker->itemText(0));
        controls->addWidget(picker);
        connect(picker, &QComboBox::currentIndexChanged, this, &Window::filterRows);
    }
    auto *clear = m_reset = button("", Symbol::Reset, "重置所有筛选", "flat");
    clear->setObjectName("resetFilters");
    connect(clear, &QPushButton::clicked, this, [this] { reloadRows(true); });
    controls->addWidget(clear);
    col->addLayout(controls);
    auto *both = new QHBoxLayout;
    both->setSpacing(12);
    both->addWidget(makeHistory(), 1);
    m_scroll = new QScrollArea;
    m_scroll->setWidgetResizable(true);
    m_scroll->setFixedWidth(312);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_detail = new Detail;
    connect(m_detail, &Detail::teammateRequested, this, &Window::visitTeammate);
    m_scroll->setWidget(m_detail);
    m_scroll->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_scroll, &QScrollArea::customContextMenuRequested, this, [this](QPoint point) {
        if (m_selected.isEmpty())
            return;
        QMenu menu(this);
        menu.addAction(art::icon(Symbol::Copy), "复制对局 ID", this, &Window::copyId);
        menu.exec(m_scroll->viewport()->mapToGlobal(point));
    });
    both->addWidget(m_scroll);
    col->addLayout(both, 1);
    return page;
}

QWidget *Window::makeHistory()
{
    auto *card = new QWidget;
    card->setObjectName("card");
    auto *col = new QVBoxLayout(card);
    col->setContentsMargins(5, 5, 5, 2);
    col->setSpacing(0);
    m_table = new HistoryView;
    m_table->setObjectName("games");
    m_table->setAccessibleName("历史对局");
    m_model = new HistoryModel(this);
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setShowGrid(false);
    m_table->setMouseTracking(true);
    m_table->setWordWrap(false);
    m_table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(59);
    auto *header = m_table->horizontalHeader();
    header->setFixedHeight(35);
    header->setMinimumSectionSize(38);
    header->setSectionResizeMode(QHeaderView::Fixed);
    header->setStretchLastSection(true);
    header->setSectionsClickable(true);
    header->setFont(uiFont(13, QFont::Medium));
    header->setSortIndicator(HistoryModel::Date, Qt::DescendingOrder);
    m_table->setSortingEnabled(true);
    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
            [this](const QModelIndex &i) { showRow(i.row()); });
    connect(m_table, &QTableView::activated, this, &Window::openDetails);
    connect(m_table, &QTableView::pressed, this, [this] { m_followFirst = false; });
    connect(header, &QHeaderView::sortIndicatorChanged, this, [this] {
        QTimer::singleShot(0, this, [this] {
            focusMatch({});
            m_table->scrollToTop();
        });
    });
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_table, &QTableView::customContextMenuRequested, this, [this](QPoint point) {
        const auto idx = m_table->indexAt(point);
        if (!idx.isValid())
            return;
        m_table->selectRow(idx.row());
        QMenu menu(this);
        menu.addAction(art::icon(Symbol::Eye), "查看详情", this, &Window::openDetails);
        menu.addAction(art::icon(Symbol::Copy), "复制对局 ID", this, &Window::copyId);
        menu.exec(m_table->viewport()->mapToGlobal(point));
    });
    col->addWidget(m_table, 1);
    m_empty = new QWidget;
    auto *empty = new QVBoxLayout(m_empty);
    empty->setContentsMargins(0, 0, 0, 0);
    empty->setSpacing(10);
    empty->addStretch();
    m_noGames = label("", 14, "#b4c0d9");
    m_noGames->setAlignment(Qt::AlignCenter);
    m_noGames->setWordWrap(true);
    empty->addWidget(m_noGames);
    m_recover = button(" 重置筛选", Symbol::Reset);
    m_recover->setObjectName("emptyAction");
    connect(m_recover, &QPushButton::clicked, this, [this] {
        if (m_records.empty())
            query(true);
        else
            reloadRows(true);
    });
    empty->addWidget(m_recover, 0, Qt::AlignHCenter);
    empty->addStretch();
    col->addWidget(m_empty, 1);
    col->addWidget(line());
    auto *footer = new QHBoxLayout;
    footer->setContentsMargins(12, 0, 6, 0);
    footer->addWidget(label("时间按本地时区显示", 11, "#8c9aae"));
    footer->addStretch();
    m_view = button(" 单局详情", Symbol::Eye, "在独立窗口查看选中的对局", "flat");
    connect(m_view, &QPushButton::clicked, this, &Window::openDetails);
    footer->addWidget(m_view);
    auto *copy = m_copy = button(" 复制 ID", Symbol::Copy, "复制选中的对局 ID", "flat");
    connect(copy, &QPushButton::clicked, this, &Window::copyId);
    footer->addWidget(copy);
    col->addLayout(footer);
    return card;
}

void Window::setDrawer(bool open)
{
    const bool compact = width() < 928;
    m_toggle->setVisible(compact);
    m_cover->setVisible(compact && open);
    m_side->setVisible(!compact || open);
}

bool Window::eventFilter(QObject *watched, QEvent *event)
{
    if ((event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut) && watched == m_name) {
        m_searchBox->setProperty("editing", event->type() == QEvent::FocusIn);
        m_searchBox->style()->unpolish(m_searchBox);
        m_searchBox->style()->polish(m_searchBox);
        m_searchBox->update();
    }
    return DesktopWindow::eventFilter(watched, event);
}

void Window::resizeEvent(QResizeEvent *e)
{
    DesktopWindow::resizeEvent(e);
    if (!m_side)
        return;
    const int side = width() < 1070 ? 190 : width() < 1350 ? 206 : 222;
    const int offset = width() < 928 ? 0 : side;
    m_side->setFixedWidth(side);
    m_main->setContentsMargins(offset, 0, 0, 0);
    setDrawer(!m_cover->isHidden());
    const int room = width() - offset - 36;
    m_scroll->setVisible(room >= 962 && height() >= 535);
    m_scroll->setFixedWidth(qBound(279, room * 28 / 100, 392));
    m_time->setVisible(room >= 795);
    m_counter->setVisible(room >= 770);
    m_historyTitle->setVisible(room >= 680);
    const int fieldWidth = qBound(84, (room - (room >= 770 ? 222 : 160)) / 6, 103);
    for (auto *box : {m_map, m_mode, m_camera, m_type, m_days, m_result})
        box->setFixedWidth(fieldWidth);
    const bool shortWindow = height() < 660;
    m_toolbar->setFixedHeight(shortWindow ? 54 : 66);
    m_statsButton->setVisible(height() < 560);
    m_summary->setVisible(height() >= 560);
    m_summary->setFixedHeight(shortWindow ? 78 : 110);
    m_table->verticalHeader()->setDefaultSectionSize(shortWindow ? 51 : 59);
    QTimer::singleShot(0, this, &Window::sizeColumns);
}

void Window::sizeColumns()
{
    const int w = m_table->viewport()->width();
    if (w < 1)
        return;
    const int widths[] = {75, 138, 90, 68, 56, 56, 76, 79};
    int sum = 0;
    for (int val : widths)
        sum += val;
    for (int n = 0; n < HistoryModel::Columns; ++n)
        m_table->setColumnWidth(n, (w - 1) * widths[n] / sum);
}

void Window::refreshProfiles()
{
    QSignalBlocker block(m_history);
    m_history->clear();
    m_profiles = m_archive.players();
    m_noProfiles->setVisible(m_profiles.empty());
    m_history->setVisible(!m_profiles.empty());
    m_history->setMaximumHeight(qMax(62, int(m_profiles.size()) * 60 + 3));
    for (const auto &profile : m_profiles) {
        auto *item = new QListWidgetItem(profile.name, m_history);
        item->setToolTip(profile.name + " · 右键可置顶或移除");
        item->setData(Qt::UserRole,
                      platformLabel(profile.platform) + QString("  ·  %1 场").arg(profile.count));
        item->setData(Qt::UserRole + 1, profile.pinned);
        item->setSizeHint(QSize(120, 60));
        if (!m_example && profile.id == m_player.id && profile.platform == m_player.platform)
            m_history->setCurrentItem(item);
    }
}

void Window::showExample()
{
    if (m_sync.running())
        return;
    setDrawer(false);
    clearNavigation();
    viewExample("Northwind");
}

void Window::viewExample(const QString &name)
{
    m_example = true;
    m_player = {"steam", "example", name, {}};
    m_exampleButton->setChecked(true);
    m_heading->setText(name);
    m_heading->setToolTip("虚构的示例档案");
    m_tag->setText("离线示例");
    m_time->setText(name == "Northwind" ? "虚构对局" : "示例中的同队对局");
    m_refresh->setVisible(false);
    m_selected.clear();
    m_records.clear();
    // Switch perspective within the same synthetic matches. Demo names never leave the app.
    for (auto match : exampleMatches(m_demoTime)) {
        if (match.self.name != name) {
            auto it = std::find_if(match.teammates.begin(), match.teammates.end(),
                                   [&](const Member &member) { return member.name == name; });
            if (it == match.teammates.end())
                continue;
            std::swap(match.self, *it);
        }
        m_records.append(match);
    }
    m_name->clear();
    refreshProfiles();
    reloadRows(true);
    report("输入游戏昵称，可查询真实战绩。");
}

void Window::clearNavigation()
{
    m_back.clear();
    m_previous->hide();
}

void Window::rememberPlayer()
{
    Page page{m_player,   m_example,
              m_selected, m_squad->currentItem() ? m_squad->currentItem()->text() : QString(),
              {},         m_table->verticalScrollBar()->value()};
    for (auto *box : {m_days, m_map, m_mode, m_camera, m_type, m_result})
        page.filters << box->currentText();
    if (m_back.size() >= 32)
        m_back.removeFirst();
    m_back.append(page);
    m_previous->show();
    m_previous->setToolTip("返回 " + page.player.name + "　Alt+←");
}

void Window::goBack()
{
    if (m_back.empty())
        return;
    if (m_sync.running())
        m_sync.cancel();
    setDrawer(false);
    const auto page = m_back.takeLast();
    if (page.example)
        viewExample(page.player.name);
    else
        selectProfile(page.player);
    int i = 0;
    for (auto *box : {m_days, m_map, m_mode, m_camera, m_type, m_result}) {
        QSignalBlocker block(box);
        box->setCurrentText(page.filters.at(i++));
    }
    {
        QSignalBlocker block(m_squad);
        auto items = m_squad->findItems(page.teammate, Qt::MatchExactly);
        m_squad->setCurrentItem(items.value(0));
    }
    m_selected = page.match;
    filterRows();
    m_table->verticalScrollBar()->setValue(page.scroll);
    m_previous->setVisible(!m_back.empty());
    if (!m_back.empty())
        m_previous->setToolTip("返回 " + m_back.constLast().player.name + "　Alt+←");
}

void Window::visitTeammate(const Member &member)
{
    if (!member.queryable())
        return;
    const Member mate = member;
    setDrawer(false);
    if (m_sync.running())
        m_sync.cancel();
    if (m_example) {
        rememberPlayer();
        viewExample(mate.name);
        return;
    }
    const QString platform = platforms().contains(mate.platform) ? mate.platform : m_player.platform;
    const QString account = mate.account.startsWith("account.") ? mate.account : QString();
    if (m_key.isEmpty()) {
        for (const auto &profile : std::as_const(m_profiles)) {
            if (profile.platform == platform &&
                (account.isEmpty() ? profile.name == mate.name : profile.id == account)) {
                rememberPlayer();
                selectProfile(profile);
                return;
            }
        }
    }
    m_platform->setCurrentIndex(m_platform->findData(platform));
    m_name->setText(mate.name);
    query(false, account, true);
}

void Window::selectProfile(const Player &profile, bool updateSearch)
{
    const auto pl = profile;
    const bool same = !m_example && pl.platform == m_player.platform && pl.id == m_player.id;
    m_example = false;
    m_exampleButton->setChecked(false);
    m_player = pl;
    m_heading->setText(QFontMetrics(m_heading->font()).elidedText(pl.name, Qt::ElideRight, 290));
    m_heading->setToolTip(pl.name);
    m_tag->setText(platformLabel(pl.platform));
    m_time->setText("上次查询  " + pl.synced.toLocalTime().toString("MM/dd  HH:mm"));
    m_refresh->setVisible(true);
    if (updateSearch) {
        m_name->setText(pl.name);
        m_platform->setCurrentIndex(m_platform->findData(pl.platform));
    }
    if (!same)
        m_selected.clear();
    if (m_loadingPlayer)
        refreshProfiles();
    else {
        QSignalBlocker block(m_history);
        for (int i = 0; i < m_profiles.size(); ++i)
            if (m_profiles[i].platform == pl.platform && m_profiles[i].id == pl.id)
                m_history->setCurrentRow(i);
    }
    reloadRows(!same);
    report("本地档案  ·  刷新可同步近 14 天对局");
}

void Window::profileMenu(QPoint point)
{
    if (m_sync.running())
        return;
    const auto idx = m_history->indexAt(point);
    if (!idx.isValid())
        return;
    const auto profile = m_profiles.at(idx.row());
    QMenu menu(this);
    auto *pin = menu.addAction(art::icon(Symbol::Favorite), profile.pinned ? "取消置顶" : "置顶档案");
    auto *remove = menu.addAction(art::icon(Symbol::Delete), "删除本地档案…");
    const auto *choice = menu.exec(m_history->viewport()->mapToGlobal(point));
    if (choice == pin) {
        if (!m_archive.pin(profile, !profile.pinned))
            report("无法更新档案。", true);
        refreshProfiles();
    } else if (choice == remove) {
        if (!confirmRemoval(this, profile))
            return;
        if (!m_archive.remove(profile)) {
            report("无法删除档案。", true);
            return;
        }
        clearNavigation();
        const bool current = m_player.id == profile.id && m_player.platform == profile.platform;
        refreshProfiles();
        if (current) {
            if (m_profiles.isEmpty())
                showExample();
            else
                selectProfile(m_profiles.first());
        }
    }
}

void Window::lookup(const QString &platform, const QString &name)
{
    if (m_sync.running())
        return;
    m_platform->setCurrentIndex(m_platform->findData(platform));
    m_name->setText(name);
    query(false);
}

void Window::query(bool refresh, const QString &account, bool fromTeammate)
{
    if (m_sync.running() || (refresh && m_example))
        return;
    const auto platform = refresh ? m_player.platform : m_platform->currentData().toString();
    const auto nick = refresh ? m_player.name : m_name->text().trimmed();
    if (!acceptableName(nick)) {
        report("请输入一个游戏内昵称。", true);
        m_name->setFocus();
        return;
    }
    if (m_key.isEmpty()) {
        changeKey();
        if (m_key.isEmpty())
            return;
    }
    m_loadingPlayer = false;
    m_fromTeammate = fromTeammate;
    m_followFirst = !refresh || m_table->currentIndex().row() <= 0;
    setBusy(true);
    report("正在查询 " + nick + " …");
    m_network->setProxy(m_direct ? QNetworkProxy::NoProxy : QNetworkProxy::DefaultProxy);
    m_sync.start(platform, nick, m_key, refresh ? m_player.id : account);
}

void Window::changeKey()
{
    setDrawer(false);
    KeyDialog dialog(m_key, m_direct, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const auto key = dialog.value();
    m_key = key;
    m_direct = dialog.direct();
    updateKeyLabel();
    report(m_key.isEmpty() ? "未配置密钥，仍可浏览本地档案。" : "密钥已应用，可开始查询。");
}

void Window::updateKeyLabel()
{
    const bool set = !m_key.isEmpty();
    m_keyState->setText(set ? "  密钥已配置" : "  设置 API Key");
    m_keyState->setIcon(art::icon(Symbol::Key, set ? QColor("#7bdcbd") : QColor("#bcc9e6")));
    m_keyState->setToolTip(set ? "密钥仅在本次运行中有效　Ctrl+," : "密钥与连接设置　Ctrl+,");
}

void Window::setBusy(bool busy)
{
    m_name->setEnabled(!busy);
    m_platform->setEnabled(!busy);
    m_keyButton->setEnabled(!busy);
    m_keyState->setEnabled(!busy);
    m_exampleButton->setEnabled(!busy);
    m_refresh->setEnabled(!busy);
    m_history->setEnabled(!busy);
    m_search->setText(busy ? " 停止" : " 查询");
    m_search->setToolTip(busy ? "停止同步　Esc" : "按昵称同步近 14 天对局");
    m_search->setIcon(art::icon(busy ? Symbol::Cancel : Symbol::Search, QColor("#ffffff")));
    m_progress->setRange(0, 0);
    m_progress->setVisible(busy);
}

void Window::report(const QString &message, bool error)
{
    m_message->setText(message);
    m_message->setToolTip(message);
    m_message->setStyleSheet(error ? "color:#ffa2a6;" : "color:#a7b5ce;");
}

void Window::updateSquad(bool reset)
{
    QSignalBlocker block(m_squad);
    const QString selected =
        !reset && m_squad->currentItem() ? m_squad->currentItem()->text() : QString();
    m_squad->clear();
    m_members.clear();
    QHash<QString, int> counts;
    for (const auto &m : std::as_const(m_records)) {
        QSet<QString> members;
        for (const auto &mate : m.teammates)
            if (!mate.name.isEmpty()) {
                members.insert(mate.name);
                // Archive rows are newest first. Prefer a known ID over a legacy name-only record.
                if (!m_members.contains(mate.name) ||
                    (m_members.value(mate.name).account.isEmpty() && !mate.account.isEmpty()))
                    m_members.insert(mate.name, mate);
            }
        for (const auto &nick : members)
            ++counts[nick];
    }
    QStringList names = counts.keys();
    std::sort(names.begin(), names.end(), [&counts](const QString &a, const QString &b) {
        const int x = counts.value(a), y = counts.value(b);
        return x == y ? a < b : x > y;
    });
    for (const auto &nick : names) {
        auto *item = new QListWidgetItem(nick, m_squad);
        item->setSizeHint({120, 38});
        item->setData(Qt::UserRole, counts.value(nick));
        const bool clickable = m_members.value(nick).queryable();
        item->setData(Qt::UserRole + 1, clickable);
        item->setToolTip(nick +
                         (clickable ? " · 点击昵称查看战绩，点击场次筛选" : " · 点击筛选同队对局"));
        if (!selected.isEmpty() && nick == selected)
            m_squad->setCurrentItem(item);
    }
    m_squadBox->setVisible(!counts.empty());
    m_squadBox->setMaximumHeight(56 + 38 * int(names.size()));
    if (m_squad->currentItem())
        m_squad->scrollToItem(m_squad->currentItem());
}

void Window::reloadRows(bool reset)
{
    if (!m_example)
        m_records = m_archive.matches(m_player);
    updateSquad(reset);
    QStringList maps, types;
    for (const auto &m : std::as_const(m_records)) {
        if (!maps.contains(m.mapLabel()))
            maps.append(m.mapLabel());
        if (!types.contains(m.typeLabel()))
            types.append(m.typeLabel());
    }
    maps.sort();
    types.sort();
    refill(m_map, maps, reset);
    refill(m_type, types, reset);
    if (reset) {
        for (auto *picker : {m_days, m_camera, m_mode, m_result}) {
            QSignalBlocker block(picker);
            picker->setCurrentIndex(0);
        }
    }
    filterRows();
}

void Window::filterRows()
{
    const auto mate = m_squad->currentItem() ? m_squad->currentItem()->text() : QString();
    m_allMates->setEnabled(!mate.isEmpty());
    m_allMates->setText(mate.isEmpty() ? "场次" : "清除筛选");
    const Filter filter{m_days->currentData().toInt(),
                        m_map->currentIndex() ? m_map->currentText() : QString(),
                        m_camera->currentIndex() ? m_camera->currentText() : QString(),
                        m_type->currentIndex() ? m_type->currentText() : QString(),
                        m_mode->currentData().toInt(),
                        Filter::Result(m_result->currentData().toInt()),
                        mate};
    m_reset->setEnabled(!mate.isEmpty() || filter.days || !filter.map.isEmpty() ||
                        !filter.perspective.isEmpty() || !filter.kind.isEmpty() || filter.team ||
                        filter.result != Filter::Any);
    QList<Match> filtered;
    const auto now = QDateTime::currentDateTimeUtc();
    for (const auto &m : std::as_const(m_records))
        if (filter.accepts(m, now))
            filtered.append(m);
    const auto wanted = (m_sync.running() && m_followFirst) ? QString() : m_selected;
    const auto hasRows = !filtered.empty();
    m_summary->setMatches(filtered);
    m_counter->setText(QString("%1 场").arg(filtered.size()));
    m_table->setVisible(hasRows);
    m_empty->setVisible(!hasRows);
    if (!hasRows) {
        const bool noRecords = m_records.empty();
        m_noGames->setText(!noRecords         ? "没有符合当前筛选条件的对局"
                           : m_sync.running() ? "正在同步对局…"
                                              : "暂无本地对局，刷新可查近 14 天记录");
        m_recover->setVisible(!noRecords || !m_sync.running());
        m_recover->setText(noRecords ? " 刷新档案" : " 重置筛选");
        m_recover->setIcon(art::icon(noRecords ? Symbol::Refresh : Symbol::Reset));
        m_recover->setAccessibleName(m_recover->text().trimmed());
    }
    m_model->setRows(std::move(filtered));
    m_export->setEnabled(hasRows);
    m_view->setEnabled(hasRows);
    m_copy->setEnabled(hasRows);
    m_statsButton->setEnabled(hasRows);
    focusMatch(wanted);
    QTimer::singleShot(0, this, &Window::sizeColumns);
}

void Window::focusMatch(const QString &id)
{
    int row = 0;
    const auto &list = m_model->rows();
    if (list.empty()) {
        showRow(-1);
        return;
    }
    for (int i = 0; i < list.size(); ++i)
        if (list.at(i).id == id) {
            row = i;
            break;
        }
    m_table->selectRow(row);
    m_table->scrollTo(m_model->index(row, 0));
    showRow(row);
}

void Window::showRow(int row)
{
    const auto &list = m_model->rows();
    const Match m = row >= 0 && row < list.size() ? list.at(row) : Match{};
    m_detail->setMatch(m);
    m_selected = m.id;
    m_summary->select(m.id);
}

void Window::openStats()
{
    QDialog dialog(this);
    dialog.setWindowTitle("战绩统计 · " + m_player.name);
    darkTitleBar(&dialog);
    auto *layout = new QVBoxLayout(&dialog);
    auto *stats = new Metrics;
    stats->setMatches(m_model->rows());
    stats->select(m_selected);
    connect(stats, &Metrics::jumpTo, &dialog, [&](const QString &id) {
        m_followFirst = false;
        focusMatch(id);
        dialog.accept();
    });
    layout->addWidget(stats);
    dialog.setFixedSize(qBound(610, width() - 38, 950), 134);
    dialog.exec();
}

void Window::openDetails()
{
    const int row = m_table->currentIndex().row();
    if (row < 0 || row >= m_model->rows().size())
        return;
    const Match game = m_model->rows().at(row);
    QDialog dialog(this);
    dialog.setWindowTitle("单局详情  ·  " + m_player.name);
    dialog.setObjectName("matchDialog");
    darkTitleBar(&dialog);
    std::optional<Member> target;
    auto *layout = new QVBoxLayout(&dialog);
    auto *area = new QScrollArea;
    auto *detail = new Detail;
    detail->setMatch(game);
    connect(detail, &Detail::teammateRequested, &dialog, [&](Member member) {
        target = member;
        dialog.accept();
    });
    area->setWidgetResizable(true);
    area->setWidget(detail);
    layout->addWidget(area);
    auto *copy = button(" 复制对局 ID", Symbol::Copy);
    connect(copy, &QPushButton::clicked, &dialog, [game, copy] {
        QApplication::clipboard()->setText(game.id);
        copy->setText(" 已复制");
    });
    auto *actions = new QHBoxLayout;
    actions->addWidget(copy);
    actions->addStretch();
    auto *close = new QPushButton("关闭");
    close->setObjectName("primary");
    close->setCursor(Qt::PointingHandCursor);
    close->setMinimumWidth(82);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    actions->addWidget(close);
    layout->addLayout(actions);
    dialog.resize(404, qMin(detail->minimumHeight() + 183, screen()->availableGeometry().height() - 74));
    dialog.exec();
    if (target)
        visitTeammate(*target);
}

void Window::copyId()
{
    if (m_selected.isEmpty())
        return;
    QApplication::clipboard()->setText(m_selected);
    report("已复制对局 ID。");
}

void Window::saveCsv()
{
    if (m_model->rows().isEmpty())
        return;
    const auto bytes = csv(m_player, m_model->rows());
    const auto folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const auto name = QString("DropLog-%1%2.csv")
                          .arg(m_example ? "example-" : "", QDate::currentDate().toString(Qt::ISODate));
    const auto path = QFileDialog::getSaveFileName(this, "导出当前对局", QDir(folder).filePath(name),
                                                   "CSV 文件 (*.csv)");
    if (path.isEmpty())
        return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        report("导出失败，请确认文件未被占用且目录可写。", true);
        return;
    }
    report("CSV 导出成功。");
}

void Window::about()
{
    showGuide(this);
}
} // namespace dl
