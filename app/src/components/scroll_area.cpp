#include "scroll_area.h"

#include <QScrollBar>
#include <QWheelEvent>
#include <QEasingCurve>

#include "../app/theme.h"

SmoothScrollArea::SmoothScrollArea(QWidget *parent) : QScrollArea(parent)
{
    setFrameShape(QFrame::NoFrame);
    setWidgetResizable(true);
    // 只纵向滚动：横向滚动栏彻底消失（内容宽度始终跟随视口）
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setStyleSheet(QStringLiteral(
        "QScrollArea { background: transparent; }"
        "QScrollArea > QWidget > QWidget { background: transparent; }"));

    applyScrollBarStyle();
    connect(Theme::instance(), &Theme::themeChanged, this,
            &SmoothScrollArea::applyScrollBarStyle);

    // 平滑滚动动画：单段时长/缓动对应原库 COSINE 平滑模式
    m_ani = new QPropertyAnimation(verticalScrollBar(), "value", this);
    m_ani->setEasingCurve(QEasingCurve::OutSine);
    m_ani->setDuration(320);
    connect(m_ani, &QPropertyAnimation::finished, this, [this] { m_scrollTarget = -1; });
}

/// Fluent 滚动条：6px 细条、圆角半透明手柄、无箭头、槽透明（参数同原库 scroll_bar.py）
void SmoothScrollArea::applyScrollBarStyle()
{
    const bool dark = Theme::instance()->isDark();
    const QColor handle = dark ? QColor(255, 255, 255, 63) : QColor(0, 0, 0, 63);
    const QColor handleHover = dark ? QColor(255, 255, 255, 89) : QColor(0, 0, 0, 89);
    const QColor handlePress = dark ? QColor(255, 255, 255, 120) : QColor(0, 0, 0, 120);

    setStyleSheet(QStringLiteral(
        "QScrollArea { background: transparent; }"
        "QScrollArea > QWidget > QWidget { background: transparent; }"
        // 纵向
        "QScrollBar:vertical { background: transparent; width: 8px; margin: 0; border: none; }"
        "QScrollBar::handle:vertical { background: rgba(%1, %2, %3, %4);"
        " border-radius: 3px; min-height: 40px; margin: 2px 2px; }"
        "QScrollBar::handle:vertical:hover { background: rgba(%1, %2, %3, %5); }"
        "QScrollBar::handle:vertical:pressed { background: rgba(%1, %2, %3, %6); }"
        // 横向（策略上已禁用，兜底再样式化一次）
        "QScrollBar:horizontal { background: transparent; height: 8px; margin: 0; border: none; }"
        "QScrollBar::handle:horizontal { background: rgba(%1, %2, %3, %4);"
        " border-radius: 3px; min-width: 40px; margin: 2px 2px; }"
        "QScrollBar::handle:horizontal:hover { background: rgba(%1, %2, %3, %5); }"
        // 去掉两端箭头按钮与增减页背景
        "QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }"
        "QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }")
        .arg(handle.red()).arg(handle.green()).arg(handle.blue())
        .arg(handle.alpha()).arg(handleHover.alpha()).arg(handlePress.alpha()));
}

void SmoothScrollArea::wheelEvent(QWheelEvent *e)
{
    const int delta = e->angleDelta().y() != 0 ? e->angleDelta().y() : e->angleDelta().x();
    // 关闭平滑、或触摸板像素级滚动（非 120 倍数）→ 原生行为
    if (!m_smooth || delta == 0 || delta % 120 != 0) {
        QScrollArea::wheelEvent(e);
        return;
    }

    // 鼠标滚轮：完全接管（不再调基类，避免二次滚动），做平滑插值
    e->accept();
    scrollBy(delta);
}

void SmoothScrollArea::scrollBy(int delta)
{
    QScrollBar *bar = verticalScrollBar();
    if (!bar || bar->maximum() <= 0)
        return;

    // 原库 stepRatio = 1.5：滚一格走 1.5 倍行高，滚动更“顺滑”
    const int step = qRound(bar->singleStep() * 1.5);
    const int target = m_scrollTarget < 0 ? bar->value()
                                          : m_scrollTarget;   // 叠加未完成的滚动
    m_scrollTarget = qBound(bar->minimum(), target - delta / 120 * step, bar->maximum());

    m_ani->stop();
    m_ani->setStartValue(bar->value());
    m_ani->setEndValue(m_scrollTarget);
    m_ani->start();
}
