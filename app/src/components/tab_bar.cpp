#include "tab_bar.h"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QEnterEvent>

#include "../app/theme.h"

// ============================ TabCloseButton ============================

TabCloseButton::TabCloseButton(QWidget *parent) : QToolButton(parent)
{
    setFixedSize(32, 24);
    setCursor(Qt::PointingHandCursor);
    setToolTip(tr("关闭"));
}

void TabCloseButton::paintEvent(QPaintEvent *e)
{
    Q_UNUSED(e)
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing);

    // hover 圆角背景（对应原库 TransparentToolButton 的 hover qss）
    if (isDown()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(Theme::instance()->isDark() ? QColor(255, 255, 255, 18)
                                                     : QColor(0, 0, 0, 18));
        painter.drawRoundedRect(rect().adjusted(2, 1, -2, -1), 4, 4);
    } else if (underMouse()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(Theme::instance()->isDark() ? QColor(255, 255, 255, 14)
                                                     : QColor(0, 0, 0, 9));
        painter.drawRoundedRect(rect().adjusted(2, 1, -2, -1), 4, 4);
    }

    // 图标颜色 #484848 / #eaeaea（原库 TabToolButton._drawIcon）
    const bool dark = Theme::instance()->isDark();
    painter.setOpacity(dark ? 0.92 : 0.72);
    QPixmap pm = FluentIcons::pixmap(FluentIcon::Close, QSize(10, 10), dark);
    painter.drawPixmap(rect().center() - pm.rect().center() / int(1), pm);
}

// ============================ TabItem ============================

TabItem::TabItem(const QString &text, QWidget *parent, FluentIcon icon)
    : QWidget(parent), m_text(text), m_icon(icon)
{
    setFont([&] {
        QFont f = this->font();
        f.setPointSizeF(8.5);   // 原库 setFont(self, 12) 的 px(15px) ≈ 8.5pt
        return f;
    }());
    setFixedHeight(36);
    setMaximumWidth(240);
    setMinimumWidth(64);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
    setMouseTracking(false);
    setToolTip(text);

    m_closeButton = new TabCloseButton(this);
    connect(m_closeButton, &QToolButton::clicked, this, &TabItem::closed);
    m_closeButton->move(width() - 6 - m_closeButton->width(),
                        height() / 2 - m_closeButton->height() / 2);
}

void TabItem::setSelected(bool isSelected)
{
    m_selected = isSelected;
    update();
    if (isSelected)
        raise();
}

void TabItem::setClosable(bool closable)
{
    m_closable = closable;
    m_closeButton->setVisible(closable);
    update();
}

void TabItem::setText(const QString &text)
{
    m_text = text;
    setToolTip(text);
    update();
}

void TabItem::setFluentIcon(FluentIcon icon)
{
    m_icon = icon;
    update();
}

void TabItem::setSelectedBackgroundColor(const QColor &light, const QColor &dark)
{
    m_lightSelectedBg = light;
    m_darkSelectedBg = dark;
    update();
}

void TabItem::setHover(bool on)
{
    if (m_hover == on)
        return;
    m_hover = on;
    update();
}

void TabItem::setPressed(bool on)
{
    if (m_pressed == on)
        return;
    m_pressed = on;
    update();
}

void TabItem::paintEvent(QPaintEvent *e)
{
    Q_UNUSED(e)
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);

    if (m_selected)
        drawSelectedBackground(painter);
    else
        drawUnselectedBackground(painter);

    drawIcon(painter);
    drawText(painter);
}

/// 原库 TabItem._drawSelectedBackground
void TabItem::drawSelectedBackground(QPainter &painter)
{
    const qreal w = width(), h = height();
    const qreal r = m_borderRadius;
    const qreal d = 2 * r;
    const bool isDark = Theme::instance()->isDark();

    // 顶部/侧边边框
    QPainterPath path;
    path.arcMoveTo(1, h - d - 1, d, d, 225);
    path.arcTo(1, h - d - 1, d, d, 225, -45);
    path.lineTo(1, r);
    path.arcTo(1, 1, d, d, -180, -90);
    path.lineTo(w - r, 1);
    path.arcTo(w - d - 1, 1, d, d, 90, -90);
    path.lineTo(w - 1, h - r);
    path.arcTo(w - d - 1, h - d - 1, d, d, 0, -45);

    QColor topBorderColor(0, 0, 0, 20);
    if (isDark) {
        if (m_pressed)
            topBorderColor = QColor(255, 255, 255, 18);
        else if (m_hover)
            topBorderColor = QColor(255, 255, 255, 13);
    } else {
        topBorderColor = QColor(0, 0, 0, 16);
    }
    painter.strokePath(path, topBorderColor);

    // 底部边框
    QPainterPath bottomPath;
    bottomPath.arcMoveTo(1, h - d - 1, d, d, 225);
    bottomPath.arcTo(1, h - d - 1, d, d, 225, 45);
    bottomPath.lineTo(w - r - 1, h - 1);
    bottomPath.arcTo(w - d - 1, h - d - 1, d, d, 270, 45);
    QColor bottomBorderColor = topBorderColor;
    if (!isDark)
        bottomBorderColor = QColor(0, 0, 0, 63);
    painter.strokePath(bottomPath, bottomBorderColor);

    // 背景
    painter.setPen(Qt::NoPen);
    painter.setBrush(isDark ? m_darkSelectedBg : m_lightSelectedBg);
    painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), r, r);
}

/// 原库 TabItem._drawNotSelectedBackground
void TabItem::drawUnselectedBackground(QPainter &painter)
{
    if (!(m_pressed || m_hover))
        return;

    const bool isDark = Theme::instance()->isDark();
    QColor color = m_pressed ? (isDark ? QColor(255, 255, 255, 12) : QColor(0, 0, 0, 7))
                             : (isDark ? QColor(255, 255, 255, 15) : QColor(0, 0, 0, 10));
    painter.setBrush(color);
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), m_borderRadius, m_borderRadius);
}

void TabItem::drawIcon(QPainter &painter)
{
    if (!m_selected)
        painter.setOpacity(Theme::instance()->isDark() ? 0.79 : 0.61);
    const QPixmap pm = FluentIcons::pixmap(m_icon, QSize(16, 16), Theme::instance()->isDark());
    painter.drawPixmap(QRect(10, 10, 16, 16), pm);
    painter.setOpacity(1.0);
}

/// 原库 TabItem._drawText：超长文字用线性渐变淡出
void TabItem::drawText(QPainter &painter)
{
    const QFontMetrics fm(font());
    const int tw = fm.horizontalAdvance(m_text);

    QRectF textRect;
    if (m_closeButton && m_closeButton->isVisible())
        textRect = QRectF(33, 0, width() - 70, height());
    else
        textRect = QRectF(33, 0, width() - 45, height());

    QColor color = Theme::instance()->isDark() ? QColor(255, 255, 255) : QColor(0, 0, 0);
    const qreal rw = textRect.width();

    QPen pen;
    if (tw > rw) {
        QLinearGradient gradient(textRect.x(), 0, tw + textRect.x(), 0);
        gradient.setColorAt(0, color);
        gradient.setColorAt(qMax(0.0, (rw - 10) / tw), color);
        gradient.setColorAt(qMax(0.0, rw / tw), QColor(0, 0, 0, 0));
        gradient.setColorAt(1, QColor(0, 0, 0, 0));
        pen.setBrush(QBrush(gradient));
    } else {
        pen.setColor(color);
    }

    painter.setPen(pen);
    painter.setFont(font());
    painter.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, m_text);
}

void TabItem::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    if (m_closeButton)
        m_closeButton->move(width() - 6 - m_closeButton->width(),
                            height() / 2 - m_closeButton->height() / 2);
}

void TabItem::enterEvent(QEnterEvent *e)
{
    QWidget::enterEvent(e);
    setHover(true);
}

void TabItem::leaveEvent(QEvent *e)
{
    QWidget::leaveEvent(e);
    setHover(false);
    setPressed(false);
}

void TabItem::mousePressEvent(QMouseEvent *e)
{
    QWidget::mousePressEvent(e);
    if (e->button() == Qt::LeftButton) {
        setPressed(true);
        emit pressed();
    }
    forwardMouseEvent(e);
}

void TabItem::mouseReleaseEvent(QMouseEvent *e)
{
    QWidget::mouseReleaseEvent(e);
    setPressed(false);
    forwardMouseEvent(e);
}

void TabItem::mouseMoveEvent(QMouseEvent *e)
{
    QWidget::mouseMoveEvent(e);
    forwardMouseEvent(e);
}

void TabItem::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton)
        emit doubleClicked();
    QWidget::mouseDoubleClickEvent(e);
}

/// 原库 TabItem._forwardMouseEvent：把事件转发给 TabBar 处理拖动
void TabItem::forwardMouseEvent(QMouseEvent *e)
{
    QMouseEvent forwarded(e->type(), QPointF(mapToParent(e->position().toPoint())),
                          e->button(), e->buttons(), e->modifiers());
    QApplication::sendEvent(parentWidget(), &forwarded);
}

// ============================ TabBar ============================

TabBar::TabBar(QWidget *parent) : QWidget(parent)
{
    setFixedHeight(46);
    setObjectName(QStringLiteral("TabBar"));

    m_itemLayout = new QHBoxLayout;
    m_itemLayout->setContentsMargins(5, 5, 5, 5);
    m_itemLayout->setSpacing(0);
    m_itemLayout->setSizeConstraint(QLayout::SetMinAndMaxSize);

    m_addButton = new TransparentToolButton(FluentIcon::Add, this);
    m_addButton->setFixedSize(32, 28);
    m_addButton->setIconSize(QSize(12, 12));
    m_addButton->setToolTip(tr("新建标签页"));
    connect(m_addButton, &QToolButton::clicked, this, &TabBar::tabAddRequested);

    QHBoxLayout *widgetLayout = new QHBoxLayout;
    widgetLayout->setContentsMargins(0, 0, 0, 0);
    widgetLayout->addWidget(m_addButton, 0, Qt::AlignLeft | Qt::AlignVCenter);

    QHBoxLayout *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(3);
    layout->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    layout->addLayout(m_itemLayout);
    layout->addLayout(widgetLayout);
    layout->addStretch(1);
}

TabItem *TabBar::insertTab(int index, const QString &routeKey, const QString &text, FluentIcon icon)
{
    if (m_itemMap.contains(routeKey)) {
        qWarning("TabBar: duplicate route key `%s`", qPrintable(routeKey));
        return nullptr;
    }

    if (index < 0 || index > m_items.count())
        index = m_items.count();

    if (index <= m_currentIndex && m_currentIndex >= 0)
        m_currentIndex++;

    auto *item = new TabItem(text, this, icon);
    item->setRouteKey(routeKey);
    item->setMinimumWidth(m_tabMinWidth);
    item->setMaximumWidth(m_tabMaxWidth);
    item->setSelectedBackgroundColor(QColor(249, 249, 249), QColor(40, 40, 40));

    connect(item, &TabItem::pressed, this, [this, item] {
        for (TabItem *it : m_items)
            it->setSelected(it == item);
        const int index = m_items.indexOf(item);
        emit tabBarClicked(index);
        if (index != m_currentIndex) {
            m_currentIndex = index;
            emit currentChanged(index);
        }
    });
    connect(item, &TabItem::doubleClicked, this, [this, item] {
        emit tabBarDoubleClicked(m_items.indexOf(item));
    });
    connect(item, &TabItem::closed, this, [this, item] {
        emit tabCloseRequested(m_items.indexOf(item));
    });

    m_itemLayout->insertWidget(index, item, 1);
    m_items.insert(index, item);
    m_itemMap.insert(routeKey, item);

    if (m_items.count() == 1)
        setCurrentIndex(0);

    return item;
}

TabItem *TabBar::addTab(const QString &routeKey, const QString &text, FluentIcon icon)
{
    return insertTab(-1, routeKey, text, icon);
}

void TabBar::removeTab(int index)
{
    if (index < 0 || index >= m_items.count())
        return;

    // 原库 TabBar.removeTab 的索引调整逻辑
    if (index < m_currentIndex) {
        m_currentIndex--;
    } else if (index == m_currentIndex) {
        if (m_currentIndex > 0) {
            m_currentIndex--;
        } else if (m_items.count() == 1) {
            m_currentIndex = -1;
        } else {
            m_currentIndex = 0;
        }
    }

    TabItem *item = m_items.takeAt(index);
    m_itemMap.remove(item->routeKey());
    m_itemLayout->removeWidget(item);
    item->deleteLater();

    // 让新的当前标签呈现选中态
    if (m_currentIndex >= 0 && m_currentIndex < m_items.count())
        m_items[m_currentIndex]->setSelected(true);

    update();
    emit currentChanged(m_currentIndex);
}

void TabBar::removeTabByKey(const QString &routeKey)
{
    TabItem *item = m_itemMap.value(routeKey, nullptr);
    if (item)
        removeTab(m_items.indexOf(item));
}

void TabBar::setCurrentIndex(int index)
{
    if (index == m_currentIndex || index < 0 || index >= m_items.count())
        return;

    if (m_currentIndex >= 0 && m_currentIndex < m_items.count())
        m_items[m_currentIndex]->setSelected(false);

    m_currentIndex = index;
    m_items[index]->setSelected(true);
    emit currentChanged(index);
}

void TabBar::setCurrentTab(const QString &routeKey)
{
    TabItem *item = m_itemMap.value(routeKey, nullptr);
    if (item)
        setCurrentIndex(m_items.indexOf(item));
}

TabItem *TabBar::tabItem(int index) const
{
    return (0 <= index && index < m_items.count()) ? m_items.at(index) : nullptr;
}

TabItem *TabBar::tab(const QString &routeKey) const
{
    return m_itemMap.value(routeKey, nullptr);
}

void TabBar::setTabText(int index, const QString &text)
{
    if (TabItem *item = tabItem(index))
        item->setText(text);
}

void TabBar::setTabClosable(int index, bool closable)
{
    if (TabItem *item = tabItem(index))
        item->setClosable(closable);
}

void TabBar::setTabsClosable(bool closable)
{
    for (TabItem *item : m_items)
        item->setClosable(closable);
}

void TabBar::setTabMaximumWidth(int width)
{
    m_tabMaxWidth = width;
    for (TabItem *item : m_items)
        item->setMaximumWidth(width);
}

void TabBar::setTabMinimumWidth(int width)
{
    m_tabMinWidth = width;
    for (TabItem *item : m_items)
        item->setMinimumWidth(width);
}

/// 原库 TabBar.paintEvent：绘制标签间分隔线（悬停/选中的两侧不画）
void TabBar::paintEvent(QPaintEvent *e)
{
    Q_UNUSED(e)
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing);

    const QColor color = Theme::instance()->isDark() ? QColor(255, 255, 255, 21)
                                                     : QColor(0, 0, 0, 15);
    painter.setPen(color);

    for (int i = 0; i < m_items.count(); ++i) {
        TabItem *item = m_items.at(i);
        if (!item->isVisible())
            continue;
        bool canDraw = !(item->isHover() || item->isSelected());
        if (i < m_items.count() - 1) {
            TabItem *next = m_items.at(i + 1);
            if (next->isVisible() && (next->isHover() || next->isSelected()))
                canDraw = false;
        }
        if (canDraw) {
            const int x = item->geometry().right();
            const int y = height() / 2 - 8;
            painter.drawLine(x, y, x, y + 16);
        }
    }
}

/// 原库 TabBar.mousePressEvent：记录拖动起点
void TabBar::mousePressEvent(QMouseEvent *e)
{
    QWidget::mousePressEvent(e);
    if (!m_movable || e->button() != Qt::LeftButton)
        return;

    // 仅在标签区域内启动拖动（“+”按钮区域除外）
    const QWidget *last = m_items.isEmpty() ? nullptr : m_items.last();
    const QRect region(0, 0, last ? last->geometry().right() : 0, height());
    if (region.contains(e->position().toPoint()))
        m_dragPos = e->position().toPoint();
}

/// 原库 TabBar.mouseMoveEvent：拖动当前标签，越过邻签中心点时交换
void TabBar::mouseMoveEvent(QMouseEvent *e)
{
    QWidget::mouseMoveEvent(e);
    if (!m_movable || m_items.count() <= 1)
        return;

    const int index = m_currentIndex;
    if (index < 0 || index >= m_items.count())
        return;

    TabItem *item = m_items.at(index);
    const int dx = e->position().toPoint().x() - m_dragPos.x();
    m_dragPos = e->position().toPoint();

    // 首个标签不能向左移出，末尾标签不能向右移出
    if (index == 0 && dx < 0 && item->x() <= 0)
        return;
    if (index == m_items.count() - 1 && dx > 0) {
        const int rightEdge = m_items.last()->geometry().right();
        if (item->geometry().right() >= rightEdge)
            return;
    }

    item->move(item->x() + dx, item->y());
    m_draging = true;

    if (dx < 0 && index > 0) {
        TabItem *sibling = m_items.at(index - 1);
        if (item->x() < sibling->geometry().center().x()) {
            // 与左侧兄弟交换
            m_items.swapItemsAt(index, index - 1);
            m_currentIndex = index - 1;
            m_itemLayout->removeWidget(item);
            m_itemLayout->removeWidget(sibling);
            m_itemLayout->insertWidget(index - 1, item, 1);
            m_itemLayout->insertWidget(index, sibling, 1);
            emit tabMoved(index, index - 1);
            update();
        }
    } else if (dx > 0 && index < m_items.count() - 1) {
        TabItem *sibling = m_items.at(index + 1);
        if (item->geometry().right() > sibling->geometry().center().x()) {
            // 与右侧兄弟交换
            m_items.swapItemsAt(index, index + 1);
            m_currentIndex = index + 1;
            m_itemLayout->removeWidget(item);
            m_itemLayout->removeWidget(sibling);
            m_itemLayout->insertWidget(index + 1, item, 1);
            m_itemLayout->insertWidget(index, sibling, 1);
            emit tabMoved(index, index + 1);
            update();
        }
    }
}

void TabBar::mouseReleaseEvent(QMouseEvent *e)
{
    QWidget::mouseReleaseEvent(e);
    if (!m_movable || !m_draging)
        return;

    m_draging = false;
    // 归位：重新按布局排列
    TabItem *item = m_items.value(m_currentIndex, nullptr);
    if (item) {
        m_itemLayout->update();
        item->move(item->geometry().x(), item->y());
        update();
    }
}
