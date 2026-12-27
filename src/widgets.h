#pragma once

#include "records.h"

#include <QAbstractTableModel>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QTableView>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QWidget>

namespace dl
{
QFont uiFont(int pixels, int weight = QFont::Normal, bool numeric = false);
QLabel *label(const QString &text, int size, const QString &color, int weight = QFont::Normal);
void styleApp();

class Picker : public QComboBox
{
  public:
    Picker(const QString &name, int width);

  protected:
    void paintEvent(QPaintEvent *) override;
    void wheelEvent(QWheelEvent *) override;
};

class ProfileDelegate : public QStyledItemDelegate
{
  public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *, const QStyleOptionViewItem &, const QModelIndex &) const override;
};

class SquadDelegate : public QStyledItemDelegate
{
  public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *, const QStyleOptionViewItem &, const QModelIndex &) const override;
};

class SquadList : public QListWidget
{
    Q_OBJECT
  public:
    SquadList();
  signals:
    void nameClicked(int row);

  protected:
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;

  private:
    bool onName(const QModelIndex &, QPoint pos) const;
    QPersistentModelIndex m_pressed;
};

class HistoryModel : public QAbstractTableModel
{
    Q_OBJECT
  public:
    enum Column { Date, Map, Mode, Position, Kills, Assists, Damage, Survival, Columns };
    using QAbstractTableModel::QAbstractTableModel;
    int rowCount(const QModelIndex & = {}) const override { return int(m_rows.size()); }
    int columnCount(const QModelIndex & = {}) const override { return Columns; }
    QVariant data(const QModelIndex &, int role) const override;
    QVariant headerData(int, Qt::Orientation, int) const override;
    void sort(int column, Qt::SortOrder order) override;
    void setRows(QList<Match> rows);
    const QList<Match> &rows() const { return m_rows; }

  private:
    void orderRows();
    QList<Match> m_rows;
    int m_column = Date;
    Qt::SortOrder m_order = Qt::DescendingOrder;
};

class HistoryView : public QTableView
{
    Q_OBJECT
  public:
    HistoryView();
    int hoveredRow() const { return m_hover; }
    void reset() override;

  protected:
    bool viewportEvent(QEvent *) override;
    void scrollContentsBy(int dx, int dy) override;
    void resizeEvent(QResizeEvent *) override;

  private:
    void refreshHover();
    int m_hover = -1;
    QPoint m_pointer{-1, -1};
};

class MatchDelegate : public QStyledItemDelegate
{
  public:
    explicit MatchDelegate(HistoryView *table) : QStyledItemDelegate(table), m_view(table) {}
    void paint(QPainter *, const QStyleOptionViewItem &, const QModelIndex &) const override;

  private:
    HistoryView *m_view;
};

class Metrics : public QWidget
{
    Q_OBJECT
  public:
    explicit Metrics(QWidget *parent = nullptr);
    void setMatches(const QList<Match> &rows);
    void select(const QString &id);
  signals:
    void jumpTo(QString id);

  protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;

  private:
    Overview m_stats;
    QList<Match> m_recent;
    QList<QRect> m_bars;
    QString m_selected;
    int m_hover = -1;
};

class Detail : public QWidget
{
    Q_OBJECT
  public:
    Detail();
    void setMatch(const Match &m);
  signals:
    void teammateRequested(dl::Member player);

  protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;

  private:
    int bannerHeight() const;
    void placeButtons();
    QList<QPushButton *> m_buttons;
    Match m_match;
};

} // namespace dl
