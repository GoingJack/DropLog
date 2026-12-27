#include "window.h"
#include "art.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFileDialog>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QMenu>
#include <QMessageBox>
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
    b->setIcon(art::icon(icon, style == "primary" ? QColor("#20190e") : QColor("#b4c1d2")));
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

Window::Window(Archive &archive, QByteArray key)
    : m_archive(archive), m_sync(archive, m_network), m_key(std::move(key))
{
    setWindowTitle("DropLog  ·  PUBG 战绩助手");
    setWindowIcon(QIcon(art::mark(128)));
    setMinimumSize(940, 610);
    auto *central = new QWidget;
    auto *layout = new QHBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_side = sidebar();
    layout->addWidget(m_side);
    auto *right = new QVBoxLayout;
    right->setSpacing(0);
    right->addWidget(toolbar());
    right->addWidget(dashboard(), 1);
    layout->addLayout(right, 1);
    setCentralWidget(central);
    const QSize available = screen()->availableGeometry().size();
    resize(qMin(1390, available.width() - 60), qMin(860, available.height() - 85));

    connect(&m_sync, &Sync::identified, this, [this](const Player &pl, int) {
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
        m_name->setFocus();
        m_name->selectAll();
    });
    shortcut(QKeySequence("Ctrl+,"), [this] { m_keyButton->click(); });
    shortcut(QKeySequence("Ctrl+E"), [this] { m_export->click(); });
    shortcut(QKeySequence("F5"), [this] { m_refresh->click(); });
    shortcut(QKeySequence(Qt::Key_Escape), [this] { m_sync.cancel(); });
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
    side->setFixedWidth(204);
    auto *col = new QVBoxLayout(side);
    col->setContentsMargins(13, 20, 13, 15);
    col->setSpacing(5);
    auto *logo = new QHBoxLayout;
    logo->setContentsMargins(5, 0, 3, 0);
    logo->setSpacing(10);
    auto *icon = new QLabel;
    icon->setPixmap(art::mark(108).scaled(36, 36, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    logo->addWidget(icon);
    auto *brand = new QVBoxLayout;
    brand->setSpacing(1);
    auto *name = label("DropLog", 22, "#f5f6f8", QFont::Bold);
    name->setFont(uiFont(23, QFont::Bold, true));
    brand->addWidget(name);
    brand->addWidget(label("PUBG 战绩助手", 11, "#94a0b1"));
    logo->addLayout(brand);
    logo->addStretch();
    col->addLayout(logo);
    col->addSpacing(24);
    auto *header = new QHBoxLayout;
    header->setContentsMargins(8, 0, 6, 0);
    auto *folder = new QLabel;
    folder->setPixmap(art::icon(Symbol::Archive).pixmap(16, 16));
    header->addWidget(folder);
    header->addWidget(label("本地档案", 13, "#aebac9", QFont::Medium));
    header->addStretch();
    col->addLayout(header);
    col->addSpacing(3);
    m_noProfiles = label("查询玩家后，对局会自动保存在这台电脑上。", 12, "#8a98ab");
    m_noProfiles->setWordWrap(true);
    m_noProfiles->setContentsMargins(9, 5, 9, 8);
    col->addWidget(m_noProfiles);
    m_history = new QListWidget;
    m_history->setObjectName("profiles");
    m_history->setAccessibleName("本地玩家档案");
    m_history->setItemDelegate(new ProfileDelegate(m_history));
    m_history->setMouseTracking(true);
    m_history->setSpacing(0);
    m_history->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_history->setContextMenuPolicy(Qt::CustomContextMenu);
    m_history->setCursor(Qt::PointingHandCursor);
    connect(m_history, &QListWidget::customContextMenuRequested, this, &Window::profileMenu);
    connect(m_history, &QListWidget::currentRowChanged, this, [this](int i) {
        if (i < 0 || i >= m_profiles.size() || m_sync.running())
            return;
        const auto profile = m_profiles.at(i);
        selectProfile(profile);
    });
    col->addWidget(m_history, 2);
    m_squadBox = new QWidget;
    auto *roster = new QVBoxLayout(m_squadBox);
    roster->setContentsMargins(0, 6, 0, 8);
    roster->setSpacing(5);
    roster->addWidget(line());
    auto *caption = new QHBoxLayout;
    caption->setContentsMargins(9, 1, 4, 0);
    caption->addWidget(label("同队筛选", 13, "#aebac9", QFont::Medium));
    caption->addStretch();
    m_allMates = new QPushButton("全部");
    m_allMates->setObjectName("link");
    m_allMates->setCursor(Qt::PointingHandCursor);
    m_allMates->setToolTip("取消同队玩家筛选");
    caption->addWidget(m_allMates);
    roster->addLayout(caption);
    m_squad = new QListWidget;
    m_squad->setObjectName("squad");
    m_squad->setItemDelegate(new SquadDelegate(m_squad));
    m_squad->setMouseTracking(true);
    m_squad->setAccessibleName("按同队玩家昵称筛选");
    m_squad->setCursor(Qt::PointingHandCursor);
    m_squad->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_squad->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    roster->addWidget(m_squad, 1);
    col->addWidget(m_squadBox, 3);
    col->addStretch(1);
    connect(m_squad, &QListWidget::currentRowChanged, this, &Window::filterRows);
    connect(m_allMates, &QPushButton::clicked, this, [this] {
        m_squad->setCurrentRow(-1);
        m_squad->scrollToTop();
    });
    m_exampleButton = button("  离线示例", Symbol::Sample, "浏览虚构的示例对局", "nav");
    m_exampleButton->setObjectName("nav");
    m_exampleButton->setCheckable(true);
    connect(m_exampleButton, &QPushButton::clicked, this, &Window::showExample);
    col->addWidget(m_exampleButton);
    auto *help = button("  使用说明", Symbol::Help, "关于 DropLog 和快捷键", "nav");
    connect(help, &QPushButton::clicked, this, &Window::about);
    col->addWidget(help);
    col->addSpacing(6);
    col->addWidget(line());
    col->addSpacing(8);
    m_keyButton = button("  密钥设置", Symbol::Key, "配置 API Key　Ctrl+,", "nav");
    connect(m_keyButton, &QPushButton::clicked, this, &Window::changeKey);
    col->addWidget(m_keyButton);
    m_keyState = label("", 11, "#8fa0b5");
    m_keyState->setContentsMargins(12, 0, 0, 4);
    col->addWidget(m_keyState);
    return side;
}

QWidget *Window::toolbar()
{
    auto *bar = new QWidget;
    bar->setObjectName("toolbar");
    bar->setFixedHeight(74);
    auto *row = new QHBoxLayout(bar);
    row->setContentsMargins(24, 0, 24, 0);
    row->setSpacing(10);
    auto *box = new QWidget;
    box->setObjectName("searchBox");
    box->setFixedHeight(42);
    box->setMaximumWidth(510);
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
    m_name->setPlaceholderText("输入游戏内昵称");
    m_name->setMaxLength(64);
    m_name->setClearButtonEnabled(true);
    m_name->setObjectName("nickname");
    m_name->setAccessibleName("游戏内昵称");
    m_name->setFont(uiFont(14));
    m_name->setToolTip("使用游戏内昵称，不是 Steam 数字 ID　Ctrl+K");
    connect(m_name, &QLineEdit::returnPressed, this, [this] { query(false); });
    field->addWidget(m_name, 1);
    row->addWidget(box, 5);
    m_search = button(" 查询", Symbol::Search, "按昵称同步近 14 天对局", "primary");
    m_search->setFixedHeight(42);
    m_search->setFixedWidth(103);
    connect(m_search, &QPushButton::clicked, this, [this] {
        if (m_sync.running())
            m_sync.cancel();
        else
            query(false);
    });
    row->addWidget(m_search);
    row->addStretch(1);
    m_message = label("", 12, "#97a6bc");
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
    col->setContentsMargins(24, 0, 24, 18);
    col->setSpacing(0);
    m_progress = new QProgressBar;
    m_progress->setTextVisible(false);
    m_progress->setFixedHeight(3);
    m_progress->hide();
    col->addWidget(m_progress);
    auto *row = new QHBoxLayout;
    row->setContentsMargins(0, 16, 0, 16);
    row->setSpacing(10);
    m_heading = label("", 25, "#f3f6fa", QFont::Bold);
    m_heading->setFont(uiFont(26, QFont::Bold, true));
    m_heading->setMaximumWidth(300);
    m_heading->setTextInteractionFlags(Qt::TextSelectableByMouse);
    row->addWidget(m_heading);
    m_tag = label("", 11, "#ffc054", QFont::Medium);
    m_tag->setStyleSheet(
        "color:#ffd080;background:#352d23;border:1px solid #55432a;border-radius:5px;padding:3px 7px;");
    row->addWidget(m_tag, 0, Qt::AlignVCenter);
    m_time = label("", 12, "#8f9caf");
    row->addWidget(m_time);
    row->addStretch();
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
    controls->setContentsMargins(0, 20, 0, 12);
    controls->setSpacing(8);
    controls->addWidget(label("历史对局", 18, "#eef2f7", QFont::DemiBold));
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
    auto *clear = button("", Symbol::Filter, "重置所有筛选", "flat");
    clear->setObjectName("resetFilters");
    connect(clear, &QPushButton::clicked, this, [this] { reloadRows(true); });
    controls->addWidget(clear);
    col->addLayout(controls);
    auto *both = new QHBoxLayout;
    both->setSpacing(15);
    both->addWidget(makeHistory(), 1);
    m_scroll = new QScrollArea;
    m_scroll->setWidgetResizable(true);
    m_scroll->setFixedWidth(312);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_detail = new Detail;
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
    col->setContentsMargins(1, 6, 1, 3);
    col->setSpacing(0);
    m_table = new QTableView;
    m_table->setObjectName("games");
    m_table->setAccessibleName("历史对局");
    m_model = new HistoryModel(this);
    m_table->setModel(m_model);
    m_table->setItemDelegate(new MatchDelegate(m_table));
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setShowGrid(false);
    m_table->setMouseTracking(true);
    m_table->setWordWrap(false);
    m_table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(57);
    auto *header = m_table->horizontalHeader();
    header->setFixedHeight(32);
    header->setMinimumSectionSize(38);
    header->setSectionResizeMode(QHeaderView::Fixed);
    header->setStretchLastSection(true);
    header->setSectionsClickable(true);
    header->setFont(uiFont(12, QFont::Medium));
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
    m_noGames = label("", 14, "#9daabc");
    m_noGames->setAlignment(Qt::AlignCenter);
    m_noGames->setWordWrap(true);
    col->addWidget(m_noGames, 1);
    col->addWidget(line());
    auto *footer = new QHBoxLayout;
    footer->setContentsMargins(12, 0, 6, 0);
    footer->addWidget(label("时间按本地时区显示", 11, "#8c9aae"));
    footer->addStretch();
    m_view = button(" 单局详情", Symbol::Eye, "在独立窗口查看选中的对局", "flat");
    connect(m_view, &QPushButton::clicked, this, &Window::openDetails);
    footer->addWidget(m_view);
    auto *copy = button(" 复制 ID", Symbol::Copy, "复制选中的对局 ID", "flat");
    connect(copy, &QPushButton::clicked, this, &Window::copyId);
    footer->addWidget(copy);
    col->addLayout(footer);
    return card;
}

void Window::resizeEvent(QResizeEvent *e)
{
    QMainWindow::resizeEvent(e);
    if (!m_scroll)
        return;
    m_side->setFixedWidth(width() < 1120 ? 174 : 204);
    m_scroll->setVisible(width() >= 1230);
    m_scroll->setFixedWidth(qBound(280, (width() - 200) / 4 + 20, 380));
    m_time->setVisible(width() >= 1040);
    m_counter->setVisible(width() >= 1050);
    const bool compact = width() < 1060;
    for (auto *box : {m_map, m_mode, m_camera, m_type})
        box->setFixedWidth(compact ? 88 : 98);
    m_days->setFixedWidth(compact ? 91 : 105);
    m_result->setFixedWidth(compact ? 96 : 105);
    QTimer::singleShot(0, this, &Window::sizeColumns);
}

void Window::sizeColumns()
{
    const int w = m_table->viewport()->width();
    if (w < 1)
        return;
    const int widths[] = {73, 126, 98, 68, 57, 58, 78, 76};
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
    m_example = true;
    m_player = {"steam", "example", "Northwind", {}};
    m_exampleButton->setChecked(true);
    m_heading->setText(m_player.name);
    m_heading->setToolTip("虚构的示例档案");
    m_tag->setText("示例数据");
    m_time->setText("离线预览 · 虚构对局");
    m_refresh->setVisible(false);
    m_selected.clear();
    m_records = exampleMatches(QDateTime::currentDateTimeUtc());
    m_name->clear();
    refreshProfiles();
    reloadRows(true);
    report(m_key.isEmpty() ? "输入游戏昵称并配置密钥，查询真实战绩。" : "输入游戏昵称，查询真实战绩。");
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
        if (QMessageBox::question(
                this, "删除本地档案",
                QString("删除 %1 的 %2 场本地记录？超过 14 天的对局可能无法从官方重新获取。")
                    .arg(profile.name)
                    .arg(profile.count),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        if (!m_archive.remove(profile)) {
            report("无法删除档案。", true);
            return;
        }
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

void Window::query(bool refresh)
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
    m_followFirst = !refresh || m_table->currentIndex().row() <= 0;
    setBusy(true);
    report("正在查询 " + nick + " …");
    m_network.setProxy(m_direct ? QNetworkProxy::NoProxy : QNetworkProxy::DefaultProxy);
    m_sync.start(platform, nick, m_key, refresh ? m_player.id : QString());
}

void Window::changeKey()
{
    KeyDialog dialog(m_key, m_direct, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    const auto key = dialog.value();
    if (key.contains(' ') || key.contains('\r') || key.contains('\n')) {
        report("密钥中含空格或换行，请检查后重试。", true);
        return;
    }
    m_key = key;
    m_direct = dialog.direct();
    updateKeyLabel();
    report(m_key.isEmpty() ? "未配置密钥，仍可浏览本地档案。" : "密钥已应用，可开始查询。");
}

void Window::updateKeyLabel()
{
    const bool set = !m_key.isEmpty();
    m_keyState->setText(set ? "●   已配置  ·  仅本次运行" : "○   未配置 API Key");
    m_keyState->setStyleSheet(set ? "color:#6ed6b0;" : "color:#a3afbf;");
}

void Window::setBusy(bool busy)
{
    m_name->setEnabled(!busy);
    m_platform->setEnabled(!busy);
    m_keyButton->setEnabled(!busy);
    m_exampleButton->setEnabled(!busy);
    m_refresh->setEnabled(!busy);
    m_history->setEnabled(!busy);
    m_search->setText(busy ? " 停止" : " 查询");
    m_search->setToolTip(busy ? "停止同步　Esc" : "按昵称同步近 14 天对局");
    m_search->setIcon(art::icon(busy ? Symbol::Cancel : Symbol::Search, QColor("#21190c")));
    m_progress->setRange(0, 0);
    m_progress->setVisible(busy);
}

void Window::report(const QString &message, bool error)
{
    m_message->setText(message);
    m_message->setToolTip(message);
    m_message->setStyleSheet(error ? "color:#ff9c85;" : "color:#9caabd;");
}

void Window::updateSquad(bool reset)
{
    QSignalBlocker block(m_squad);
    const QString selected =
        !reset && m_squad->currentItem() ? m_squad->currentItem()->text() : QString();
    m_squad->clear();
    QHash<QString, int> counts;
    for (const auto &m : std::as_const(m_records)) {
        QSet<QString> members;
        for (const auto &mate : m.teammates)
            if (!mate.name.isEmpty())
                members.insert(mate.name);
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
        item->setSizeHint({120, 35});
        item->setData(Qt::UserRole, counts.value(nick));
        item->setToolTip(nick + QString(" · 全部档案中同队 %1 场").arg(counts.value(nick)));
        if (!selected.isEmpty() && nick == selected)
            m_squad->setCurrentItem(item);
    }
    m_squadBox->setVisible(!counts.empty());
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
    m_allMates->setText(mate.isEmpty() ? "全部" : "清除");
    const Filter filter{m_days->currentData().toInt(),
                        m_map->currentIndex() ? m_map->currentText() : QString(),
                        m_camera->currentIndex() ? m_camera->currentText() : QString(),
                        m_type->currentIndex() ? m_type->currentText() : QString(),
                        m_mode->currentData().toInt(),
                        Filter::Result(m_result->currentData().toInt()),
                        mate};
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
    m_noGames->setVisible(!hasRows);
    m_noGames->setText(!m_records.empty() ? "没有符合筛选条件的对局。\n请调整筛选条件，或点击漏斗重置。"
                       : m_sync.running() ? "正在同步对局…"
                                          : "暂无本地对局，刷新可查近 14 天记录。");
    m_model->setRows(std::move(filtered));
    m_export->setEnabled(hasRows);
    m_view->setEnabled(hasRows);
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

void Window::openDetails()
{
    const int row = m_table->currentIndex().row();
    if (row < 0 || row >= m_model->rows().size())
        return;
    const Match game = m_model->rows().at(row);
    QDialog dialog(this);
    dialog.setWindowTitle("单局详情  ·  " + m_player.name);
    auto *layout = new QVBoxLayout(&dialog);
    auto *area = new QScrollArea;
    auto *detail = new Detail;
    detail->setMatch(game);
    area->setWidgetResizable(true);
    area->setWidget(detail);
    layout->addWidget(area);
    auto *copy = button(" 复制对局 ID", Symbol::Copy);
    connect(copy, &QPushButton::clicked, &dialog, [game, copy] {
        QApplication::clipboard()->setText(game.id);
        copy->setText(" 已复制");
    });
    layout->addWidget(copy);
    dialog.resize(390, qMin(670, screen()->availableGeometry().height() - 90));
    dialog.exec();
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
    QMessageBox box(this);
    box.setWindowTitle("DropLog  " + QString(DROPLOG_VERSION));
    box.setTextFormat(Qt::PlainText);
    box.setText(
        "输入游戏内昵称，按回车查询。未配置密钥时会提示输入。\n\n"
        "官方只提供近 14 天的单局数据。定期刷新可以保留更早的已查记录。"
        "点击左侧档案可离线查看，右键可置顶或删除。\n\n"
        "统计随筛选更新。点击柱形图定位对局，双击表格打开详情。\n"
        "Ctrl+K 搜索    Ctrl+, 密钥    F5 刷新    Esc 停止    Ctrl+E 导出\n\n"
        "本地档案目录\n" +
        QDir::toNativeSeparators(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)) +
        "\n\n本软件动态链接 Qt（LGPL v3），许可详见 THIRD_PARTY.md。"
        "\n非官方开源项目，与 KRAFTON 无隶属关系。"
        "\nPUBG, PLAYERUNKNOWN’S BATTLEGROUNDS and all related logos are trademarks of PUBG Corporation "
        "or its affiliates.");
    box.exec();
}
} // namespace dl
