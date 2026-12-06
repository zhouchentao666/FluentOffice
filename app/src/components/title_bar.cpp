#include "title_bar.h"

#include <QPainter>
#include <QPainterPath>
#include <QEnterEvent>

#include "../app/theme.h"

// ============================ WindowButton ============================

WindowButton::WindowButton(Kind kind, QWidget *parent)
    : QToolButton(parent), m_kind(kind)
{
    setFixedSize(46, 32);
    setCursor(Qt::ArrowCursor);
}

void WindowButton::enterEvent(QEnterEvent *e)
{
    QToolButton::enterEvent(e);
    update();
}

void WindowButton::leaveEvent(QEvent *e)
{
    QToolButton::leaveEvent(e);
    update();
}

void WindowButton::paintEvent(QPaintEvent *e)
{
    Q_UNUSED(e)
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing);
    const bool dark = Theme::instance()->isDark();
    const bool hovered = underMouse();
    const bool down = isDown();

    // 背景：最小化/最大化 hover 半透明；关闭 hover 品牌红（同 Windows 原生）
    if (hovered || down) {
        QColor bg;
        if (m_kind == Kind::Close)
            bg = down ? QColor(0xc4, 0x2b, 0x1c).darker(110) : QColor(0xc4, 0x2b, 0x1c);
        else
            bg = down ? (dark ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 24))
                      : (dark ? QColor(255, 255, 255, 14) : QColor(0, 0, 0, 12));
        p.fillRect(rect(), bg);
    }

    // 图标：1px 描边风格，10x10 逻辑区域，同 Segoe Fluent Icons
    QColor fg = (m_kind == Kind::Close && hovered) ? QColor(255, 255, 255)
               : dark ? QColor(255, 255, 255, 221) : QColor(0, 0, 0, 191);
    p.setPen(QPen(fg, 1.0));

    QRectF r = QRectF(0, 0, 10, 10).translated((width() - 10) / 2.0, (height() - 10) / 2.0);

    switch (m_kind) {
    case Kind::Minimize:
        p.drawLine(QPointF(r.left() + 0.5, r.center().y()), QPointF(r.right() - 0.5, r.center().y()));
        break;
    case Kind::Maximize:
        p.drawRect(r.adjusted(0.5, 0.5, -0.5, -0.5));
        break;
    case Kind::Restore: {
        // 前(左下)实框 + 后(右上)部分框
        QRectF front(r.left() + 0.5, r.top() + 2.5, 6.5, 6.5);
        p.drawRect(front);
        QPainterPath path;
        path.moveTo(r.right() - 3.0, r.top() + 0.5);
        path.lineTo(r.left() + 3.5, r.top() + 0.5);
        path.lineTo(r.left() + 3.5, r.top() + 2.0);
        path.moveTo(r.right() - 0.5, r.top() + 3.0);
        path.lineTo(r.right() - 0.5, r.bottom() - 3.0);
        path.lineTo(r.right() - 2.0, r.bottom() - 3.0);
        p.drawPath(path);
        break;
    }
    case Kind::Close:
        p.drawLine(r.topLeft() + QPointF(0.5, 0.5), r.bottomRight() - QPointF(0.5, 0.5));
        p.drawLine(r.bottomLeft() + QPointF(0.5, -0.5), r.topRight() - QPointF(0.5, -0.5));
        break;
    }
}

// ============================ TitleBar ============================

TitleBar::TitleBar(QWidget *parent) : QWidget(parent)
{
    setFixedHeight(46);
    setObjectName(QStringLiteral("titleBar"));

    m_contentLayout = new QHBoxLayout;
    m_contentLayout->setContentsMargins(12, 0, 0, 0);
    m_contentLayout->setSpacing(6);

    m_minButton = new WindowButton(WindowButton::Kind::Minimize, this);
    m_minButton->setToolTip(tr("最小化"));
    m_maxButton = new WindowButton(WindowButton::Kind::Maximize, this);
    m_maxButton->setToolTip(tr("最大化"));
    m_closeButton = new WindowButton(WindowButton::Kind::Close, this);
    m_closeButton->setToolTip(tr("关闭"));

    auto *buttonsLayout = new QHBoxLayout;
    buttonsLayout->setContentsMargins(0, 0, 0, 0);
    buttonsLayout->setSpacing(0);
    buttonsLayout->addWidget(m_minButton);
    buttonsLayout->addWidget(m_maxButton);
    buttonsLayout->addWidget(m_closeButton);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(m_contentLayout, 1);
    layout->addLayout(buttonsLayout);

    connect(m_minButton, &QToolButton::clicked, this, &TitleBar::minimizeRequested);
    connect(m_maxButton, &QToolButton::clicked, this, &TitleBar::toggleMaximizeRequested);
    connect(m_closeButton, &QToolButton::clicked, this, &TitleBar::closeRequested);
}
