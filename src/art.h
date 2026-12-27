#pragma once
#include <QIcon>
#include <QPainter>

namespace dl::art
{
enum class Symbol {
    Search,
    Key,
    Archive,
    Favorite,
    Refresh,
    Export,
    Cancel,
    Sample,
    Back,
    Close,
    Profile,
    Delete,
    Copy,
    Arrow,
    ArrowDown,
    Check,
    Help,
    Eye,
    Trophy,
    Filter,
    Time,
    Settings,
    Team,
    Minimize,
    Maximize,
    Restore,
    Jump,
    Reset,
    Chart,
    More
};
QIcon icon(Symbol glyph, const QColor &ink = QColor("#c1cce4"), int size = 18);
QPixmap mark(int size);
void landscape(QPainter &p, QRect rect, const QString &map, int radius = 6);
} // namespace dl::art
