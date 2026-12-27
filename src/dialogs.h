#pragma once
#include "records.h"
#include <QDialog>

class QCheckBox;
class QLineEdit;

namespace dl
{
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

bool confirmRemoval(QWidget *parent, const Player &profile);
void showGuide(QWidget *parent);
} // namespace dl
