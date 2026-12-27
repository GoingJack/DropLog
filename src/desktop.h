#pragma once

#include <QMainWindow>

class QHBoxLayout;
class QPushButton;
namespace dl
{
void configureDesktop();
void darkTitleBar(QWidget *dialog);

class DesktopWindow : public QMainWindow
{
  public:
    DesktopWindow();
    void activateExisting();
    void restorePlacement(const QByteArray &geometry);

  protected:
    void addTitleAction(QPushButton *button);
    bool eventFilter(QObject *, QEvent *) override;
    void changeEvent(QEvent *) override;
    void showEvent(QShowEvent *) override;
#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray &, void *, qintptr *) override;
#endif

  private:
    void toggleMaximized();
    void monitorScreen(QScreen *screen);
    void fitWorkArea();
    QMetaObject::Connection m_screenChanged, m_workAreaChanged;
    QWidget *m_title = nullptr;
    QHBoxLayout *m_actions = nullptr;
    QPushButton *m_maximize = nullptr;
#ifdef Q_OS_WIN
    WId m_initialized = 0;
#endif
};
} // namespace dl
