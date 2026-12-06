#ifndef FLUENTOFFICE_FLUENTMENU_H
#define FLUENTOFFICE_FLUENTMENU_H

#include <QHBoxLayout>
#include <QListWidget>
#include <QMenu>
#include <QStyledItemDelegate>
#include <QTimer>

class FluentMenuView;

/**
 * Fluent 圆角菜单 —— 移植 PyQt-Fluent-Widgets 的 RoundMenu 架构（根治悬停直角阴影伪影）：
 *   - FluentMenu：QMenu 子类，仅作半透明无边框弹窗容器（兼容 QMenuBar / exec()），
 *     窗口本体不做任何绘制；内部为居中的 FluentMenuView（QListWidget）
 *   - 阴影：QGraphicsDropShadowEffect 作用于视图（blur 30 / offset (0,8) / rgba(0,0,0,30)）。
 *     悬停重绘只发生在视图内部并经效果管线重绘，窗口边缘像素不再被局部刷新破坏
 *   - 面板：圆角 9px，亮 rgb(249,249,249) / 暗 rgb(43,43,43)，1px 细边框
 *   - 条目：高 28px，左右 6px 外边距 + 5px 圆角悬停高亮，图标 14px
 *   - 子菜单条目右侧 9px 箭头；可勾选条目左侧圆点指示器；快捷键右对齐 12px 灰字
 *
 * 用法与 QMenu 完全一致；子菜单请用 addFluentSubmenu()。
 */
class FluentMenu : public QMenu
{
    Q_OBJECT

public:
    explicit FluentMenu(const QString &title, QWidget *parent = nullptr);
    explicit FluentMenu(QWidget *parent = nullptr);

    /// 追加一个 Fluent 子菜单（返回子菜单本体）
    FluentMenu *addFluentSubmenu(const QString &title);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;

private:
    void syncView(bool force = false);
    void onItemClicked(QListWidgetItem *it);
    void onItemEntered(QListWidgetItem *it);
    void onCurrentRowChanged(int row);
    void openSubMenu(QListWidgetItem *it);
    void closeSubMenu();
    void hideSelf(bool bySystem);
    void moveRow(int delta);

    FluentMenuView *m_view = nullptr;
    QHBoxLayout *m_layout = nullptr;
    QTimer *m_subTimer = nullptr;          ///< 子菜单打开防抖（400ms）
    QListWidgetItem *m_hoverItem = nullptr;
    QListWidgetItem *m_subMenuItem = nullptr;
    FluentMenu *m_openSubMenu = nullptr;   ///< 当前打开的子菜单
    FluentMenu *m_parentMenu = nullptr;    ///< 作为子菜单时的父菜单
    QListWidgetItem *m_parentItem = nullptr;
    QList<QAction *> m_synced;             ///< 上次同步时的 actions 快照
    bool m_isSubMenu = false;
    bool m_hideBySystem = true;
};

/// 菜单视图（面板/条目渲染主体，悬停重绘发生在视图内部）
class FluentMenuView : public QListWidget
{
    Q_OBJECT
public:
    explicit FluentMenuView(QWidget *parent = nullptr);

    void adjustToContents();
    void applyTheme();

    int longestShortcutWidth() const;

protected:
    void keyPressEvent(QKeyEvent *e) override;

    friend class FluentMenu;
};

/// 条目绘制：分隔线 / 可勾选指示器 / 快捷键 / 子菜单箭头
class FluentMenuDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
};

#endif // FLUENTOFFICE_FLUENTMENU_H
