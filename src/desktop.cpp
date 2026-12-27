#include "desktop.h"

#include "art.h"
#include "widgets.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QScreen>
#include <QWindow>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <dwmapi.h>
#include <windowsx.h>
#endif

namespace dl
{
using art::Symbol;

void configureDesktop()
{
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#ifdef Q_OS_WIN
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
#endif
}

void darkTitleBar(QWidget *dialog)
{
#ifdef Q_OS_WIN
    if (QGuiApplication::platformName() == "windows") {
        const BOOL dark = TRUE;
        DwmSetWindowAttribute(reinterpret_cast<HWND>(dialog->winId()), 20, &dark, sizeof(dark));
    }
#else
    Q_UNUSED(dialog)
#endif
}

DesktopWindow::DesktopWindow()
{
    setWindowTitle("DropLog · PUBG 战绩助手");
    setWindowIcon(QIcon(art::mark(256)));
#ifndef Q_OS_MACOS
    setWindowFlag(Qt::FramelessWindowHint);
#endif
    m_title = new QWidget;
    m_title->setObjectName("titleBar");
    m_title->setFixedHeight(42);
    m_title->setAttribute(Qt::WA_StyledBackground);
    auto *row = new QHBoxLayout(m_title);
    row->setContentsMargins(14, 0, 0, 1);
    row->setSpacing(0);
    auto *logo = new QLabel;
    auto image = art::mark(88);
    image.setDevicePixelRatio(4);
    logo->setPixmap(image);
    row->addWidget(logo);
    row->addSpacing(9);
    auto *brand = label("DropLog", 15, "#f2f4fd", QFont::DemiBold);
    brand->setFont(uiFont(16, QFont::DemiBold, true));
    row->addWidget(brand);
    row->addSpacing(12);
    auto *heading = label("PUBG 战绩助手", 13, "#b1bdd6");
    row->addWidget(heading);
    for (auto *l : {logo, brand, heading})
        l->setAttribute(Qt::WA_TransparentForMouseEvents);
    row->addStretch();
    m_actions = new QHBoxLayout;
    m_actions->setSpacing(0);
    row->addLayout(m_actions);
#ifndef Q_OS_MACOS
    auto control = [&](Symbol glyph, const QString &name, const QString &tip) {
        auto *b = new QPushButton;
        b->setObjectName(name);
        b->setProperty("caption", true);
        b->setAccessibleName(tip);
        b->setToolTip(tip);
        b->setIcon(art::icon(glyph, "#eef2fc"));
        b->setIconSize({18, 18});
        b->setFixedSize(46, 41);
        b->setFocusPolicy(Qt::NoFocus);
        row->addWidget(b);
        return b;
    };
    auto *minimize = control(Symbol::Minimize, "minimizeWindow", "最小化");
    m_maximize = control(Symbol::Maximize, "maximizeWindow", "最大化");
    auto *close = control(Symbol::Close, "closeWindow", "关闭");
    connect(minimize, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(m_maximize, &QPushButton::clicked, this, &DesktopWindow::toggleMaximized);
    connect(close, &QPushButton::clicked, this, &QWidget::close);
#ifdef Q_OS_WIN
    m_title->installEventFilter(this);
#else
    qApp->installEventFilter(this);
#endif
#endif
    setMenuWidget(m_title);
}

void DesktopWindow::addTitleAction(QPushButton *button)
{
    button->setProperty("caption", true);
    button->setFixedHeight(41);
    button->setMinimumWidth(44);
    m_actions->addWidget(button);
}

void DesktopWindow::toggleMaximized()
{
    if (isMaximized())
        showNormal();
    else
        showMaximized();
}

void DesktopWindow::changeEvent(QEvent *e)
{
    QMainWindow::changeEvent(e);
    if (e->type() == QEvent::WindowStateChange && m_maximize) {
        auto *b = m_maximize;
        b->setIcon(art::icon(isMaximized() ? Symbol::Restore : Symbol::Maximize, "#eef2fc"));
        b->setToolTip(isMaximized() ? "还原" : "最大化");
        b->setAccessibleName(b->toolTip());
    }
}

void DesktopWindow::restorePlacement(const QByteArray &geometry)
{
    if (!geometry.isEmpty())
        restoreGeometry(geometry);
    if (isMinimized())
        setWindowState(windowState() & ~Qt::WindowMinimized);
    if (isMaximized())
        return;
    // QScreen reports logical coordinates, including on mixed-DPI desktops.
    const auto work = screen()->availableGeometry();
    const auto target = size().boundedTo(work.size());
    QRect desired(QPoint(), target);
    desired.moveCenter(geometry.isEmpty() ? work.center() : frameGeometry().center());
    desired.moveLeft(
        qBound(work.left(), desired.left(), qMax(work.left(), work.right() + 1 - target.width())));
    desired.moveTop(
        qBound(work.top(), desired.top(), qMax(work.top(), work.bottom() + 1 - target.height())));
    setGeometry(desired);
}

void DesktopWindow::activateExisting()
{
    auto restore = [](QWidget *w) {
        if (w->isMinimized())
            w->setWindowState(w->windowState() & ~Qt::WindowMinimized);
        w->show();
        w->raise();
    };
    restore(this);
    auto *target = QApplication::activeModalWidget();
    if (target)
        restore(target);
    else
        target = this;
    target->activateWindow();
#ifdef Q_OS_WIN
    if (QGuiApplication::platformName() == "windows")
        SetForegroundWindow(reinterpret_cast<HWND>(target->winId()));
#endif
}

void DesktopWindow::monitorScreen(QScreen *display)
{
    QObject::disconnect(m_workAreaChanged);
    if (!display)
        return;
    m_workAreaChanged = connect(display, &QScreen::availableGeometryChanged, this,
                                &DesktopWindow::fitWorkArea, Qt::QueuedConnection);
    fitWorkArea();
}

void DesktopWindow::fitWorkArea()
{
    if (!isVisible() || isMaximized() || isMinimized() || isFullScreen() || !screen())
        return;
    // Leave normal drags alone. Limit the restored size when crossing onto a
    // smaller or more highly scaled screen, or after a taskbar change.
    const QRect area = screen()->availableGeometry();
    if (area.isEmpty())
        return;
    if (width() > area.width() || height() > area.height()) {
        const auto size = this->size().boundedTo(area.size());
        const int left = qBound(area.left(), x(), area.right() + 1 - size.width());
        const int top = qBound(area.top(), y(), area.bottom() + 1 - size.height());
        setGeometry(QRect(QPoint(left, top), size));
    } else if (!area.intersects(QRect(pos(), m_title->size()))) {
        move(area.center() - rect().center());
    }
}

bool DesktopWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonDblClick || event->type() == QEvent::MouseButtonPress) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton && windowHandle()) {
#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
            auto *w = qobject_cast<QWidget *>(watched);
            if (w && w->window() == this && !isMaximized() && !isFullScreen()) {
                const auto at = mapFromGlobal(mouse->globalPosition().toPoint());
                Qt::Edges edges;
                if (at.x() < 5)
                    edges |= Qt::LeftEdge;
                if (at.x() >= width() - 5)
                    edges |= Qt::RightEdge;
                if (at.y() < 5)
                    edges |= Qt::TopEdge;
                if (at.y() >= height() - 5)
                    edges |= Qt::BottomEdge;
                if (edges && windowHandle()->startSystemResize(edges))
                    return true;
            }
#endif
            if (watched == m_title) {
                if (event->type() == QEvent::MouseButtonDblClick) {
                    toggleMaximized();
                    return true;
                }
                return windowHandle()->startSystemMove();
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void DesktopWindow::showEvent(QShowEvent *e)
{
    QMainWindow::showEvent(e);
    if (!m_screenChanged && windowHandle()) {
        m_screenChanged = connect(
            windowHandle(), &QWindow::screenChanged, this, [this] { monitorScreen(screen()); },
            Qt::QueuedConnection);
        m_workAreaChanged = connect(screen(), &QScreen::availableGeometryChanged, this,
                                    &DesktopWindow::fitWorkArea, Qt::QueuedConnection);
    }
#ifdef Q_OS_WIN
    if (QGuiApplication::platformName() != "windows" || m_initialized == winId())
        return;
    m_initialized = winId();
    auto hwnd = reinterpret_cast<HWND>(m_initialized);
    const auto style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    SetWindowLongPtrW(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
    const MARGINS margins{1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd, &margins);
    const DWORD roundCorners = 2;
    DwmSetWindowAttribute(hwnd, 33, &roundCorners, sizeof(roundCorners));
    darkTitleBar(this);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
#endif
}

#ifdef Q_OS_WIN
bool DesktopWindow::nativeEvent(const QByteArray &type, void *message, qintptr *result)
{
    const auto *msg = static_cast<const MSG *>(message);
    if (!msg || !result)
        return false;
    // Keep the native resize loop and DWM shadow. Qt 6 expects the entire frameless
    // rectangle to be its client area, with no second non-client inset.
    if (msg->message == WM_NCCALCSIZE) {
        *result = 0;
        return true;
    }
    if (msg->message == WM_GETMINMAXINFO) {
        MONITORINFO display{};
        display.cbSize = sizeof(display);
        auto *bounds = reinterpret_cast<MINMAXINFO *>(msg->lParam);
        if (bounds && GetMonitorInfoW(MonitorFromWindow(msg->hwnd, MONITOR_DEFAULTTONEAREST), &display)) {
            const auto &work = display.rcWork;
            const auto &monitor = display.rcMonitor;
            bounds->ptMaxPosition = {work.left - monitor.left, work.top - monitor.top};
            bounds->ptMaxSize = {work.right - work.left, work.bottom - work.top};
            bounds->ptMinTrackSize = {qRound(minimumWidth() * devicePixelRatioF()),
                                      qRound(minimumHeight() * devicePixelRatioF())};
            *result = 0;
            return true;
        }
    }
    if (msg->message == WM_NCHITTEST && !isMaximized() && !isFullScreen()) {
        RECT client{};
        POINT at{GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam)};
        if (ScreenToClient(msg->hwnd, &at) && GetClientRect(msg->hwnd, &client) &&
            PtInRect(&client, at)) {
            const int margin = qRound(6 * devicePixelRatioF());
            const int column = at.x < margin ? 0 : at.x >= client.right - margin ? 2 : 1;
            const int row = at.y < margin ? 0 : at.y >= client.bottom - margin ? 2 : 1;
            constexpr int hit[3][3] = {{HTTOPLEFT, HTTOP, HTTOPRIGHT},
                                       {HTLEFT, HTCLIENT, HTRIGHT},
                                       {HTBOTTOMLEFT, HTBOTTOM, HTBOTTOMRIGHT}};
            *result = hit[row][column];
            return true;
        }
    }
    return QMainWindow::nativeEvent(type, message, result);
}
#endif
} // namespace dl
