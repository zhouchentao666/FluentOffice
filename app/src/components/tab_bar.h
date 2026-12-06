#ifndef FLUENTOFFICE_TABBAR_H
#define FLUENTOFFICE_TABBAR_H

#include <QWidget>
#include <QHBoxLayout>
#include <QColor>
#include <QPoint>

#include "fluent_icon.h"
#include "buttons.h"

/**
 * Fluent 多标签栏 —— C++ 移植自 PyQt-Fluent-Widgets components/widgets/tab_view.py。
 * 绘制参数（尺寸、圆角、选中/悬停颜色、分隔线）与原库保持一致。
 * 类名与 tab_view.qss 选择器(TabBar)一致，qss 零修改命中。
 */

class TabItem;

/// 标签关闭按钮（TabToolButton 的 C++ 版：32x24, 图标 10px, hover 圆角背景）
class TabCloseButton : public QToolButton
{
    Q_OBJECT

public:
    explicit TabCloseButton(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *e) override;
};

/// 单个标签（自绘：选中背景+边框、hover、图标、文字渐变截断、关闭按钮）
class TabItem : public QWidget
{
    Q_OBJECT

public:
    explicit TabItem(const QString &text, QWidget *parent = nullptr,
                     FluentIcon icon = FluentIcon::Document);

    void setRouteKey(const QString &key) { m_routeKey = key; }
    QString routeKey() const { return m_routeKey; }

    bool isSelected() const { return m_selected; }
    void setSelected(bool isSelected);

    bool isClosable() const { return m_closable; }
    void setClosable(bool closable);

    void setText(const QString &text);
    QString text() const { return m_text; }

    void setFluentIcon(FluentIcon icon);
    FluentIcon fluentIcon() const { return m_icon; }

    void setSelectedBackgroundColor(const QColor &light, const QColor &dark);

    void setHover(bool on);
    void setPressed(bool on);
    bool isHover() const { return m_hover; }

signals:
    void closed();          ///< 点击关闭按钮
    void doubleClicked();   ///< 双击标签
    void pressed();         ///< 按下（用于切换选中）

protected:
    void paintEvent(QPaintEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    QSize sizeHint() const override { return QSize(maximumWidth(), 36); }

private:
    void drawSelectedBackground(QPainter &p);
    void drawUnselectedBackground(QPainter &p);
    void drawIcon(QPainter &p);
    void drawText(QPainter &p);
    void forwardMouseEvent(QMouseEvent *e);

    QString m_routeKey;
    QString m_text;
    FluentIcon m_icon = FluentIcon::Document;

    bool m_selected = false;
    bool m_pressed = false;
    bool m_hover = false;
    bool m_closable = true;

    int m_borderRadius = 5;
    QColor m_lightSelectedBg = QColor(249, 249, 249);
    QColor m_darkSelectedBg = QColor(40, 40, 40);

    TabCloseButton *m_closeButton = nullptr;
    friend class TabBar;
};

/// 标签栏：标签 + “+”新建按钮，支持拖动换位
class TabBar : public QWidget
{
    Q_OBJECT

public:
    explicit TabBar(QWidget *parent = nullptr);

    TabItem *insertTab(int index, const QString &routeKey, const QString &text,
                       FluentIcon icon = FluentIcon::Document);
    TabItem *addTab(const QString &routeKey, const QString &text,
                    FluentIcon icon = FluentIcon::Document);

    void removeTab(int index);
    void removeTabByKey(const QString &routeKey);
    void setCurrentIndex(int index);
    void setCurrentTab(const QString &routeKey);

    int currentIndex() const { return m_currentIndex; }
    int count() const { return m_items.count(); }
    TabItem *tabItem(int index) const;
    TabItem *tab(const QString &routeKey) const;
    int indexOfItem(TabItem *item) const { return m_items.indexOf(item); }

    void setTabText(int index, const QString &text);
    void setTabClosable(int index, bool closable);
    void setTabsClosable(bool closable);

    void setTabMaximumWidth(int width);
    void setTabMinimumWidth(int width);

    /// “+”新建按钮的区域（TabBar 本地坐标）——用于标题栏拖动判定
    QRect addButtonRect() const { return m_addButton ? m_addButton->geometry() : QRect(); }

signals:
    void currentChanged(int index);
    void tabBarClicked(int index);
    void tabBarDoubleClicked(int index);
    void tabCloseRequested(int index);
    void tabAddRequested();
    void tabMoved(int from, int to);

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    void adjustCurrentIndexAfterRemove(int index);

    QList<TabItem *> m_items;
    QHash<QString, TabItem *> m_itemMap;
    QHBoxLayout *m_itemLayout = nullptr;

    TransparentToolButton *m_addButton = nullptr;  // “+” 按钮

    int m_currentIndex = -1;
    bool m_movable = true;
    bool m_draging = false;
    QPoint m_dragPos;

    int m_tabMaxWidth = 220;
    int m_tabMinWidth = 110;
};

#endif // FLUENTOFFICE_TABBAR_H
