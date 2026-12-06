#include "frameless_window.h"

#include <QFile>
#include <QShowEvent>
#include <QWindowStateChangeEvent>

#ifdef Q_OS_WIN
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#endif

namespace {
/// 排查日志（FO_FL_LOG=1 时写 %TEMP%\fl_native.log，发布无副作用）
void flLog(const QString &line)
{
    if (!qEnvironmentVariableIsSet("FO_FL_LOG"))
        return;
    static QFile logFile(qEnvironmentVariable("TEMP") + QStringLiteral("\\fl_native.log"));
    if (!logFile.isOpen()) {
        logFile.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text);
        logFile.seek(logFile.size());
    }
    logFile.write((line + QLatin1Char('\n')).toUtf8());
    logFile.flush();
}
} // namespace

FramelessWindow::FramelessWindow(QWidget *parent) : QMainWindow(parent)
{
#ifdef Q_OS_WIN
    // 保留原生窗口样式，仅通过 WM_NCCALCSIZE 去掉标题栏。
    // 不设置 Qt::FramelessWindowHint —— 保证系统动画、Snap、DWM 阴影可用。
#endif
}

int FramelessWindow::resizeBorderWidth() const
{
#ifdef Q_OS_WIN
    return GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
#else
    return 8;
#endif
}

void FramelessWindow::extendFrameIntoClientArea()
{
#ifdef Q_OS_WIN
    if (m_frameExtended)
        return;
    m_frameExtended = true;
    // 1px 下边框扩展：让 DWM 绘制阴影，Win11 自动圆角
    HWND hwnd = reinterpret_cast<HWND>(winId());
    MARGINS margins = {0, 0, 1, 0};
    DwmExtendFrameIntoClientArea(hwnd, &margins);
#endif
}

bool FramelessWindow::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
#ifdef Q_OS_WIN
    // 对照实验开关：FO_NO_FL_NATIVE=1 时完全绕过自定义原生处理（排查用）
    if (qEnvironmentVariableIsSet("FO_NO_FL_NATIVE"))
        return QMainWindow::nativeEvent(eventType, message, result);
    MSG *msg = static_cast<MSG *>(message);
    return handleNativeEvent(reinterpret_cast<quintptr>(msg->hwnd),
                             static_cast<quintptr>(msg->message),
                             static_cast<quintptr>(msg->wParam),
                             static_cast<qintptr>(msg->lParam), result);
#else
    Q_UNUSED(eventType); Q_UNUSED(message); Q_UNUSED(result);
    return QMainWindow::nativeEvent(eventType, message, result);
#endif
}

#ifdef Q_OS_WIN
bool FramelessWindow::handleNativeEvent(quintptr hwndPtr, quintptr message, quintptr wParam,
                                        qintptr lParam, qintptr *result)
{
    const HWND hwnd = reinterpret_cast<HWND>(hwndPtr);
    const UINT msg = static_cast<UINT>(message);

    switch (msg) {
    case WM_SIZE: {
        // 排查日志：0=restored 1=minimized 2=maximized
        flLog(QStringLiteral("[FL] WM_SIZE wp=%1 iconic=%2 zoomed=%3 geo=%4x%5")
                  .arg(wParam).arg(IsIconic(hwnd)).arg(IsZoomed(hwnd))
                  .arg(width()).arg(height()));
        return false;
    }
    case WM_NCCALCSIZE: {
        // wParam=TRUE：请求计算非客户区。返回 0 = 没有非客户区（标题栏消失），
        // 但 WS_THICKFRAME 仍在 —— 系统动画/阴影/圆角保留。
        if (wParam == TRUE) {
            // 关键：最小化时必须交还 DefWindowProc。窗口最小化时位于屏幕外
            // (-32000,-32000)，系统还原依赖标准 NCCALCSIZE 反馈重建几何；
            // 若此处仍返回 0 接管，还原后会卡在屏幕外位置或变成错误大小
            //（表现为“最小化再打开，软件卡着”）。Chromium 同款特判。
            // FO_NO_ICONIC_GUARD=1：临时关闭此特判（A/B 对照排查用）
            if (IsIconic(hwnd) && !qEnvironmentVariableIsSet("FO_NO_ICONIC_GUARD"))
                return false;
            if (IsMaximized(hwnd)) {
                // 最大化时窗口比工作区大出一个 resize 边框，向内缩回
                auto *params = reinterpret_cast<NCCALCSIZE_PARAMS *>(lParam);
                const int border = resizeBorderWidth();
                params->rgrc[0].left += border;
                params->rgrc[0].top += border;
                params->rgrc[0].right -= border;
                params->rgrc[0].bottom -= border;
            }
            *result = 0;
            return true;
        }
        return false;
    }

    case WM_NCHITTEST: {
        // 纯 Win32 计算，避免 Qt 坐标函数在窗口过程内重入
        RECT rc;
        GetWindowRect(hwnd, &rc);
        const qreal dpr = devicePixelRatioF();
        const int x = qRound((GET_X_LPARAM(lParam) - rc.left) / dpr);
        const int y = qRound((GET_Y_LPARAM(lParam) - rc.top) / dpr);
        const QPoint local(x, y);
        const int b = resizeBorderWidth();
        const bool maximized = IsMaximized(hwnd);

        // 四边/四角调整大小（最大化时禁用）
        if (!maximized) {
            if (local.x() <= b && local.y() <= b)                       { *result = HTTOPLEFT;     return true; }
            if (local.x() >= width() - b && local.y() <= b)             { *result = HTTOPRIGHT;    return true; }
            if (local.x() <= b && local.y() >= height() - b)            { *result = HTBOTTOMLEFT;  return true; }
            if (local.x() >= width() - b && local.y() >= height() - b)  { *result = HTBOTTOMRIGHT; return true; }
            if (local.x() <= b)                                         { *result = HTLEFT;        return true; }
            if (local.x() >= width() - b)                               { *result = HTRIGHT;       return true; }
            if (local.y() <= b)                                         { *result = HTTOP;         return true; }
            if (local.y() >= height() - b)                              { *result = HTBOTTOM;      return true; }
        }

        // 注：不返回 HTMAXBUTTON —— 系统会在该处绘制旧版原生最大化按钮浮层；
        // 最大化按钮点击由 Qt 自绘按钮处理，Snap Layouts 弃用。
        // 标题栏拖动区
        if (local.y() < titleBarHeight() && isInTitleBarDragArea(local)) {
            *result = HTCAPTION;
            return true;
        }

        *result = HTCLIENT;
        return true;
    }

    default:
        return false;
    }
}
#endif // Q_OS_WIN

bool FramelessWindow::isInTitleBarDragArea(const QPoint &localPos) const
{
    return localPos.y() < m_titleBarHeight;
}

void FramelessWindow::showEvent(QShowEvent *e)
{
    QMainWindow::showEvent(e);
    extendFrameIntoClientArea();
}

void FramelessWindow::changeEvent(QEvent *e)
{
    QMainWindow::changeEvent(e);
#ifdef Q_OS_WIN
    if (e->type() == QEvent::WindowStateChange) {
        const HWND hwnd = reinterpret_cast<HWND>(winId());
        flLog(QStringLiteral("[FL] WindowStateChange state=%1 iconic=%2 zoomed=%3 geo=(%4,%5,%6,%7)")
                  .arg(int(windowState())).arg(IsIconic(hwnd)).arg(IsZoomed(hwnd))
                  .arg(geometry().x()).arg(geometry().y())
                  .arg(geometry().width()).arg(geometry().height()));
        onMaximizeChanged(IsMaximized(hwnd));
    }
#endif
}

void FramelessWindow::minimizeWindow()
{
#ifdef Q_OS_WIN
    SendMessageW(reinterpret_cast<HWND>(winId()), WM_SYSCOMMAND, SC_MINIMIZE, 0);
#endif
}

void FramelessWindow::toggleMaximizeWindow()
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(winId());
    SendMessageW(hwnd, WM_SYSCOMMAND, IsMaximized(hwnd) ? SC_RESTORE : SC_MAXIMIZE, 0);
#endif
}

void FramelessWindow::closeWindow()
{
#ifdef Q_OS_WIN
    SendMessageW(reinterpret_cast<HWND>(winId()), WM_SYSCOMMAND, SC_CLOSE, 0);
#endif
}
