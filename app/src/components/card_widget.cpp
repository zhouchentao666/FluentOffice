#include "card_widget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPointer>

#include "../app/theme.h"

CardWidget::CardWidget(QWidget *parent) : QFrame(parent)
{
    setAttribute(Qt::WA_Hover);
    updateCursor();
}

void CardWidget::setClickable(bool on)
{
    m_clickable = on;
    updateCursor();
}

void CardWidget::setBorderRadius(int radius)
{
    m_borderRadius = radius;
    update();
}

void CardWidget::updateCursor()
{
    setCursor(m_clickable ? Qt::PointingHandCursor : Qt::ArrowCursor);
}

/// 原库 CardWidget.paintEvent 的配色
void CardWidget::paintEvent(QPaintEvent *e)
{
    Q_UNUSED(e)
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing);

    const bool isDark = Theme::instance()->isDark();
    QColor borderColor;
    QColor backgroundColor;

    if (isDark) {
        borderColor = m_pressed ? QColor(255, 255, 255, 16)
                    : m_hover   ? QColor(255, 255, 255, 13)
                                : QColor(255, 255, 255, 9);
        backgroundColor = m_pressed ? QColor(255, 255, 255, 0.0439 * 255)
                        : m_hover   ? QColor(255, 255, 255, 0.0817 * 255)
                                    : QColor(255, 255, 255, 0.0509 * 255);
    } else {
        borderColor = m_pressed ? QColor(0, 0, 0, 15)
                    : m_hover   ? QColor(0, 0, 0, 18)
                                : QColor(0, 0, 0, 8);
        backgroundColor = m_pressed ? QColor(249, 249, 249, 0.3 * 255)
                        : m_hover   ? QColor(252, 252, 252, 0.8478 * 255)
                                    : QColor(255, 255, 255, 0.6 * 255);
    }

    painter.setPen(borderColor);
    painter.setBrush(backgroundColor);
    painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), m_borderRadius, m_borderRadius);
}

void CardWidget::enterEvent(QEnterEvent *e)
{
    QFrame::enterEvent(e);
    m_hover = true;
    update();
}

void CardWidget::leaveEvent(QEvent *e)
{
    QFrame::leaveEvent(e);
    m_hover = false;
    m_pressed = false;
    update();
}

void CardWidget::mousePressEvent(QMouseEvent *e)
{
    QFrame::mousePressEvent(e);
    if (m_clickable && e->button() == Qt::LeftButton) {
        m_pressed = true;
        update();
    }
}

void CardWidget::mouseReleaseEvent(QMouseEvent *e)
{
    QFrame::mouseReleaseEvent(e);
    const bool wasPressed = m_pressed;
    m_pressed = false;
    update();
    if (m_clickable && wasPressed && e->button() == Qt::LeftButton && rect().contains(e->position().toPoint())) {
        // clicked() 的接收方可能同步删除本卡片（如刷新最近列表），
        // 用 QPointer 守护，emit 返回后不再触碰已释放的成员
        QPointer<CardWidget> guard(this);
        emit clicked();
        if (!guard)
            return;
    }
}
