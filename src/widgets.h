#pragma once

#include "records.h"

#include <QAbstractTableModel>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QCheckBox>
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

class MatchDelegate : public QStyledItemDelegate
{
  public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *, const QStyleOptionViewItem &, const QModelIndex &) const override;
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
  public:
    Detail();
    void setMatch(const Match &m);

  protected:
    void paintEvent(QPaintEvent *) override;

  private:
    Match m_match;
};

class KeyDialog : public QDialog
{
  public:
    explicit KeyDialog(const QByteArray &key, bool direct, QWidget *parent);
    QByteArray value() const;
    bool direct() const;

  private:
    QLineEdit *m_key;
    QCheckBox *m_direct;
};
} // namespace dl
