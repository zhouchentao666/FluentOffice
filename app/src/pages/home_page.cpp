#include "home_page.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QDateTime>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QFile>

#include "../app/theme.h"
#include "../app/recent_files.h"
#include "../components/fluent_icon.h"
#include "../components/fluent_dialog.h"
#include "../components/fluent_menu.h"
#include "../components/scroll_area.h"
#include "../components/search_line_edit.h"
#include "../components/card_widget.h"
#include "../components/buttons.h"

namespace {

/// 圆角图标容器（卡片中的大图标）
class IconLabel : public QWidget
{
public:
    IconLabel(FluentIcon icon, int size, QWidget *parent = nullptr)
        : QWidget(parent), m_icon(icon), m_size(size)
    {
        setFixedSize(size, size);
    }

protected:
    void paintEvent(QPaintEvent *e) override
    {
        Q_UNUSED(e)
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing);
        p.setOpacity(Theme::instance()->isDark() ? 0.9 : 0.75);
        const QPixmap pm = FluentIcons::pixmap(m_icon, QSize(m_size, m_size),
                                              Theme::instance()->isDark());
        p.drawPixmap(rect(), pm);
    }

private:
    FluentIcon m_icon;
    int m_size;
};

} // namespace

HomePage::HomePage(QWidget *parent) : QWidget(parent)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // 整页 Fluent 平滑滚动：最近文件多时不挤压、不重叠，且无横向滚动栏
    m_scroll = new SmoothScrollArea(this);
    m_content = new QWidget;
    m_scroll->setWidget(m_content);
    outer->addWidget(m_scroll);

    rebuildContent();

    // 最近文件变化（打开/保存/清空）→ 只重建最近列表
    connect(RecentFiles::instance(), &RecentFiles::changed, this, &HomePage::rebuildContent);
    // 主题切换 → 整页重建（配色/图标刷新）
    connect(Theme::instance(), &Theme::themeChanged, this, &HomePage::rebuildContent);
}

/// 安全清空布局：所有子控件立即从布局/父级脱离并延迟删除。
/// 绝不同步 delete —— 否则点击最近文件时会把“正在发 clicked() 信号的卡片”删掉，
/// 事件处理函数返回后触碰已释放对象 → 闪退。
void HomePage::clearLayoutWidgets(QLayout *layout)
{
    if (!layout)
        return;
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            w->hide();
            w->setParent(nullptr);   // 立即从可视树移除，避免新旧内容重叠
            w->deleteLater();        // 延迟销毁，让未完成的事件处理安全返回
        } else if (QLayout *sub = item->layout()) {
            clearLayoutWidgets(sub);
            delete sub;
        } else {
            delete item;
        }
    }
}

void HomePage::rebuildContent()
{
    // 1) 摘掉旧内容（延迟删除，安全）
    clearLayoutWidgets(m_content->layout());
    delete m_content->layout();
    m_recentListLayout = nullptr;

    // 2) 重建
    auto *layout = new QVBoxLayout(m_content);
    layout->setContentsMargins(48, 36, 48, 20);
    layout->setSpacing(28);

    layout->addStretch(2);
    layout->addWidget(createSearchArea(), 0, Qt::AlignHCenter);
    layout->addStretch(1);
    layout->addWidget(createQuickActions(), 0, Qt::AlignHCenter);
    layout->addStretch(2);
    layout->addWidget(createRecentArea());
    layout->addStretch(1);

    auto *footer = new QLabel(tr("FluentOffice v0.1 · Qt 6 · Fluent Design"), m_content);
    footer->setStyleSheet(QStringLiteral(
        "color: %1; font-size: 11px;")
        .arg(Theme::instance()->isDark() ? QStringLiteral("rgba(255,255,255,102)")
                                         : QStringLiteral("rgba(0,0,0,102)")));
    footer->setAlignment(Qt::AlignCenter);
    layout->addWidget(footer);

    m_content->updateGeometry();
}

QWidget *HomePage::createSearchArea()
{
    auto *search = new SearchLineEdit(m_content);
    search->setFixedWidth(460);
    connect(search, &SearchLineEdit::searchRequested, this, [](const QString &) {
        // TODO: 全局搜索，暂不实现
    });

    auto *title = new QLabel(tr("FluentOffice"), m_content);
    title->setStyleSheet(QStringLiteral(
        "font-size: 26px; font-weight: 600; color: %1;")
        .arg(Theme::instance()->isDark() ? QStringLiteral("white")
                                         : QStringLiteral("#1a1a1a")));
    title->setAlignment(Qt::AlignCenter);

    auto *wrap = new QVBoxLayout;
    wrap->setSpacing(18);
    wrap->addWidget(title);
    wrap->addWidget(search, 0, Qt::AlignHCenter);
    wrap->setContentsMargins(0, 0, 0, 0);

    auto *w = new QWidget(m_content);
    w->setLayout(wrap);
    return w;
}

QWidget *HomePage::createQuickActions()
{
    struct Action {
        bool isFileOpen;
        DocType type;
        FluentIcon icon;
        QString label;
    };
    const QList<Action> actions = {
        {false, DocType::Document,      FluentIcon::Document,  tr("新建文档")},
        {false, DocType::Markdown,      FluentIcon::Edit,      tr("新建 Markdown")},
        {false, DocType::Spreadsheet,   FluentIcon::Tiles,     tr("新建表格")},
        {false, DocType::Presentation,  FluentIcon::Album,     tr("新建演示")},
        {false, DocType::Note,          FluentIcon::History,   tr("新建便签")},
        {true,  DocType::Document,      FluentIcon::FolderAdd, tr("打开文件")},
    };

    auto *row = new QHBoxLayout;
    row->setSpacing(16);
    for (const Action &a : actions) {
        auto *card = new CardWidget(m_content);
        card->setFixedSize(124, 104);

        auto *v = new QVBoxLayout(card);
        v->setContentsMargins(12, 16, 12, 14);
        v->setSpacing(12);
        auto *icon = new IconLabel(a.icon, 32, card);
        auto *label = new QLabel(a.label, card);
        label->setStyleSheet(QStringLiteral(
            "font-size: 13px; color: %1; background: transparent; border: none;")
            .arg(Theme::instance()->isDark() ? QStringLiteral("rgba(255,255,255,200)")
                                             : QStringLiteral("rgba(0,0,0,178)")));
        v->addWidget(icon, 0, Qt::AlignHCenter);
        v->addWidget(label, 0, Qt::AlignHCenter);

        connect(card, &CardWidget::clicked, this, [this, a] {
            if (a.isFileOpen)
                emit openFileRequested();
            else
                emit createDocumentRequested(a.type);
        });

        row->addWidget(card);
    }

    auto *w = new QWidget(m_content);
    w->setLayout(row);
    return w;
}

QString HomePage::relativeTime(const QDateTime &time)
{
    const QDateTime now = QDateTime::currentDateTime();
    const QDate today = now.date();
    const QDate day = time.date();

    if (day == today)
        return time.toString(QStringLiteral("今天 hh:mm"));
    if (day == today.addDays(-1))
        return time.toString(QStringLiteral("昨天 hh:mm"));
    if (day == today.addDays(-2))
        return time.toString(QStringLiteral("前天 hh:mm"));
    return time.toString(QStringLiteral("M-dd hh:mm"));
}

FluentIcon HomePage::iconForFile(const QString &path)
{
    static const QHash<QString, FluentIcon> map = {
        {QStringLiteral("xlsx"), FluentIcon::Tiles},
        {QStringLiteral("csv"),  FluentIcon::Tiles},
        {QStringLiteral("pptx"), FluentIcon::Album},
        {QStringLiteral("ppt"),  FluentIcon::Album},
    };
    const QString suffix = QFileInfo(path).suffix().toLower();
    return map.value(suffix, FluentIcon::Document);
}

QWidget *HomePage::createRecentArea()
{
    auto *w = new QWidget(m_content);
    w->setMaximumWidth(860);

    auto *listLayout = new QVBoxLayout(w);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->setSpacing(8);
    m_recentListLayout = listLayout;

    auto *headerRow = new QHBoxLayout;
    auto *header = new QLabel(tr("最近"), w);
    header->setStyleSheet(QStringLiteral(
        "font-size: 15px; font-weight: 600; color: %1;")
        .arg(Theme::instance()->isDark() ? QStringLiteral("white")
                                         : QStringLiteral("#1a1a1a")));
    headerRow->addWidget(header);
    headerRow->addStretch(1);
    listLayout->addLayout(headerRow);

    const QList<RecentFiles::Entry> entries = RecentFiles::instance()->entries();
    if (entries.isEmpty()) {
        auto *empty = new QLabel(tr("暂无最近打开的文件，点击上方卡片或“+”开始"), w);
        empty->setStyleSheet(QStringLiteral(
            "font-size: 12px; color: %1;")
            .arg(Theme::instance()->isDark() ? QStringLiteral("rgba(255,255,255,110)")
                                             : QStringLiteral("rgba(0,0,0,100)")));
        empty->setAlignment(Qt::AlignCenter);
        listLayout->addWidget(empty);
        return w;
    }

    for (const RecentFiles::Entry &e : entries)
        listLayout->addWidget(createRecentRow(e.path, e.time));

    return w;
}

QWidget *HomePage::createRecentRow(const QString &path, const QDateTime &time)
{
    const QString name = QFileInfo(path).fileName();
    const bool compact = RecentFiles::instance()->viewMode() == RecentFiles::View::Compact;
    const bool pinned = RecentFiles::instance()->isPinned(path);

    auto *card = new CardWidget(m_content);
    card->setFixedHeight(compact ? 40 : 56);
    card->setBorderRadius(6);
    card->setToolTip(path);
    card->setProperty("recentPath", path);   // 调试/测试：标识最近文件卡片

    auto *h = new QHBoxLayout(card);
    h->setContentsMargins(16, 6, 16, 6);
    h->setSpacing(14);

    auto *icon = new IconLabel(iconForFile(path), compact ? 16 : 22, card);
    h->addWidget(icon);

    auto *nameLabel = new QLabel(name, card);
    nameLabel->setStyleSheet(QStringLiteral(
        "font-size: 13px; font-weight: 500; color: %1; background: transparent;")
        .arg(Theme::instance()->isDark() ? QStringLiteral("rgba(255,255,255,220)")
                                         : QStringLiteral("rgba(0,0,0,200)")));
    h->addWidget(nameLabel);

    // 置顶标记
    if (pinned) {
        auto *pin = new QLabel(tr("已置顶"), card);
        pin->setStyleSheet(QStringLiteral(
            "font-size: 11px; color: %1; background: %2; border-radius: 4px; padding: 1px 6px;")
            .arg(Theme::instance()->themeColor().name(QColor::HexRgb),
                 Theme::instance()->isDark() ? QStringLiteral("rgba(255,255,255,12)")
                                             : QStringLiteral("rgba(0,0,0,5)")));
        h->addWidget(pin);
    }
    h->addStretch(1);

    if (!compact) {
        auto *pathLabel = new QLabel(path, card);
        pathLabel->setStyleSheet(QStringLiteral(
            "font-size: 12px; color: %1; background: transparent;")
            .arg(Theme::instance()->isDark() ? QStringLiteral("rgba(255,255,255,120)")
                                             : QStringLiteral("rgba(0,0,0,110)")));
        h->addWidget(pathLabel);

        auto *timeLabel = new QLabel(relativeTime(time), card);
        timeLabel->setStyleSheet(QStringLiteral(
            "font-size: 12px; color: %1; background: transparent;")
            .arg(Theme::instance()->isDark() ? QStringLiteral("rgba(255,255,255,120)")
                                             : QStringLiteral("rgba(0,0,0,110)")));
        timeLabel->setFixedWidth(88);
        timeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        h->addWidget(timeLabel);
    }

    connect(card, &CardWidget::clicked, this, [this, path] {
        emit openRecentRequested(path);
    });

    // ---- 右键菜单：视图 / 排序 / 不显示 / 置顶 / 删除 ----
    card->setContextMenuPolicy(Qt::CustomContextMenu);
    // context 对象 = card：卡片销毁时连接自动断开，菜单 lambda 不会访问已删除的卡片
    connect(card, &CardWidget::customContextMenuRequested, card,
            [this, card, path](const QPoint &pos) {
        RecentFiles *rf = RecentFiles::instance();

        FluentMenu menu(this);
        // 视图
        QMenu *viewMenu = menu.addFluentSubmenu(tr("视图(&V)"));
        QAction *detailedAct = viewMenu->addAction(tr("详细视图"));
        QAction *compactAct = viewMenu->addAction(tr("紧凑视图"));
        detailedAct->setCheckable(true);
        compactAct->setCheckable(true);
        detailedAct->setChecked(rf->viewMode() == RecentFiles::View::Detailed);
        compactAct->setChecked(rf->viewMode() == RecentFiles::View::Compact);
        connect(detailedAct, &QAction::triggered, rf, [rf] {
            rf->setViewMode(RecentFiles::View::Detailed);
        });
        connect(compactAct, &QAction::triggered, rf, [rf] {
            rf->setViewMode(RecentFiles::View::Compact);
        });

        // 排序
        QMenu *sortMenu = menu.addFluentSubmenu(tr("排序(&S)"));
        QAction *timeSortAct = sortMenu->addAction(tr("按时间"));
        QAction *nameSortAct = sortMenu->addAction(tr("按名称"));
        timeSortAct->setCheckable(true);
        nameSortAct->setCheckable(true);
        timeSortAct->setChecked(rf->sortMode() == RecentFiles::Sort::TimeDesc);
        nameSortAct->setChecked(rf->sortMode() == RecentFiles::Sort::NameAsc);
        connect(timeSortAct, &QAction::triggered, rf, [rf] {
            rf->setSortMode(RecentFiles::Sort::TimeDesc);
        });
        connect(nameSortAct, &QAction::triggered, rf, [rf] {
            rf->setSortMode(RecentFiles::Sort::NameAsc);
        });

        menu.addSeparator();

        // 置顶 / 取消置顶
        QAction *pinAct = menu.addAction(rf->isPinned(path) ? tr("取消置顶") : tr("置顶"));
        connect(pinAct, &QAction::triggered, rf, [rf, path] {
            rf->setPinned(path, !rf->isPinned(path));
        });

        // 不显示（仅移出列表）
        QAction *hideAct = menu.addAction(tr("不显示"));
        connect(hideAct, &QAction::triggered, rf, [rf, path] {
            rf->remove(path);
        });

        // 删除（从磁盘删除文件，需确认）。
        // 注意：确认框不能在 menu.exec() 的弹出循环内打开——triggered 在菜单
        // 隐藏前发出，自定义半透明模态嵌在 popup 循环里易致主窗口失响应。
        // 这里只记录待删路径，菜单关闭后统一处理。
        QString pendingDelete;
        QAction *deleteAct = menu.addAction(tr("删除"));
        connect(deleteAct, &QAction::triggered, this, [&pendingDelete, path] {
            pendingDelete = path;
        });

        menu.exec(card->mapToGlobal(pos));

        if (!pendingDelete.isEmpty()) {
            const int ret = FluentMessageBox::warning(
                this, tr("删除文件"),
                tr("确定要将“%1”从磁盘删除吗？此操作不可恢复。")
                    .arg(QFileInfo(pendingDelete).fileName()),
                tr("删除"), tr("取消"));
            if (ret == QDialog::Accepted) {
                QFile::remove(pendingDelete);
                RecentFiles::instance()->remove(pendingDelete);
            }
        }
    });

    return card;
}

void HomePage::debugClickRecent(int index)
{
    int seen = 0;
    for (CardWidget *card : m_content->findChildren<CardWidget *>()) {
        if (card->property("recentPath").toString().isEmpty())
            continue;
        if (seen++ != index)
            continue;

        // 合成一次真实的 按下+释放（与鼠标点击同路径：press → release → clicked）
        const QPoint center = card->rect().center();
        const QPoint global = card->mapToGlobal(center);
        QMouseEvent press(QEvent::MouseButtonPress, center, global,
                          Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(card, &press);
        QMouseEvent release(QEvent::MouseButtonRelease, center, global,
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(card, &release);
        return;
    }
}
