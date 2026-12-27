#include "widgets.h"
#include "art.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QListView>
#include <QMouseEvent>
#include <QPainterPath>
#include <QStyleFactory>
#include <QToolTip>
#include <QUrl>
#include <algorithm>

namespace dl
{
namespace
{
const QColor ink("#edf1f6"), soft("#a4b0c0"), muted("#8996a8"), gold("#ffc054"), panel("#191f28"),
    edge("#2b3340"), mint("#6ed6b0");

void text(QPainter &p, const QRect &r, const QString &s, QColor c, int size, int weight = QFont::Normal,
          Qt::Alignment align = Qt::AlignLeft | Qt::AlignVCenter, bool numeric = false)
{
    p.setPen(c);
    p.setFont(uiFont(size, weight, numeric));
    p.drawText(r, align, p.fontMetrics().elidedText(s, Qt::ElideRight, r.width()));
}

void panelBox(QPainter &p, const QRect &r, QColor fill, QColor border, int radius)
{
    p.setPen(QPen(border, 1));
    p.setBrush(fill);
    p.drawRoundedRect(QRectF(r).adjusted(.5, .5, -.5, -.5), radius, radius);
}

QString matchInfo(const Match &m)
{
    return m.played.toLocalTime().toString("yyyy-MM-dd HH:mm") + "   " + m.mapLabel() + "   " +
           m.typeLabel() + " · " + m.modeLabel();
}
} // namespace

QFont uiFont(int pixels, int weight, bool numeric)
{
    QFont font;
#ifdef Q_OS_WIN
    font.setFamily(numeric ? "Segoe UI" : "Microsoft YaHei UI");
#elif defined(Q_OS_MACOS)
    font.setFamily(numeric ? "Helvetica Neue" : "PingFang SC");
#else
    font.setFamily(numeric ? "DejaVu Sans" : "Noto Sans CJK SC");
#endif
    font.setPixelSize(pixels);
    font.setWeight(QFont::Weight(weight));
    return font;
}

QLabel *label(const QString &value, int size, const QString &color, int weight)
{
    auto *l = new QLabel(value);
    l->setTextFormat(Qt::PlainText);
    l->setFont(uiFont(size, weight));
    l->setStyleSheet("color:" + color + ";background:transparent;");
    return l;
}

void styleApp()
{
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    QApplication::setFont(uiFont(13));
    auto palette = qApp->palette();
    palette.setColor(QPalette::Window, QColor("#10141b"));
    palette.setColor(QPalette::WindowText, ink);
    palette.setColor(QPalette::Text, ink);
    palette.setColor(QPalette::PlaceholderText, muted);
    palette.setColor(QPalette::Base, panel);
    palette.setColor(QPalette::AlternateBase, edge);
    palette.setColor(QPalette::Button, edge);
    palette.setColor(QPalette::ButtonText, ink);
    palette.setColor(QPalette::Highlight, QColor("#654c25"));
    palette.setColor(QPalette::HighlightedText, ink);
    palette.setColor(QPalette::Disabled, QPalette::Text, muted);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, muted);
    qApp->setPalette(palette);
    qApp->setStyleSheet(R"(
        QMainWindow, QDialog, QMessageBox {background:#10141b;}
        QWidget#side {background:#151a22;border-right:1px solid #282f39;}
        QWidget#toolbar {border-bottom:1px solid #262e39;background:#121720;}
        QWidget#searchBox, QLineEdit#apiKey {
            background:#1b212b; border:1px solid #343e4d;border-radius:8px;
        }
        QLineEdit#apiKey {padding:6px 10px;}
        QLineEdit#nickname {border:0;background:transparent;color:#f3f6fa;padding:1px;}
        QLineEdit#apiKey:focus {border:1px solid #ffc054;}
        QPushButton {background:#1c232d;color:#dce3ee;border:1px solid #343e4c;
                     border-radius:7px; padding:0 13px; min-height:32px;}
        QPushButton:hover {background:#293341;color:white;border-color:#49596c;}
        QPushButton:pressed {background:#323c48;}
        QPushButton:disabled {color:#788495;background:#171c24;border-color:#272e39;}
        QPushButton:focus {border:1px solid #cd9947;}
        QPushButton#primary {background:#ffbf50;color:#21190c;border:1px solid #ffbf50;
                             font-weight:600;padding:0 18px;}
        QPushButton#primary:hover {background:#ffd17b;}
        QPushButton#primary:pressed {background:#e4a338;}
        QPushButton#primary:disabled {background:#80602d;border-color:#80602d;color:#21190c;}
        QPushButton#flat, QPushButton#nav {border:1px solid transparent;background:transparent;color:#acb7c7;}
        QPushButton#nav {padding:0 11px;text-align:left; min-height:37px;}
        QPushButton#flat:hover, QPushButton#nav:hover {color:#fff;background:#232b36;}
        QPushButton#flat:focus, QPushButton#nav:focus {border:1px solid #444f60;}
        QPushButton#nav:checked {background:#2b2926;color:#ffc054;}
        QPushButton#link {background:transparent;color:#ffbf50;border:0;text-align:left;padding:0;}
        QPushButton#link:hover {color:#ffdb9e;}
        QWidget#card {background:#191f28;border:1px solid #2c3440;border-radius:10px;}
        QListWidget#profiles, QListWidget#squad {outline:none; border:none; background:transparent;}
        QListWidget#squad::item {border-radius:6px;}
        QListWidget#squad::item:hover {background:#202734;}
        QListWidget#squad::item:selected {background:#463724;}
        QPushButton#link:disabled {color:#8592a6;}
        QTableView {outline:none;border:0;background:#191f28;selection-background-color:#33302a;}
        QHeaderView, QHeaderView::section {background:#1e2530;color:#9ba8ba;border:0;}
        QHeaderView::section:hover {color:#ffc054;background:#252e3a;}
        QTableCornerButton::section {background:#1e2530;border:none;}
        QComboBox {border:none;background:transparent;padding:0;}
        QComboBox QAbstractItemView, QMenu {background:#202834;color:#edf1f6;
            border:1px solid #394350;outline:none;selection-background-color:#364150;padding:4px;}
        QComboBox QAbstractItemView::item, QMenu::item {min-height:26px;padding:5px 10px;}
        QMenu::item:selected {background:#364150;}
        QComboBox::drop-down {border:0;width:22px;}
        QScrollArea {border:0;background:transparent;}
        QScrollBar:vertical {background:#171d26;width:7px;border:0;margin:0;}
        QScrollBar::handle:vertical {background:#424e5d;border-radius:3px;min-height:28px;}
        QScrollBar::handle:vertical:hover {background:#6a7a8c;}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
        QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical {background:transparent;}
        QToolTip {background:#28313f;color:#f2f5f9;border:1px solid #49566a;padding:5px;}
        QProgressBar {background:#28303d;border:none;border-radius:2px;}
        QProgressBar::chunk {background:#ffbe50;border-radius:2px;}
        QCheckBox {spacing:8px;color:#c6d0dd;}
        QFrame#rule {background:#2a3340;border:none;}
    )");
}

Picker::Picker(const QString &name, int width)
{
    setObjectName(name);
    setAccessibleName(name);
    setView(new QListView);
    setFixedSize(width, 34);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setMaxVisibleItems(12);
}

void Picker::wheelEvent(QWheelEvent *e)
{
    e->ignore();
}

void Picker::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool filter = objectName() != "platform";
    const bool selected = filter && currentIndex() > 0;
    if (filter)
        panelBox(p, rect(), selected ? QColor("#302b24") : panel,
                 (hasFocus() || selected) ? gold : (underMouse() ? muted : edge), 7);
    text(p, rect().adjusted(11, 0, -23, 0), currentText(),
         !isEnabled() ? muted
         : selected   ? gold
                      : ink,
         13);
    art::icon(art::Symbol::ArrowDown, selected ? gold : soft, 15).paint(&p, width() - 22, 10, 15, 15);
}

void ProfileDelegate::paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    const QRect r = o.rect.adjusted(0, 2, 0, -2);
    const bool active = o.state.testFlag(QStyle::State_Selected);
    if (active || o.state.testFlag(QStyle::State_MouseOver))
        panelBox(*p, r, active ? QColor("#312b23") : QColor("#202734"), active ? QColor("#57442b") : edge,
                 8);
    const auto nick = i.data().toString();
    const bool pinned = i.data(Qt::UserRole + 1).toBool();
    const QRect avatar(r.left() + 10, r.center().y() - 16, 33, 33);
    panelBox(*p, avatar, active ? QColor("#5e4624") : QColor("#2c3847"), Qt::transparent, 16);
    text(*p, avatar, nick.left(1).toUpper(), active ? gold : ink, 16, QFont::DemiBold, Qt::AlignCenter,
         true);
    text(*p, r.adjusted(52, 7, -(pinned ? 25 : 7), -25), nick, active ? gold : ink, 14, QFont::DemiBold);
    text(*p, r.adjusted(52, 29, -6, -7), i.data(Qt::UserRole).toString(), soft, 11);
    if (pinned)
        art::icon(art::Symbol::Favorite, gold, 14).paint(p, r.right() - 20, r.top() + 10, 14, 14);
    p->restore();
}

void SquadDelegate::paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    const bool active = o.state.testFlag(QStyle::State_Selected);
    const auto rect = o.rect.adjusted(0, 1, 0, -1);
    if (active || o.state.testFlag(QStyle::State_MouseOver))
        panelBox(*p, rect, active ? QColor("#392f22") : QColor("#202734"), Qt::transparent, 6);
    const auto count = QString("%1 场").arg(i.data(Qt::UserRole).toInt());
    const int width = QFontMetrics(uiFont(11)).horizontalAdvance(count) + 12;
    text(*p, rect.adjusted(10, 0, -width - 6, 0), i.data().toString(), active ? gold : ink, 13,
         QFont::Medium, Qt::AlignLeft | Qt::AlignVCenter, true);
    text(*p, rect.adjusted(0, 0, -9, 0), count, active ? gold : muted, 11, QFont::Normal,
         Qt::AlignRight | Qt::AlignVCenter);
    p->restore();
}

QVariant HistoryModel::data(const QModelIndex &i, int role) const
{
    if (!i.isValid() || i.row() >= m_rows.size())
        return {};
    const auto &m = m_rows.at(i.row());
    if (role == Qt::ToolTipRole)
        return matchInfo(m);
    if (role != Qt::DisplayRole && role != Qt::AccessibleTextRole)
        return {};
    switch (i.column()) {
    case Date:
        return m.played.toLocalTime().toString("MM/dd HH:mm");
    case Map:
        return m.mapLabel();
    case Mode:
        return m.modeLabel();
    case Position:
        return formatRank(m.rank);
    case Kills:
        return m.self.kills;
    case Assists:
        return m.self.assists;
    case Damage:
        return QString::number(m.self.damage, 'f', 1);
    case Survival:
        return duration(m.self.survived);
    default:
        return {};
    }
}

QVariant HistoryModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    static const QStringList names{"时间", "地图", "模式", "排名", "击杀", "助攻", "伤害", "生存"};
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole)
        return names.value(section);
    if (role == Qt::TextAlignmentRole)
        return int(Qt::AlignCenter);
    return {};
}

void HistoryModel::orderRows()
{
    auto compare = [this](const Match &a, const Match &b) {
        switch (m_column) {
        case Date:
            return a.played < b.played;
        case Map:
            return a.mapLabel() < b.mapLabel();
        case Mode:
            return a.modeLabel() < b.modeLabel();
        case Position:
            return a.rank < b.rank;
        case Kills:
            return a.self.kills < b.self.kills;
        case Assists:
            return a.self.assists < b.self.assists;
        case Damage:
            return a.self.damage < b.self.damage;
        case Survival:
            return a.self.survived < b.self.survived;
        default:
            return false;
        }
    };
    std::stable_sort(m_rows.begin(), m_rows.end(), [&](const Match &a, const Match &b) {
        return m_order == Qt::AscendingOrder ? compare(a, b) : compare(b, a);
    });
}

void HistoryModel::setRows(QList<Match> rows)
{
    beginResetModel();
    m_rows = std::move(rows);
    orderRows();
    endResetModel();
}

void HistoryModel::sort(int column, Qt::SortOrder order)
{
    if (column < 0 || column >= Columns)
        return;
    m_column = column;
    m_order = order;
    emit layoutAboutToBeChanged({}, QAbstractItemModel::VerticalSortHint);
    const auto before = persistentIndexList();
    QStringList ids;
    for (const auto &idx : before)
        ids.append(m_rows.at(idx.row()).id);
    orderRows();
    QHash<QString, int> positions;
    for (int row = 0; row < m_rows.size(); ++row)
        positions.insert(m_rows.at(row).id, row);
    QModelIndexList after;
    for (int j = 0; j < before.size(); ++j)
        after.append(index(positions.value(ids.at(j)), before.at(j).column()));
    changePersistentIndexList(before, after);
    emit layoutChanged({}, QAbstractItemModel::VerticalSortHint);
}

void MatchDelegate::paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const
{
    const auto *model = static_cast<const HistoryModel *>(i.model());
    const auto &m = model->rows().at(i.row());
    const auto r = o.rect;
    const bool active = o.state.testFlag(QStyle::State_Selected);
    p->save();
    p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p->fillRect(r, active                                      ? QColor("#302b24")
                   : o.state.testFlag(QStyle::State_MouseOver) ? QColor("#222c39")
                                                               : panel);
    p->fillRect(r.x(), r.bottom(), r.width(), 1, edge);
    const auto value = i.data().toString();
    switch (i.column()) {
    case HistoryModel::Date:
        if (active)
            p->fillRect(r.x(), r.y(), 3, r.height() - 1, gold);
        text(*p, r.adjusted(3, 0, 0, -18), value.left(5), ink, 13, QFont::Medium, Qt::AlignCenter, true);
        text(*p, r.adjusted(3, 18, 0, 0), value.right(5), muted, 12, QFont::Normal, Qt::AlignCenter,
             true);
        break;
    case HistoryModel::Map: {
        const int w = qBound(32, r.width() - 66, 57);
        art::landscape(*p, {r.x() + 3, r.center().y() - 15, w, 32}, m.map, 5);
        text(*p, r.adjusted(w + 11, 0, -1, 0), value, ink, 13, QFont::Medium);
        break;
    }
    case HistoryModel::Mode:
        text(*p, r.adjusted(0, 0, 0, -18), value, ink, 12, QFont::Normal, Qt::AlignCenter);
        text(*p, r.adjusted(0, 18, 0, 0), m.typeLabel(), muted, 11, QFont::Normal, Qt::AlignCenter);
        break;
    case HistoryModel::Position: {
        bool win = m.rank == 1, top = m.rank > 0 && m.rank <= 10;
        auto box = QRect(0, 0, 46, 26);
        box.moveCenter(r.center());
        if (top)
            panelBox(*p, box, win ? QColor("#513e22") : QColor("#1d3b37"), Qt::transparent, 6);
        text(*p, box, value, win ? gold : top ? mint : soft, 15, QFont::DemiBold, Qt::AlignCenter, true);
        break;
    }
    default:
        text(*p, r.adjusted(3, 0, -3, 0), value, i.column() == HistoryModel::Survival ? soft : ink,
             i.column() == HistoryModel::Kills ? 16 : 14,
             i.column() == HistoryModel::Kills ? QFont::Bold : QFont::Medium, Qt::AlignCenter, true);
    }
    p->restore();
}

Metrics::Metrics(QWidget *parent) : QWidget(parent)
{
    setFixedHeight(116);
    setMouseTracking(true);
    setAccessibleName("当前筛选统计与近期击杀趋势");
}

void Metrics::setMatches(const QList<Match> &rows)
{
    m_stats = summarize(rows);
    m_recent = rows.mid(0, 20);
    std::reverse(m_recent.begin(), m_recent.end());
    m_hover = -1;
    m_bars.clear();
    update();
}

void Metrics::select(const QString &id)
{
    m_selected = id;
    update();
}

void Metrics::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    panelBox(p, rect(), panel, edge, 10);
    const auto &s = m_stats;
    const QStringList names{"对局数", "胜率", "前十率", "场均击杀", "场均伤害"};
    const QStringList values{
        QString::number(s.played), QString::number(s.average(s.wins) * 100, 'f', 1) + "%",
        QString::number(s.average(s.top10) * 100, 'f', 1) + "%",
        QString::number(s.average(s.kills), 'f', 2), QString::number(s.average(s.damage), 'f', 1)};
    const QStringList notes{QString("%1 个比赛日").arg(s.playDays), QString("获胜 %1 场").arg(s.wins),
                            QString("前十 %1 场").arg(s.top10), QString("共 %1 击杀").arg(s.kills),
                            QString("最高 %1").arg(s.peakDamage, 0, 'f', 1)};
    const int chartWidth = qBound(175, width() * 28 / 100, 385);
    const int step = (width() - chartWidth) / 5;
    const int pad = qBound(12, step / 7, 25);
    for (int i = 0; i < 5; ++i) {
        const int left = i * step + pad;
        text(p, {left, 12, step - pad, 22}, names[i], soft, 13);
        text(p, {left, 32, step - pad - 2, 44}, s.played ? values[i] : "—", i == 1 ? gold : ink,
             step >= 126 ? 29 : 24, QFont::DemiBold, Qt::AlignLeft | Qt::AlignVCenter, true);
        if (s.played)
            text(p, {left, 78, step - pad, 22}, notes[i], muted, 12);
        p.fillRect((i + 1) * step, 23, 1, height() - 46, edge);
    }
    const QRect chart(step * 5 + pad, 43, width() - step * 5 - pad * 2, 51);
    m_bars.clear();
    text(p, {chart.left(), 17, chart.width(), 20},
         m_recent.empty() ? QString("近期击杀") : QString("近 %1 场击杀").arg(m_recent.size()), soft, 12);
    if (m_recent.empty())
        return;
    int peak = 0;
    for (const auto &m : m_recent)
        peak = qMax(peak, m.self.kills);
    const int count = int(m_recent.size());
    const double pitch = double(chart.width()) / qMax(12, count);
    for (int i = 0; i < count; ++i) {
        const auto &m = m_recent.at(i);
        const int h = std::max(3, qRound((chart.height() - 1.) * m.self.kills / qMax(1, peak)));
        const int x = chart.left() + qRound(i * pitch);
        const int w = chart.left() + qRound((i + 1) * pitch) - x;
        const auto color = i == m_hover         ? ink
                           : m.id == m_selected ? gold
                           : m.rank == 1        ? mint
                                                : QColor("#637d97");
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawRoundedRect(QRect(x, chart.bottom() - h, qMax(w - 3, 2), h), 2, 2);
        m_bars.append({x, chart.top(), w, chart.height()});
    }
    text(p, {chart.left() + 75, 17, chart.width() - 75, 20}, QString("最高 %1").arg(peak), muted, 11,
         QFont::Normal, Qt::AlignRight | Qt::AlignVCenter);
}

void Metrics::mouseMoveEvent(QMouseEvent *event)
{
    m_hover = -1;
    for (int i = 0; i < m_bars.size(); ++i) {
        if (!m_bars.at(i).contains(event->pos()))
            continue;
        const auto &m = m_recent.at(i);
        m_hover = i;
        QToolTip::showText(event->globalPosition().toPoint(),
                           matchInfo(m) + QString("\n%1 击杀  ·  %2 伤害  ·  %3")
                                              .arg(m.self.kills)
                                              .arg(m.self.damage, 0, 'f', 1)
                                              .arg(formatRank(m.rank)),
                           this, m_bars.at(i));
        break;
    }
    if (m_hover == -1)
        QToolTip::hideText();
    setCursor(m_hover >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}

void Metrics::leaveEvent(QEvent *)
{
    m_hover = -1;
    update();
}

void Metrics::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    for (int i = 0; i < m_bars.size(); ++i)
        if (m_bars.at(i).contains(event->pos())) {
            emit jumpTo(m_recent.at(i).id);
            break;
        }
}

Detail::Detail()
{
    setMinimumWidth(270);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::MinimumExpanding);
    setAccessibleName("单局详情和小队战绩");
}

void Detail::setMatch(const Match &m)
{
    m_match = m;
    setMinimumHeight(m.id.isEmpty() ? 250 : 338 + int(m.teammates.size() + 1) * 35);
    setAccessibleDescription(matchInfo(m) + "  " + formatRank(m.rank));
    update();
}

void Detail::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    panelBox(p, rect(), panel, edge, 10);
    const auto &m = m_match;
    const int w = width(), pad = 17;
    if (m.id.isEmpty()) {
        art::icon(art::Symbol::Trophy, muted, 30).paint(&p, w / 2 - 15, height() / 2 - 42, 30, 30);
        text(p, rect().adjusted(0, 25, 0, 0), "选择一场对局查看详情", soft, 13, QFont::Normal,
             Qt::AlignCenter);
        return;
    }

    const int banner = qBound(120, height() - minimumHeight() + 120, 168);
    const QRect picture(1, 1, w - 2, banner);
    art::landscape(p, picture, m.map, 9);
    QLinearGradient shade(0, 0, 0, banner);
    shade.setColorAt(0, QColor(9, 14, 20, 125));
    shade.setColorAt(.34, QColor(9, 14, 20, 5));
    shade.setColorAt(1, QColor(8, 14, 20, 218));
    p.setPen(Qt::NoPen);
    p.setBrush(shade);
    p.drawRoundedRect(picture, 9, 9);
    text(p, {pad, 12, w - 2 * pad, 18}, m.played.toLocalTime().toString("yyyy.MM.dd   HH:mm"), ink, 12,
         QFont::DemiBold, Qt::AlignLeft | Qt::AlignVCenter, true);
    text(p, {pad, banner - 65, w - 112, 34}, m.mapLabel(), Qt::white, 23, QFont::Bold);
    text(p, {pad, banner - 33, w - 112, 22}, m.typeLabel() + "  ·  " + m.modeLabel(), ink, 12);
    const QString placement = formatRank(m.rank);
    text(p, {w - 109, banner - 66, 92, 39}, placement, m.rank == 1 ? gold : ink, 30, QFont::Bold,
         Qt::AlignRight | Qt::AlignVCenter, true);
    text(p, {w - 98, banner - 31, 81, 19}, m.teams ? QString("共 %1 队").arg(m.teams) : QString("排名"),
         ink, 11, QFont::Normal, Qt::AlignRight | Qt::AlignVCenter);

    const auto &s = m.self;
    const QStringList names{"击倒", "爆头击杀", "救援", "最远击杀", "生存时间", "伤害"};
    const QStringList values{QString::number(s.knocks),  QString::number(s.headshots),
                             QString::number(s.revives), QString::number(s.longest, 'f', 1) + " m",
                             duration(s.survived),       QString::number(s.damage, 'f', 1)};
    for (int i = 0; i < 6; ++i) {
        int x = pad + (i % 3) * (w - pad) / 3, y = banner + 14 + (i / 3) * 55;
        text(p, {x, y, (w - pad) / 3, 19}, names[i], muted, 12);
        text(p, {x, y + 19, (w - pad) / 3, 25}, values[i], ink, 17, QFont::DemiBold,
             Qt::AlignLeft | Qt::AlignVCenter, true);
    }
    const int y = banner + 132;
    p.fillRect(pad, y, w - 2 * pad, 1, edge);
    text(p, {pad, y + 10, w - 2 * pad, 26}, "小队战绩", ink, 15, QFont::DemiBold);
    const auto align = Qt::AlignRight | Qt::AlignVCenter;
    text(p, {w - 133, y + 10, 40, 26}, "击杀", soft, 12, QFont::Normal, align);
    text(p, {w - 87, y + 10, 70, 26}, "伤害", soft, 12, QFont::Normal, align);
    const QList<Member> squad = QList<Member>{m.self} + m.teammates;
    double peak = 1;
    for (const auto &a : squad)
        peak = std::max(peak, a.damage);
    for (int i = 0; i < squad.size(); ++i) {
        const int top = y + 42 + 35 * i;
        const auto &a = squad.at(i);
        const QRect row(pad, top, w - 2 * pad, 23);
        text(p, {pad, top, w - 150, 23}, a.name.isEmpty() ? "未知" : a.name, i == 0 ? gold : ink, 13,
             i == 0 ? QFont::DemiBold : QFont::Normal, Qt::AlignLeft | Qt::AlignVCenter, true);
        text(p, {w - 131, top, 38, 23}, QString::number(a.kills), ink, 14, QFont::DemiBold, align, true);
        text(p, {w - 87, top, 70, 23}, QString::number(a.damage, 'f', 1), ink, 14, QFont::Medium, align,
             true);
        p.fillRect(row.left(), row.bottom() + 2, row.width(), 2, edge);
        p.fillRect(row.left(), row.bottom() + 2, qRound(row.width() * qMax(a.damage, 0.) / peak), 2,
                   i == 0 ? gold : QColor("#66839d"));
    }
    text(p, {pad, height() - 31, w - pad * 2, 22}, "ID   " + m.id, muted, 11, QFont::Normal,
         Qt::AlignLeft | Qt::AlignVCenter, true);
}

KeyDialog::KeyDialog(const QByteArray &key, bool directConnection, QWidget *parent) : QDialog(parent)
{
    setWindowTitle("DropLog · 密钥设置");
    setFixedWidth(496);
    auto *box = new QVBoxLayout(this);
    box->setContentsMargins(26, 23, 26, 22);
    box->setSpacing(12);
    box->addWidget(label("连接 PUBG API", 21, "#f1f4f8", QFont::DemiBold));
    auto *note =
        label("输入自己的开发者密钥即可按昵称同步战绩。密钥只保留在本次会话的内存中，关闭应用后清除。",
              13, "#aab6c4");
    note->setWordWrap(true);
    box->addWidget(note);
    m_key = new QLineEdit;
    m_key->setObjectName("apiKey");
    m_key->setAccessibleName("API Key");
    m_key->setEchoMode(QLineEdit::Password);
    m_key->setPlaceholderText("粘贴 API Key");
    m_key->setMaxLength(4096);
    m_key->setText(QString::fromUtf8(key));
    m_key->setClearButtonEnabled(true);
    m_key->setFixedHeight(42);
    m_key->selectAll();
    box->addWidget(m_key);
    auto *getKey = new QPushButton("打开开发者平台申请密钥  ↗");
    getKey->setObjectName("link");
    getKey->setCursor(Qt::PointingHandCursor);
    getKey->setAutoDefault(false);
    connect(getKey, &QPushButton::clicked, this,
            [] { QDesktopServices::openUrl(QUrl("https://developer.pubg.com/")); });
    box->addWidget(getKey, 0, Qt::AlignLeft);
    m_direct = new QCheckBox("直接连接官方 API（忽略系统代理）");
    m_direct->setChecked(directConnection);
    box->addWidget(m_direct);
    auto *hint = label(
        "本机也可通过 PUBG_API_KEY 环境变量提供密钥。清空输入并应用，可在本次运行中切换到离线浏览。", 12,
        "#8f9eb1");
    hint->setWordWrap(true);
    box->addWidget(hint);
    auto *buttons = new QHBoxLayout;
    buttons->addStretch();
    auto *cancel = new QPushButton("取消");
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    auto *ok = new QPushButton("应用");
    ok->setDefault(true);
    ok->setObjectName("primary");
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    buttons->addWidget(cancel);
    buttons->addWidget(ok);
    box->addSpacing(6);
    box->addLayout(buttons);
}

QByteArray KeyDialog::value() const
{
    auto token = m_key->text().trimmed();
    if (token.startsWith("Bearer ", Qt::CaseInsensitive))
        token = token.mid(7).trimmed();
    return token.toUtf8();
}

bool KeyDialog::direct() const
{
    return m_direct->isChecked();
}

} // namespace dl
