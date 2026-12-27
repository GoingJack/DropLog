#include "widgets.h"
#include "art.h"
#include <QFile>
#include <QKeyEvent>

#include <QApplication>
#include <QHBoxLayout>
#include <QListView>
#include <QMouseEvent>
#include <QPainterPath>
#include <QStyleFactory>
#include <QToolTip>
#include <algorithm>

static void loadStyles()
{
    Q_INIT_RESOURCE(interface);
    QFile css(":/assets/interface.qss");
    if (css.open(QIODevice::ReadOnly))
        qApp->setStyleSheet(QString::fromUtf8(css.readAll()));
}

namespace dl
{
namespace
{
const QColor ink("#eff2ff"), soft("#b4c0d9"), muted("#96a5c1"), gold("#ffd177"), panel("#141925"),
    edge("#353d50"), mint("#75debb"), accent("#a6b6ff"), selectedFill("#2a355a"), hoverFill("#262f43");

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
    if (numeric)
        font.setFamilies({"Segoe UI", "Microsoft YaHei UI", "Microsoft YaHei"});
    else
        font.setFamilies({"Microsoft YaHei UI", "Microsoft YaHei", "Segoe UI"});
    font.setHintingPreference(QFont::PreferNoHinting);
    font.setStyleStrategy(QFont::PreferAntialias);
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
    QApplication::setFont(uiFont(14));
    QApplication::setWindowIcon(QIcon(art::mark(256)));
    auto palette = qApp->palette();
    palette.setColor(QPalette::Window, QColor("#1b202c"));
    palette.setColor(QPalette::WindowText, ink);
    palette.setColor(QPalette::Text, ink);
    palette.setColor(QPalette::PlaceholderText, muted);
    palette.setColor(QPalette::Base, panel);
    palette.setColor(QPalette::AlternateBase, edge);
    palette.setColor(QPalette::Button, edge);
    palette.setColor(QPalette::ButtonText, ink);
    palette.setColor(QPalette::Highlight, QColor("#405599"));
    palette.setColor(QPalette::HighlightedText, ink);
    palette.setColor(QPalette::Disabled, QPalette::Text, muted);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, muted);
    qApp->setPalette(palette);
    loadStyles();
}

Picker::Picker(const QString &name, int width)
{
    setObjectName(name);
    setAccessibleName(name);
    auto *options = new QListView;
    options->setMinimumWidth(qMax(width, 124));
    options->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setView(options);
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
    if (filter || underMouse() || hasFocus())
        panelBox(p, rect(),
                 selected       ? QColor("#304171")
                 : underMouse() ? QColor("#292f40")
                                : QColor("#111520"),
                 hasFocus()     ? accent
                 : selected     ? QColor("#6379cf")
                 : underMouse() ? QColor("#55647e")
                 : filter       ? edge
                                : QColor(Qt::transparent),
                 7);
    text(p, rect().adjusted(9, 0, -21, 0), currentText(),
         !isEnabled() ? muted
         : selected   ? QColor("#e6ecff")
                      : ink,
         13);
    art::icon(art::Symbol::ArrowDown, selected ? accent : soft, 15)
        .paint(&p, width() - 21, (height() - 15) / 2, 15, 15);
}

void ProfileDelegate::paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    const QRect r = o.rect.adjusted(0, 2, 0, -2);
    const bool active = o.state.testFlag(QStyle::State_Selected);
    if (active || o.state.testFlag(QStyle::State_MouseOver))
        panelBox(*p, r, active ? selectedFill : hoverFill,
                 active ? QColor("#6478c9") : QColor(Qt::transparent), 8);
    const auto nick = i.data().toString();
    const bool pinned = i.data(Qt::UserRole + 1).toBool();
    const QRect avatar(r.left() + 10, r.center().y() - 16, 33, 33);
    panelBox(*p, avatar, active ? QColor("#4c60c9") : QColor("#333d55"), Qt::transparent, 16);
    text(*p, avatar, nick.left(1).toUpper(), ink, 16, QFont::DemiBold, Qt::AlignCenter, true);
    text(*p, r.adjusted(52, 7, -(pinned ? 25 : 7), -25), nick, ink, 14, QFont::DemiBold);
    text(*p, r.adjusted(52, 29, -6, -7), i.data(Qt::UserRole).toString(), soft, 12);
    if (pinned)
        art::icon(art::Symbol::Favorite, gold, 14).paint(p, r.right() - 20, r.top() + 10, 14, 14);
    p->restore();
}

namespace
{
QRect filterBadge(const QRect &row, const QModelIndex &index)
{
    const int digits = index.data(Qt::UserRole).toString().size();
    const int width = 44 + 7 * digits;
    return {row.right() - width - 5, row.center().y() - 12, width, 25};
}
} // namespace

void SquadDelegate::paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    const bool active = o.state.testFlag(QStyle::State_Selected);
    const bool hot = o.state.testFlag(QStyle::State_MouseOver);
    const bool link = i.data(Qt::UserRole + 1).toBool();
    const auto row = o.rect.adjusted(0, 1, 0, -1);
    if (active || hot)
        panelBox(*p, row, active ? selectedFill : hoverFill,
                 active ? QColor("#5367b3") : QColor(Qt::transparent), 7);
    const auto badge = filterBadge(row, i);
    panelBox(*p, badge,
             active ? QColor("#495eaa")
             : hot  ? QColor("#3c4969")
                    : QColor("#252d3d"),
             Qt::transparent, 6);
    art::icon(art::Symbol::Filter, active ? ink : soft, 13)
        .paint(p, badge.left() + 6, badge.center().y() - 6, 13, 13);
    text(*p, badge.adjusted(19, 0, -3, 0), i.data(Qt::UserRole).toString() + " 场", active ? ink : soft,
         11, QFont::Normal, Qt::AlignCenter);
    const int gutter = link ? 17 : 3;
    auto field = row.adjusted(9, 0, 0, 0);
    field.setRight(badge.left() - gutter - 4);
    text(*p, field, i.data().toString(),
         !link ? muted
         : hot ? accent
               : ink,
         14, QFont::Medium, Qt::AlignLeft | Qt::AlignVCenter, true);
    if (link) {
        const int right =
            qMin(field.right(), field.left() + p->fontMetrics().horizontalAdvance(i.data().toString()));
        art::icon(art::Symbol::Jump, hot ? accent : QColor("#8598c5"), 14)
            .paint(p, right + 3, row.center().y() - 6, 14, 14);
    }
    p->restore();
}

SquadList::SquadList()
{
    setObjectName("squad");
    setItemDelegate(new SquadDelegate(this));
    setMouseTracking(true);
    setAccessibleName("同队玩家，点击昵称查看战绩，点击场次筛选");
    setCursor(Qt::PointingHandCursor);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setFocusPolicy(Qt::TabFocus);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
}

bool SquadList::onName(const QModelIndex &index, QPoint pos) const
{
    return index.isValid() && index.data(Qt::UserRole + 1).toBool() &&
           pos.x() < filterBadge(visualRect(index), index).left() - 2;
}

void SquadList::mousePressEvent(QMouseEvent *e)
{
    m_pressed = QPersistentModelIndex();
    const auto index = indexAt(e->pos());
    if (e->button() == Qt::LeftButton && onName(index, e->pos())) {
        m_pressed = index;
        return;
    }
    QListWidget::mousePressEvent(e);
}

void SquadList::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_pressed.isValid() && e->button() == Qt::LeftButton) {
        const auto index = indexAt(e->pos());
        const bool activate = index == m_pressed && onName(index, e->pos());
        m_pressed = QPersistentModelIndex();
        if (activate)
            emit nameClicked(index.row());
        return;
    }
    QListWidget::mouseReleaseEvent(e);
}

void SquadList::keyPressEvent(QKeyEvent *e)
{
    if ((e->key() == Qt::Key_Enter || e->key() == Qt::Key_Return) &&
        currentIndex().data(Qt::UserRole + 1).toBool()) {
        emit nameClicked(currentRow());
        return;
    }
    QListWidget::keyPressEvent(e);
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

HistoryView::HistoryView()
{
    setMouseTracking(true);
    viewport()->setAttribute(Qt::WA_Hover);
    setItemDelegate(new MatchDelegate(this));
}

void HistoryView::refreshHover()
{
    const int next = viewport()->rect().contains(m_pointer) ? rowAt(m_pointer.y()) : -1;
    if (m_hover == next)
        return;
    const auto damage = [this](int row) {
        if (row >= 0 && model() && row < model()->rowCount())
            viewport()->update(0, rowViewportPosition(row), viewport()->width(), rowHeight(row));
    };
    damage(m_hover);
    m_hover = next;
    damage(m_hover);
}

bool HistoryView::viewportEvent(QEvent *event)
{
    switch (event->type()) {
    case QEvent::MouseMove:
        m_pointer = static_cast<QMouseEvent *>(event)->pos();
        break;
    case QEvent::HoverMove:
    case QEvent::HoverEnter:
        m_pointer = static_cast<QHoverEvent *>(event)->position().toPoint();
        break;
    case QEvent::Leave:
    case QEvent::HoverLeave:
    case QEvent::Hide:
        m_pointer = {-1, -1};
        break;
    default:
        return QTableView::viewportEvent(event);
    }
    refreshHover();
    return QTableView::viewportEvent(event);
}

void HistoryView::scrollContentsBy(int dx, int dy)
{
    QTableView::scrollContentsBy(dx, dy);
    refreshHover();
}

void HistoryView::resizeEvent(QResizeEvent *event)
{
    QTableView::resizeEvent(event);
    refreshHover();
}

void HistoryView::reset()
{
    QTableView::reset();
    refreshHover();
}

void MatchDelegate::paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &i) const
{
    const auto *model = static_cast<const HistoryModel *>(i.model());
    const auto &m = model->rows().at(i.row());
    const auto r = o.rect;
    const bool active = o.state.testFlag(QStyle::State_Selected);
    p->save();
    p->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const bool hovered = i.row() == m_view->hoveredRow();
    const QRect row(3, r.y() + 2, m_view->viewport()->width() - 6, r.height() - 4);
    // Paint the same rounded shape through every column's clip. The pointer belongs
    // to the viewport, so moving horizontally never changes an individual cell.
    p->setClipRect(r, Qt::IntersectClip);
    p->fillRect(r, panel);
    if (active || hovered) {
        const QColor background = active ? (hovered ? QColor("#354471") : selectedFill) : hoverFill;
        panelBox(*p, row, background, active ? QColor("#596fb6") : QColor(Qt::transparent), 8);
        if (active && i.column() == HistoryModel::Date) {
            p->setPen(Qt::NoPen);
            p->setBrush(QColor("#9babff"));
            p->drawRoundedRect(QRect(row.left(), row.center().y() - 13, 4, 27), 2, 2);
        }
    } else {
        p->fillRect(r.intersected(QRect(14, r.bottom(), row.width() - 22, 1)), QColor("#232b3b"));
    }
    const auto value = i.data().toString();
    switch (i.column()) {
    case HistoryModel::Date:
        text(*p, r.adjusted(3, 0, 0, -18), value.left(5), ink, 14, QFont::Medium, Qt::AlignCenter, true);
        text(*p, r.adjusted(3, 18, 0, 0), value.right(5), active ? soft : muted, 12, QFont::Normal,
             Qt::AlignCenter, true);
        break;
    case HistoryModel::Map: {
        const int w = qBound(38, r.width() - 61, 68);
        art::landscape(*p, {r.x() + 3, r.center().y() - 17, w, 36}, m.map, 6);
        text(*p, r.adjusted(w + 12, 0, -1, 0), value, ink, 14, QFont::Medium);
        break;
    }
    case HistoryModel::Mode:
        text(*p, r.adjusted(0, 0, 0, -18), value, ink, 13, QFont::Normal, Qt::AlignCenter);
        text(*p, r.adjusted(0, 18, 0, 0), m.typeLabel(), active ? soft : muted, 12, QFont::Normal,
             Qt::AlignCenter);
        break;
    case HistoryModel::Position: {
        bool win = m.rank == 1, top = m.rank > 0 && m.rank <= 10;
        auto box = QRect(0, 0, 46, 26);
        box.moveCenter(r.center());
        if (top)
            panelBox(*p, box, win ? QColor("#554124") : QColor("#1b3c3c"), Qt::transparent, 6);
        text(*p, box, value, win ? gold : top ? mint : soft, 15, QFont::DemiBold, Qt::AlignCenter, true);
        break;
    }
    default:
        text(*p, r.adjusted(3, 0, -3, 0), value, i.column() == HistoryModel::Survival ? soft : ink,
             i.column() == HistoryModel::Kills ? 17 : 15,
             i.column() == HistoryModel::Kills ? QFont::Bold : QFont::Medium, Qt::AlignCenter, true);
    }
    p->restore();
}

Metrics::Metrics(QWidget *parent) : QWidget(parent)
{
    setFixedHeight(110);
    setMouseTracking(true);
    setAccessibleName("当前筛选统计与近期击杀趋势");
}

void Metrics::setMatches(const QList<Match> &rows)
{
    m_stats = summarize(rows);
    // The compact statistics dialog may receive the table's user-defined sort order.
    const auto newer = [](const Match &a, const Match &b) { return a.played > b.played; };
    if (std::is_sorted(rows.cbegin(), rows.cend(), newer))
        m_recent = rows.mid(0, 20);
    else {
        m_recent.resize(qMin(20, int(rows.size())));
        std::partial_sort_copy(rows.cbegin(), rows.cend(), m_recent.begin(), m_recent.end(), newer);
    }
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
    const int chartWidth = qBound(150, width() * 28 / 100, 385);
    const int step = (width() - chartWidth) / 5;
    const int pad = qBound(12, step / 7, 25);
    for (int i = 0; i < 5; ++i) {
        const int left = i * step + pad;
        const bool shortBox = height() < 95;
        text(p, {left, shortBox ? 8 : 11, step - pad, 21}, names[i], soft, 13);
        text(p, {left, shortBox ? 26 : 30, step - pad - 2, 40}, s.played ? values[i] : "—",
             i == 1 && s.wins ? gold : ink, step >= 126 && !shortBox ? 29 : 23, QFont::DemiBold,
             Qt::AlignLeft | Qt::AlignVCenter, true);
        if (s.played && !shortBox)
            text(p, {left, 72, step - pad, 22}, notes[i], muted, 12);
        p.fillRect((i + 1) * step, 18, 1, height() - 36, edge);
    }
    const QRect chart(step * 5 + pad, 38, width() - step * 5 - pad * 2, height() - 55);
    m_bars.clear();
    text(p, {chart.left(), 12, chart.width(), 20},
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
                           : m.id == m_selected ? accent
                           : m.rank == 1        ? gold
                                                : QColor("#556ab7");
        p.setPen(Qt::NoPen);
        QLinearGradient fill(0, chart.bottom() - h, 0, chart.bottom());
        fill.setColorAt(0, color.lighter(119));
        fill.setColorAt(1, color.darker(113));
        p.setBrush(fill);
        p.drawRoundedRect(QRect(x, chart.bottom() - h, qMax(w - 3, 2), h), qMin(3, w / 4),
                          qMin(3, w / 4));
        m_bars.append({x, chart.top(), w, chart.height()});
    }
    text(p, {chart.left() + 75, 12, chart.width() - 75, 20}, QString("最高 %1").arg(peak), muted, 11,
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

namespace
{
constexpr int squadPitch = 37;
constexpr int rosterOffset = 162;

class PlayerLink final : public QPushButton
{
  public:
    PlayerLink(QWidget *parent) : QPushButton(parent)
    {
        setObjectName("teammate");
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAutoDefault(false);
        setFont(uiFont(14, QFont::DemiBold, true));
        setStyleSheet("QPushButton { min-height: 0; border: 0; padding: 0; background: transparent; }");
    }

  protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool hot = underMouse() || hasFocus();
        if (hot)
            panelBox(p, rect(), QColor("#2b375d"), hasFocus() ? accent : QColor(Qt::transparent), 5);
        auto f = font();
        f.setUnderline(hot);
        p.setFont(f);
        const auto name = p.fontMetrics().elidedText(text(), Qt::ElideRight, width() - 24);
        const auto color = isDown() ? soft : hot ? ink : accent;
        p.setPen(color);
        p.drawText(rect().adjusted(4, 0, -17, 0), Qt::AlignLeft | Qt::AlignVCenter, name);
        const int x = qMin(width() - 15, 7 + p.fontMetrics().horizontalAdvance(name));
        art::icon(art::Symbol::Jump, color, 14).paint(&p, x, height() / 2 - 7, 14, 14);
    }
};
} // namespace

Detail::Detail()
{
    setMinimumWidth(258);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::MinimumExpanding);
    setAccessibleName("单局详情和小队战绩");
}

void Detail::setMatch(const Match &m)
{
    m_match = m;
    // Keep link widgets alive across selection changes, including a query triggered
    // by one of the buttons while its clicked() signal is still being delivered.
    const int count = int(m.teammates.size());
    while (m_buttons.size() < count) {
        const int at = int(m_buttons.size());
        auto *link = new PlayerLink(this);
        connect(link, &QPushButton::clicked, this, [this, at] {
            if (at < m_match.teammates.size())
                emit teammateRequested(m_match.teammates.at(at));
        });
        m_buttons.append(link);
    }
    for (int i = 0; i < m_buttons.size(); ++i) {
        auto *link = m_buttons[i];
        if (i >= count || !m.teammates[i].queryable()) {
            link->hide();
            link->setText({});
            continue;
        }
        const auto &mate = m.teammates[i];
        link->setText(mate.name);
        link->setAccessibleName("查看 " + mate.name + " 的战绩");
        link->setToolTip(link->accessibleName());
        link->show();
    }
    setMinimumHeight(m.id.isEmpty() ? 190 : 310 + (count + 1) * squadPitch);
    setAccessibleDescription(m.id.isEmpty() ? QString() : matchInfo(m) + "  " + formatRank(m.rank));
    placeButtons();
    update();
}

int Detail::bannerHeight() const
{
    return qBound(116, height() - minimumHeight() + 116, qMin(210, width() * 3 / 5));
}

void Detail::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    placeButtons();
}

void Detail::placeButtons()
{
    for (int i = 0; i < m_buttons.size(); ++i) {
        const int top = bannerHeight() + rosterOffset + (i + 1) * squadPitch;
        m_buttons[i]->setGeometry(13, top - 2, width() - 140, 27);
    }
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

    const int banner = bannerHeight();
    const QRect picture(1, 1, w - 2, banner);
    art::landscape(p, picture, m.map, 9);
    QLinearGradient shade(0, 0, 0, banner);
    shade.setColorAt(0, QColor(11, 17, 32, 142));
    shade.setColorAt(.34, QColor(10, 15, 31, 0));
    shade.setColorAt(1, QColor(9, 13, 28, 230));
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
    const QStringList names{"击倒", "爆头击杀", "救援", "最远击杀", "生存时间", "助攻"};
    const QStringList values{QString::number(s.knocks),  QString::number(s.headshots),
                             QString::number(s.revives), QString::number(s.longest, 'f', 1) + " m",
                             duration(s.survived),       QString::number(s.assists)};
    for (int i = 0; i < 6; ++i) {
        int x = pad + (i % 3) * (w - pad) / 3, y = banner + 11 + (i / 3) * 52;
        text(p, {x, y, (w - pad) / 3, 19}, names[i], muted, 12);
        text(p, {x, y + 19, (w - pad) / 3, 25}, values[i], ink, 17, QFont::DemiBold,
             Qt::AlignLeft | Qt::AlignVCenter, true);
    }
    const int y = banner + 120;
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
        const int top = banner + rosterOffset + squadPitch * i;
        const auto &a = squad.at(i);
        const QRect row(pad, top, w - 2 * pad, 23);
        if (i == 0 || !a.queryable())
            text(p, {pad, top, w - 143, 23}, a.name.isEmpty() ? "未知" : a.name, i == 0 ? ink : muted, 14,
                 i == 0 ? QFont::DemiBold : QFont::Normal, Qt::AlignLeft | Qt::AlignVCenter, true);
        text(p, {w - 131, top, 38, 23}, QString::number(a.kills), ink, 14, QFont::DemiBold, align, true);
        text(p, {w - 87, top, 70, 23}, QString::number(a.damage, 'f', 1), ink, 14, QFont::Medium, align,
             true);
        p.fillRect(row.left(), row.bottom() + 2, row.width(), 2, edge);
        p.fillRect(row.left(), row.bottom() + 2, qRound(row.width() * qMax(a.damage, 0.) / peak), 2,
                   i == 0 ? QColor("#91a4ff") : QColor("#576992"));
    }
    const int end = banner + rosterOffset + int(squad.size()) * squadPitch;
    if (squad.size() > 1 && height() - end >= 72) {
        int kills = 0;
        double total = 0;
        for (const auto &player : squad) {
            kills += player.kills;
            total += player.damage;
        }
        text(p, {pad, end + 3, w - 143, 23}, "小队合计", soft, 13, QFont::Medium);
        text(p, {w - 131, end + 3, 38, 23}, QString::number(kills), ink, 14, QFont::DemiBold, align,
             true);
        text(p, {w - 98, end + 3, 81, 23}, QString::number(total, 'f', 1), ink, 14, QFont::DemiBold,
             align, true);
    }
    text(p, {pad, height() - 31, w - pad * 2, 22}, "ID   " + m.id, muted, 12, QFont::Normal,
         Qt::AlignLeft | Qt::AlignVCenter, true);
}

} // namespace dl
