#include "fluent_menu.h"

#include <QApplication>
#include <QEvent>
#include <QFontMetrics>
#include <QGraphicsDropShadowEffect>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>

#include "../app/theme.h"

namespace {

constexpr int ItemHeight = 28;
constexpr int IconSize = 14;
constexpr int SeparatorHeight = 9;
constexpr int SubMenuDelay = 400;   // ms，防抖（同参考库）

const int RoleAction = Qt::UserRole;          // QAction*
const int RoleSubmenu = Qt::UserRole + 1;     // 是否子菜单条目

/// 去掉助记符前缀 "&"（"编辑(&E)" → "编辑(E)"；"&&" → "&"）
QString stripMnemonic(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (int i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (c == u'&') {
            if (i + 1 < text.size() && text.at(i + 1) == u'&') {
                out += c;
                ++i;
            }
            continue;
        }
        out += c;
    }
    return out;
}

QColor themeAccent()
{
    return Theme::instance()->themeColor();
}

} // namespace

// ============================ FluentMenuDelegate ============================

void FluentMenuDelegate::paint(QPainter *p, const QStyleOptionViewItem &opt,
                               const QModelIndex &index) const
{
    const bool dark = Theme::instance()->isDark();

    // ---- 分隔线 ----
    if (index.data(Qt::DecorationRole).toString() == QLatin1String("separator")) {
        p->save();
        QPen pen(dark ? QColor(255, 255, 255, 25) : QColor(0, 0, 0, 25), 1);
        pen.setCosmetic(true);
        p->setPen(pen);
        const QRect r = opt.rect;
        p->drawLine(6, r.y() + 4, r.width() + 12, r.y() + 4);
        p->restore();
        return;
    }

    const auto *act = index.data(RoleAction).value<QAction *>();
    const bool isSubmenu = index.data(RoleSubmenu).toBool();

    p->save();

    // ---- 可勾选条目：左侧圆点指示器，正文右移 24px ----
    QStyleOptionViewItem o = opt;
    if (act && act->isCheckable()) {
        const QRectF ind(opt.rect.left() + 10, opt.rect.top() + (opt.rect.height() - 14) / 2.0, 14, 14);
        if (act->isChecked()) {
            p->setPen(QPen(themeAccent(), 1.5));
            p->setBrush(themeAccent());
            p->drawEllipse(ind.adjusted(1, 1, -1, -1));
            p->setPen(QPen(Qt::white, 1.8, Qt::SolidLine, Qt::RoundCap));
            QPainterPath check;
            check.moveTo(ind.left() + 3.5, ind.center().y() + 0.5);
            check.lineTo(ind.center().x() - 0.5, ind.bottom() - 4);
            check.lineTo(ind.right() - 3.5, ind.top() + 4);
            p->drawPath(check);
        } else {
            p->setPen(QPen(dark ? QColor(255, 255, 255, 77) : QColor(0, 0, 0, 72), 1.2));
            p->setBrush(Qt::NoBrush);
            p->drawEllipse(ind.adjusted(1, 1, -1, -1));
        }
        p->setBrush(Qt::NoBrush);
        p->setPen(Qt::NoPen);
        o.rect.adjust(24, 0, 0, 0);
        o.icon = QIcon();
    }

    // ---- 条目本体（QSS 处理背景/圆角/文字色）----
    QStyledItemDelegate::paint(p, o, index);

    if (act) {
        // ---- 快捷键（右对齐 12px 灰字）----
        if (!act->shortcut().isEmpty()) {
            if (!act->isEnabled())
                p->setOpacity(dark ? 0.5 : 0.6);
            QFont f = opt.font;
            f.setPointSizeF(qMax(9.0, opt.font.pointSizeF() - 2.0));
            p->setFont(f);
            p->setPen(dark ? QColor(255, 255, 255, 200) : QColor(0, 0, 0, 153));
            const QString sc = act->shortcut().toString(QKeySequence::NativeText);
            const QFontMetrics fm(f);
            const int w = qMin(fm.horizontalAdvance(sc), 130);
            p->drawText(QRect(opt.rect.right() - 20 - w, opt.rect.top(), w, opt.rect.height()),
                        Qt::AlignVCenter | Qt::AlignRight, sc);
            p->setOpacity(1.0);
        }

        // ---- 子菜单箭头（chevron right 9px）----
        if (isSubmenu) {
            const QColor c = act->isEnabled()
                ? QColor(dark ? Qt::white : Qt::black)
                : QColor(dark ? QColor(255, 255, 255, 102) : QColor(0, 0, 0, 112));
            p->setPen(QPen(c, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const qreal cy = opt.rect.center().y();
            const qreal x = opt.rect.right() - 19;
            QPainterPath arrow;
            arrow.moveTo(x, cy - 4);
            arrow.lineTo(x + 4, cy);
            arrow.lineTo(x, cy + 4);
            p->drawPath(arrow);
        }
    }

    p->restore();
}

// ============================ FluentMenuView ============================

FluentMenuView::FluentMenuView(QWidget *parent)
    : QListWidget(parent)
{
    setViewportMargins(0, 6, 0, 6);
    setTextElideMode(Qt::ElideNone);
    setDragEnabled(false);
    setMouseTracking(true);
    setIconSize(QSize(IconSize, IconSize));
    setFocusPolicy(Qt::NoFocus);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setItemDelegate(new FluentMenuDelegate(this));
    applyTheme();
}

void FluentMenuView::applyTheme()
{
    const bool dark = Theme::instance()->isDark();
    if (dark) {
        setStyleSheet(QStringLiteral(
            "FluentMenuView { border: 1px solid rgba(255,255,255,26); border-radius: 9px;"
            "  background-color: rgb(43,43,43); outline: none; font-size: 14px; }"
            "FluentMenuView::item { padding-left: 10px; padding-right: 10px;"
            "  border-radius: 5px; margin-left: 6px; margin-right: 6px; color: white; }"
            "FluentMenuView::item:disabled { color: rgba(255,255,255,102); }"
            "FluentMenuView::item:hover { background-color: rgba(255,255,255,20); }"
            "FluentMenuView::item:selected { background-color: rgba(255,255,255,20); color: white; }"));
    } else {
        setStyleSheet(QStringLiteral(
            "FluentMenuView { border: 1px solid rgba(0,0,0,26); border-radius: 9px;"
            "  background-color: rgb(249,249,249); outline: none; font-size: 14px; }"
            "FluentMenuView::item { padding-left: 10px; padding-right: 10px;"
            "  border-radius: 5px; margin-left: 6px; margin-right: 6px; color: black; }"
            "FluentMenuView::item:disabled { color: rgba(0,0,0,112); }"
            "FluentMenuView::item:hover { background-color: rgba(0,0,0,9); }"
            "FluentMenuView::item:selected { background-color: rgba(0,0,0,7); color: black; }"));
    }
}

int FluentMenuView::longestShortcutWidth() const
{
    QFont f = font();
    f.setPointSizeF(qMax(9.0, f.pointSizeF() - 2.0));
    const QFontMetrics fm(f);
    int max = 0;
    for (int i = 0; i < count(); ++i) {
        const auto *act = item(i)->data(RoleAction).value<QAction *>();
        if (!act || act->shortcut().isEmpty())
            continue;
        max = qMax(max, fm.horizontalAdvance(act->shortcut().toString(QKeySequence::NativeText)));
    }
    return max;
}

void FluentMenuView::adjustToContents()
{
    QSize size(1, 1);
    for (int i = 0; i < count(); ++i) {
        const QSize s = item(i)->sizeHint();
        size.setWidth(qMax(size.width(), s.width()));
        size.rheight() += s.height();
    }

    const QRect avail = screen()
        ? screen()->availableGeometry()
        : QGuiApplication::primaryScreen()->availableGeometry();

    const auto m = viewportMargins();
    size += QSize(m.left() + m.right() + 2, m.top() + m.bottom());
    size.setHeight(qMin(avail.height() - 100, size.height() + 3));
    size.setWidth(qMin(qMax(size.width(), minimumWidth()), avail.width() - 100));

    setFixedSize(size);
}

void FluentMenuView::keyPressEvent(QKeyEvent *e)
{
    // 键盘事件交给外层 QMenu 处理（方向键/回车/Esc 语义在 FluentMenu 中实现）
    e->ignore();
}

// ============================ FluentMenu ============================

FluentMenu::FluentMenu(const QString &title, QWidget *parent)
    : QMenu(title, parent)
{
    setWindowFlags(Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setSeparatorsCollapsible(false);
    setMouseTracking(true);

    m_view = new FluentMenuView(this);
    connect(m_view, &QListWidget::itemClicked, this, &FluentMenu::onItemClicked);
    connect(m_view, &QListWidget::itemEntered, this, &FluentMenu::onItemEntered);
    connect(m_view, &QListWidget::currentRowChanged, this, &FluentMenu::onCurrentRowChanged);

    // 软阴影作用于视图（参考库 setShadowEffect：blur 30 / offset (0,8) / rgba(0,0,0,30)）
    auto *shadow = new QGraphicsDropShadowEffect(m_view);
    shadow->setBlurRadius(30);
    shadow->setOffset(0, 8);
    shadow->setColor(QColor(0, 0, 0, 30));
    m_view->setGraphicsEffect(shadow);

    m_layout = new QHBoxLayout(this);
    m_layout->setContentsMargins(12, 8, 12, 20);
    m_layout->addWidget(m_view);

    m_subTimer = new QTimer(this);
    m_subTimer->setSingleShot(true);
    m_subTimer->setInterval(SubMenuDelay);
    connect(m_subTimer, &QTimer::timeout, this, [this] {
        if (m_subMenuItem && m_subMenuItem == m_hoverItem)
            openSubMenu(m_subMenuItem);
    });
}

FluentMenu::FluentMenu(QWidget *parent)
    : FluentMenu(QString(), parent)
{
}

FluentMenu *FluentMenu::addFluentSubmenu(const QString &title)
{
    auto *sub = new FluentMenu(title, this);
    sub->m_parentMenu = this;
    sub->m_isSubMenu = true;
    addMenu(sub);   // QMenu 接管所有权
    return sub;
}

QSize FluentMenu::sizeHint() const
{
    const_cast<FluentMenu *>(this)->syncView();
    const QMargins m = m_layout->contentsMargins();
    return QSize(m_view->width() + m.left() + m.right(),
                 m_view->height() + m.top() + m.bottom());
}

/// 把 QMenu::actions() 同步成列表条目（懒同步，任何改动作的路径都会在弹出前被捕获）
void FluentMenu::syncView(bool force)
{
    const QList<QAction *> acts = actions();
    if (!force && acts == m_synced && m_view->count() > 0)
        return;
    m_synced = acts;

    m_view->applyTheme();
    m_view->clear();

    bool hasIcon = false;
    for (const QAction *a : acts)
        if (!a->icon().isNull()) { hasIcon = true; break; }

    // 估算条目宽度（含快捷键预留）
    QFont font = m_view->font();
    font.setPixelSize(14);
    const QFontMetrics fm(font);
    int shortcutW = 0;
    for (const QAction *a : acts) {
        if (!a->shortcut().isEmpty())
            shortcutW = qMax(shortcutW, fm.horizontalAdvance(
                a->shortcut().toString(QKeySequence::NativeText)));
    }
    shortcutW = shortcutW ? shortcutW + 22 : 0;

    for (QAction *act : acts) {
        if (act->isSeparator()) {
            auto *item = new QListWidgetItem(m_view);
            item->setFlags(Qt::NoItemFlags);
            item->setSizeHint(QSize(qMax(60, m_view->minimumWidth() + 60), SeparatorHeight));
            item->setData(Qt::DecorationRole, QStringLiteral("separator"));
            continue;
        }

        auto *item = new QListWidgetItem(m_view);
        item->setData(RoleAction, QVariant::fromValue(act));

        if (act->menu()) {   // 子菜单条目
            const QString text = stripMnemonic(act->text());
            item->setText(hasIcon ? QStringLiteral(" ") + text : text);
            item->setData(RoleSubmenu, true);
            const int w = (hasIcon ? 72 : 60) + fm.horizontalAdvance(item->text()) + shortcutW;
            item->setSizeHint(QSize(w, ItemHeight));
        } else {
            const QString text = stripMnemonic(act->text());
            if (hasIcon) {
                if (!act->icon().isNull()) {
                    item->setIcon(act->icon());
                    item->setText(QStringLiteral(" ") + text);
                } else {
                    QPixmap blank(IconSize, IconSize);
                    blank.fill(Qt::transparent);
                    item->setIcon(QIcon(blank));
                    item->setText(QStringLiteral(" ") + text);
                }
            } else {
                item->setText(text);
            }
            const int pad = act->isCheckable() ? 24 : 0;
            const int w = (hasIcon ? 60 : 40) + fm.horizontalAdvance(item->text()) + shortcutW + pad;
            item->setSizeHint(QSize(w, ItemHeight));
            if (!act->isEnabled())
                item->setFlags(Qt::NoItemFlags);
        }

        connect(act, &QAction::changed, this, [this] { syncView(true); },
                Qt::UniqueConnection);
    }

    m_view->adjustToContents();
}

void FluentMenu::onItemClicked(QListWidgetItem *it)
{
    const bool sub = it->data(RoleSubmenu).toBool();
    if (sub) {
        openSubMenu(it);
        return;
    }

    QAction *act = it->data(RoleAction).value<QAction *>();
    if (!act || !act->isEnabled())
        return;

    if (act->isCheckable())
        act->setChecked(!act->isChecked());

    hideSelf(false);
    if (act->isCheckable())
        act->trigger();
    else
        act->trigger();
}

void FluentMenu::onItemEntered(QListWidgetItem *it)
{
    m_hoverItem = it;

    QAction *act = it->data(RoleAction).value<QAction *>();
    if (m_openSubMenu && (!act || act->menu() != m_openSubMenu))
        closeSubMenu();

    m_view->setCurrentItem(it);

    if (act && act->menu()) {
        m_subMenuItem = it;
        m_subTimer->stop();
        m_subTimer->start();
    } else {
        m_subMenuItem = nullptr;
    }
}

void FluentMenu::onCurrentRowChanged(int row)
{
    if (row < 0)
        return;
    const QListWidgetItem *it = m_view->item(row);
    if (!it)
        return;
    setActiveAction(it->data(RoleAction).value<QAction *>());
}

void FluentMenu::openSubMenu(QListWidgetItem *it)
{
    QAction *act = it->data(RoleAction).value<QAction *>();
    auto *sub = qobject_cast<FluentMenu *>(act ? act->menu() : nullptr);
    if (!sub)
        return;

    m_subTimer->stop();
    m_view->setCurrentItem(it);
    closeSubMenu();
    m_openSubMenu = sub;

    const QRect itemRect(m_view->viewport()->mapToGlobal(
                             m_view->visualItemRect(it).topLeft()),
                         m_view->visualItemRect(it).size());
    int x = itemRect.right() + 5;
    int y = itemRect.y() - 5;

    const QRect screenRect = screen()
        ? screen()->availableGeometry()
        : QGuiApplication::primaryScreen()->availableGeometry();
    const QSize subSize = sub->sizeHint();
    if (x + subSize.width() > screenRect.right())
        x = qMax(itemRect.left() - subSize.width() - 5, screenRect.left());
    if (y + subSize.height() > screenRect.bottom())
        y = screenRect.bottom() - subSize.height();
    y = qMax(y, screenRect.top());

    sub->popup(QPoint(x, y));
}

void FluentMenu::closeSubMenu()
{
    if (m_openSubMenu) {
        m_openSubMenu->closeSubMenu();
        m_openSubMenu->close();
        m_openSubMenu = nullptr;
    }
    m_subMenuItem = nullptr;
}

void FluentMenu::hideSelf(bool bySystem)
{
    m_hideBySystem = bySystem;
    m_view->clearSelection();
    closeSubMenu();
    if (m_isSubMenu)
        hide();
    else
        close();
}

void FluentMenu::hideEvent(QHideEvent *e)
{
    closeSubMenu();
    if (m_hideBySystem && m_isSubMenu && m_parentMenu)
        m_parentMenu->hideSelf(true);
    m_hideBySystem = true;
    QMenu::hideEvent(e);
}

void FluentMenu::paintEvent(QPaintEvent *e)
{
    Q_UNUSED(e)   // 窗口本体不绘制：面板/条目/阴影全部由视图 + 阴影效果负责
}

void FluentMenu::showEvent(QShowEvent *e)
{
    syncView();
    QMenu::showEvent(e);
}

void FluentMenu::keyPressEvent(QKeyEvent *e)
{
    switch (e->key()) {
    case Qt::Key_Down:
    case Qt::Key_Up: {
        const int delta = e->key() == Qt::Key_Down ? 1 : -1;
        int row = m_view->currentRow();
        if (row < 0)
            row = delta > 0 ? -1 : m_view->count();
        for (int i = row + delta; i >= 0 && i < m_view->count(); i += delta) {
            if (m_view->item(i)->flags() & Qt::ItemIsEnabled) {
                m_view->setCurrentRow(i);
                break;
            }
        }
        e->accept();
        return;
    }
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (m_view->currentItem())
            onItemClicked(m_view->currentItem());
        e->accept();
        return;
    case Qt::Key_Right:
        if (activeAction() && activeAction()->menu() && m_view->currentItem())
            openSubMenu(m_view->currentItem());
        e->accept();
        return;
    default:
        QMenu::keyPressEvent(e);
    }
}

void FluentMenu::mousePressEvent(QMouseEvent *e)
{
    QWidget *w = childAt(e->pos());
    if (w != m_view && !m_view->isAncestorOf(w)) {
        hideSelf(true);
        return;
    }
    QMenu::mousePressEvent(e);
}

void FluentMenu::mouseMoveEvent(QMouseEvent *e)
{
    if (!m_isSubMenu) {
        QMenu::mouseMoveEvent(e);
        return;
    }

    // 鼠标从子菜单移回父菜单条目区之外时，收起子菜单（同参考库）
    const QPoint pos = e->globalPosition().toPoint();
    auto *parentView = m_parentMenu ? m_parentMenu->m_view : nullptr;
    if (!parentView)
        return;

    const auto m = parentView->viewportMargins();
    QRect rect = parentView->visualItemRect(m_parentItem)
                     .translated(parentView->mapToGlobal(QPoint()));
    rect = rect.adjusted(-m.left(), m.top() + 2, 0, 0);
    if (m_parentMenu->geometry().contains(pos) && !rect.contains(pos)
            && !geometry().contains(pos)) {
        parentView->clearSelection();
        hideSelf(false);
        return;
    }
    QMenu::mouseMoveEvent(e);
}
