#ifndef FLUENTOFFICE_TITLEBAR_H
#define FLUENTOFFICE_TITLEBAR_H

#include <QWidget>
#include <QToolButton>
#include <QHBoxLayout>

class QLabel;

/// 窗口控制按钮基类（46x32，hover 半透明；图标用 QPainter 直绘，贴近原生）
class WindowButton : public QToolButton
{
    Q_OBJECT

public:
    enum class Kind { Minimize, Maximize, Restore, Close };

    explicit WindowButton(Kind kind, QWidget *parent = nullptr);
    void setKind(Kind kind) { m_kind = kind; update(); }
    Kind kind() const { return m_kind; }

protected:
    void paintEvent(QPaintEvent *e) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    Kind m_kind;
};

/**
 * 标题栏：左侧内容 + 右侧 窗口控制按钮组。
 * MainWindow 把 logo / TabBar / 设置按钮放进 contentLayout()，
 * “标题栏即标签栏”。
 */
class TitleBar : public QWidget
{
    Q_OBJECT

public:
    explicit TitleBar(QWidget *parent = nullptr);

    /// 内容布局（按钮组之前）
    QHBoxLayout *contentLayout() const { return m_contentLayout; }
    WindowButton *maximizeButton() const { return m_maxButton; }

signals:
    void minimizeRequested();
    void toggleMaximizeRequested();
    void closeRequested();

private:
    QHBoxLayout *m_contentLayout = nullptr;
    WindowButton *m_minButton = nullptr;
    WindowButton *m_maxButton = nullptr;
    WindowButton *m_closeButton = nullptr;
};

#endif // FLUENTOFFICE_TITLEBAR_H
