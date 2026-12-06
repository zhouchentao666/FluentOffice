#ifndef FLUENTOFFICE_FRAMELESSWINDOW_H
#define FLUENTOFFICE_FRAMELESSWINDOW_H

#include <QMainWindow>

/**
 * Windows 无边框窗口（原理同 qframelesswindow / Chrome）：
 *   - 不设置 Qt::FramelessWindowHint，保留 WS_OVERLAPPEDWINDOW 原生样式
 *   - 拦截 WM_NCCALCSIZE 返回 0，"拿掉"非客户区（标题栏），客户区覆盖全窗
 *   - 拦截 WM_NCHITTEST：边缘返回 HT*（可调整大小）、标题区返回 HTCAPTION、
 *     最大化按钮处返回 HTMAXBUTTON（Win11 悬停出 Snap Layouts）
 *
 * 因为窗口样式未破坏，系统动画（最小化/还原、Aero Snap、任务栏预览）、
 * Win11 圆角与阴影全部保留。
 */
class FramelessWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit FramelessWindow(QWidget *parent = nullptr);

    /// 顶栏（标题栏）逻辑高度，默认 46
    int titleBarHeight() const { return m_titleBarHeight; }
    void setTitleBarHeight(int height) { m_titleBarHeight = height; }

public slots:
    /// 通过系统命令触发，保留系统动画
    void minimizeWindow();
    void toggleMaximizeWindow();
    void closeWindow();

protected:
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
    void showEvent(QShowEvent *e) override;
    void changeEvent(QEvent *e) override;

    /// localPos 是否落在可拖动的标题区（子类按布局重写；默认：y < titleBarHeight）
    virtual bool isInTitleBarDragArea(const QPoint &localPos) const;
    /// localPos 是否在最大化按钮上（返回 HTMAXBUTTON，供 Win11 Snap Layouts）
    virtual bool isInMaximizeButtonArea(const QPoint &localPos) const { Q_UNUSED(localPos); return false; }
    /// 最大化状态变化后回调（用于刷新最大化/还原按钮图标）
    virtual void onMaximizeChanged(bool maximized) { Q_UNUSED(maximized); }

private:
    int resizeBorderWidth() const;
    /// WM_NCCALCSIZE / WM_NCHITTEST 处理（用整型避免 Windows 头泄漏）
    bool handleNativeEvent(quintptr hwnd, quintptr message, quintptr wParam, qintptr lParam,
                           qintptr *result);
    void extendFrameIntoClientArea();

    int m_titleBarHeight = 46;
    bool m_frameExtended = false;
};

#endif // FLUENTOFFICE_FRAMELESSWINDOW_H
