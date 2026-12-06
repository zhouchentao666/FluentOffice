#ifndef FLUENTOFFICE_BUTTONS_H
#define FLUENTOFFICE_BUTTONS_H

#include <QCheckBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QToolButton>

#include "fluent_icon.h"

/**
 * Fluent 按钮。
 * 类名与 button.qss 的选择器(PushButton / ToolButton)一致，
 * 拷贝自原库的 qss 直接命中，无需修改。
 */

/// 主按钮（带可选图标，hasIcon 属性控制 qss 左内边距）
class PushButton : public QPushButton
{
    Q_OBJECT

public:
    explicit PushButton(const QString &text, QWidget *parent = nullptr,
                        FluentIcon icon = FluentIcon::Home, bool hasIcon = false);

    void setFluentIcon(FluentIcon icon);

private:
    void updateIcon();

    FluentIcon m_icon = FluentIcon::Home;
};

/// 主题色实心按钮（PrimaryPushButton 的轻量版，qss 见 custom.qss）
class PrimaryPushButton : public QPushButton
{
    Q_OBJECT

public:
    explicit PrimaryPushButton(const QString &text, QWidget *parent = nullptr);
};

/// 工具按钮基类：类名与 button.qss 的 `ToolButton` 选择器一致
class ToolButton : public QToolButton
{
    Q_OBJECT

public:
    explicit ToolButton(QWidget *parent = nullptr) : QToolButton(parent)
    {
        setCursor(Qt::PointingHandCursor);
    }
};

/// 透明工具按钮（无边框，hover 浅色背景），对应原库 TransparentToolButton
class TransparentToolButton : public ToolButton
{
    Q_OBJECT

public:
    explicit TransparentToolButton(FluentIcon icon, QWidget *parent = nullptr);

    void setFluentIcon(FluentIcon icon);

private:
    FluentIcon m_icon;
};

/**
 * Fluent 复选框（移植自原库 CheckBox：圆角方框指示器，
 * 选中为主题色填充 + 白色对勾，随主题刷新）。
 * 类名 "CheckBox" 命中 check_box.qss。
 */
class CheckBox : public QCheckBox
{
    Q_OBJECT

public:
    explicit CheckBox(const QString &text, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *e) override;
    void themeChanged();

private:
    void refresh();   // 重新求样式（qss 文本色 + 手绘指示器）
};

/// Fluent 单选框：类名 "RadioButton" 命中 button.qss 的 Fluent 指示器规则
class RadioButton : public QRadioButton
{
    Q_OBJECT

public:
    explicit RadioButton(const QString &text, QWidget *parent = nullptr);
};

/// Fluent 数字框：类名 "SpinBox" 命中 spin_box.qss
class SpinBox : public QSpinBox
{
    Q_OBJECT

public:
    explicit SpinBox(QWidget *parent = nullptr);
};

#endif // FLUENTOFFICE_BUTTONS_H
