#include "buttons.h"

#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>
#include <QStyleOptionButton>
#include <QStyleOptionSpinBox>

#include "../app/theme.h"

PushButton::PushButton(const QString &text, QWidget *parent, FluentIcon icon, bool hasIcon)
    : QPushButton(text, parent), m_icon(icon)
{
    setProperty("hasIcon", hasIcon);
    setCursor(Qt::PointingHandCursor);
    if (hasIcon)
        updateIcon();
}

void PushButton::setFluentIcon(FluentIcon icon)
{
    m_icon = icon;
    setProperty("hasIcon", true);
    updateIcon();
}

void PushButton::updateIcon()
{
    setIcon(FluentIcons::icon(m_icon, QSize(16, 16)));
    setIconSize(QSize(16, 16));
}

PrimaryPushButton::PrimaryPushButton(const QString &text, QWidget *parent)
    : QPushButton(text, parent)
{
    setProperty("primary", true);
    setCursor(Qt::PointingHandCursor);
}

TransparentToolButton::TransparentToolButton(FluentIcon icon, QWidget *parent)
    : ToolButton(parent), m_icon(icon)
{
    setFluentIcon(icon);
}

void TransparentToolButton::setFluentIcon(FluentIcon icon)
{
    m_icon = icon;
    setIcon(FluentIcons::icon(m_icon, QSize(16, 16)));
    setIconSize(QSize(16, 16));
}

// ============================ CheckBox ============================
// 移植自 PyQt-Fluent-Widgets 的 CheckBox.paintEvent：18px 圆角方框指示器，
// 选中为主题色填充 + 白色 Accept 对勾；文本色由 check_box.qss 控制。

namespace {

QColor checkBoxBorderColor(bool hover, bool checked)
{
    const bool dark = Theme::instance()->isDark();
    if (checked)
        return Theme::instance()->themeColor(Theme::ColorRole::Primary);
    if (hover)
        return dark ? QColor(0xff, 0xff, 0xff, 140) : QColor(0, 0, 0, 140);
    return dark ? QColor(0xff, 0xff, 0xff, 112) : QColor(0, 0, 0, 122);
}

QColor checkBoxFillColor(bool hover, bool checked, bool down)
{
    const bool dark = Theme::instance()->isDark();
    if (checked)
        return Theme::instance()->themeColor(Theme::ColorRole::Primary);
    if (down)
        return dark ? QColor(255, 255, 255, 14) : QColor(0, 0, 0, 12);
    if (hover)
        return dark ? QColor(255, 255, 255, 21) : QColor(0, 0, 0, 18);
    return dark ? QColor(255, 255, 255, 15) : QColor(255, 255, 255, 179);
}

} // namespace

CheckBox::CheckBox(const QString &text, QWidget *parent)
    : QCheckBox(text, parent)
{
    setCursor(Qt::PointingHandCursor);
    connect(Theme::instance(), &Theme::themeChanged, this, &CheckBox::themeChanged);
}

void CheckBox::themeChanged()
{
    refresh();
    update();
}

void CheckBox::refresh()
{
    // 文本/尺寸由 check_box.qss 控制（类名 CheckBox）
    style()->unpolish(this);
    style()->polish(this);
}

void CheckBox::paintEvent(QPaintEvent *e)
{
    Q_UNUSED(e)
    QCheckBox::paintEvent(e);   // 先画文本（qss）

    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing);

    QStyleOptionButton opt;
    opt.initFrom(this);
    QRect ind = style()->subElementRect(QStyle::SE_CheckBoxIndicator, &opt, this);
    ind.setRect(ind.x() + 2, ind.y() + (ind.height() - 18) / 2 + 1, 18, 18);

    const bool hover = underMouse() && isEnabled();
    const bool down = isDown();
    const bool checked = isChecked();

    // 方框
    painter.setPen(QPen(checkBoxBorderColor(hover, checked), 1));
    painter.setBrush(checkBoxFillColor(hover, checked, down));
    painter.drawRoundedRect(ind, 5, 5);

    // 选中：白色对勾（同原库 Accept 图标路径）
    if (checked) {
        QPainterPath path;
        const qreal x = ind.left() + 3.5, y = ind.top() + 5.5;
        path.moveTo(x, y + 4.0);
        path.lineTo(x + 3.5, y + 7.5);
        path.lineTo(x + 10.5, y + 0.5);
        QPen pen(Qt::white, 1.8);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(path);
    }
}

// ============================ RadioButton / SpinBox ============================

RadioButton::RadioButton(const QString &text, QWidget *parent)
    : QRadioButton(text, parent)
{
    setCursor(Qt::PointingHandCursor);
}

SpinBox::SpinBox(QWidget *parent)
    : QSpinBox(parent)
{
    setCursor(Qt::PointingHandCursor);
    setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
}
