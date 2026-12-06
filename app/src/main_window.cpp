#include "main_window.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "app/theme.h"
#include "app/recent_files.h"
#include "components/tab_bar.h"
#include "components/buttons.h"
#include "components/title_bar.h"
#include "components/find_widget.h"
#include "components/fluent_dialog.h"
#include "components/settings_dialog.h"
#include "pages/home_page.h"
#include "pages/document_page.h"
#include "pages/text_editor_page.h"
#include "pages/markdown_page.h"
#include "pages/pdf_page.h"

#include <functional>

const QString MainWindow::kHomeRouteKey = QStringLiteral("home");

MainWindow::MainWindow(QWidget *parent)
    : FramelessWindow(parent)
{
    setWindowTitle(tr("FluentOffice"));
    resize(1100, 720);
    setMinimumSize(860, 560);

    // 窗口图标：首页图标
    setWindowIcon(FluentIcons::icon(FluentIcon::Home, QSize(64, 64)));

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    layout->addWidget(createTopBar());

    m_stack = new QStackedWidget(central);
    m_stack->setObjectName(QStringLiteral("contentStack"));
    layout->addWidget(m_stack, 1);

    setCentralWidget(central);

    // ---- 首页标签（固定，不可关闭）----
    m_homePage = new HomePage(this);
    connect(m_homePage, &HomePage::createDocumentRequested, this,
            [this](HomePage::DocType type) { addDocumentTab(type); });
    connect(m_homePage, &HomePage::openRecentRequested, this, [this](const QString &path) {
        addFileTab(path);
    });

    m_stack->addWidget(m_homePage);
    m_tabBar->addTab(kHomeRouteKey, tr("首页"), FluentIcon::HomeFill);
    m_tabBar->setTabClosable(0, false);

    // ---- 信号 ----
    connect(m_tabBar, &TabBar::tabAddRequested, this, &MainWindow::onAddTabRequested);
    connect(m_tabBar, &TabBar::tabCloseRequested, this, &MainWindow::onCloseTabRequested);
    connect(m_tabBar, &TabBar::currentChanged, m_stack, &QStackedWidget::setCurrentIndex);
    connect(m_homePage, &HomePage::openFileRequested, this, &MainWindow::onOpenFileRequested);

    // 主题/主题色变化：刷新顶部栏配色与图标（全局 qss 由 Theme::refreshAll 处理）
    connect(Theme::instance(), &Theme::themeChanged, this, &MainWindow::refreshTheme);
}

void MainWindow::refreshTheme()
{
    // 顶栏背景
    m_titleBar->setStyleSheet(QStringLiteral(
        "#titleBar { background-color: %1; }")
        .arg(Theme::instance()->isDark() ? QStringLiteral("#272727")
                                         : QStringLiteral("#f3f3f3")));
    // logo 与设置按钮图标按新主题重新渲染
    if (m_logo)
        m_logo->setPixmap(FluentIcons::pixmap(FluentIcon::HomeFill, QSize(20, 20),
                                              Theme::instance()->isDark()));
    if (m_settingButton)
        m_settingButton->setFluentIcon(FluentIcon::Setting);
}

/// “+”按钮：弹出 Fluent 风格下拉菜单（新建文档/表格/演示/便签、打开文件）
void MainWindow::onAddTabRequested()
{
    QMenu menu(this);
    // 不设半透明：Win11 DWM 原生圆角 + 细边框（半透明窗口复用会出黑框）

    struct Item { HomePage::DocType type; FluentIcon icon; QString label; };
    const QList<Item> items = {
        {HomePage::DocType::Document,     FluentIcon::Document, tr("新建文档")},
        {HomePage::DocType::Markdown,     FluentIcon::Edit,     tr("新建 Markdown")},
        {HomePage::DocType::Spreadsheet,  FluentIcon::Tiles,    tr("新建表格")},
        {HomePage::DocType::Presentation, FluentIcon::Album,    tr("新建演示")},
        {HomePage::DocType::Note,         FluentIcon::History,  tr("新建便签")},
    };
    for (const Item &it : items) {
        QAction *act = menu.addAction(FluentIcons::icon(it.icon, QSize(16, 16)), it.label);
        connect(act, &QAction::triggered, this, [this, it] { addDocumentTab(it.type); });
    }

    menu.addSeparator();
    QAction *openAct = menu.addAction(FluentIcons::icon(FluentIcon::Folder, QSize(16, 16)),
                                      tr("打开文件"));
    connect(openAct, &QAction::triggered, this, &MainWindow::onOpenFileRequested);

    // 菜单出现在 “+” 按钮下方
    const QPoint global = m_tabBar->mapToGlobal(m_tabBar->addButtonRect().bottomLeft() + QPoint(0, 4));
    menu.exec(global);
}

QWidget *MainWindow::createTopBar()
{
    m_titleBar = new TitleBar(this);
    m_titleBar->setObjectName(QStringLiteral("titleBar"));
    m_titleBar->setStyleSheet(QStringLiteral(
        "#titleBar { background-color: %1; }")
        .arg(Theme::instance()->isDark() ? QStringLiteral("#272727")
                                         : QStringLiteral("#f3f3f3")));
    setTitleBarHeight(m_titleBar->height());

    auto *layout = m_titleBar->contentLayout();

    // logo（空白处可拖动窗口，logo 上可拖）
    auto *logo = new QLabel(m_titleBar);
    m_logo = logo;
    m_logo->setPixmap(FluentIcons::pixmap(FluentIcon::HomeFill, QSize(20, 20),
                                          Theme::instance()->isDark()));
    m_logo->setFixedSize(24, 24);
    m_logo->setAlignment(Qt::AlignCenter);
    m_logo->setStyleSheet(QStringLiteral("background: transparent;"));
    layout->addWidget(m_logo);

    // 标签栏（伸展）—— 标题栏即标签栏
    m_tabBar = new TabBar(m_titleBar);
    layout->addWidget(m_tabBar, 1);

    // 设置按钮
    m_settingButton = new TransparentToolButton(FluentIcon::Setting, m_titleBar);
    m_settingButton->setToolTip(tr("设置"));
    connect(m_settingButton, &QToolButton::clicked, this, [this] {
        SettingsDialog dlg(this);
        dlg.exec();
    });
    layout->addWidget(m_settingButton);

    // 窗口控制
    connect(m_titleBar, &TitleBar::minimizeRequested, this, &MainWindow::minimizeWindow);
    connect(m_titleBar, &TitleBar::toggleMaximizeRequested, this, &MainWindow::toggleMaximizeWindow);
    connect(m_titleBar, &TitleBar::closeRequested, this, &MainWindow::closeWindow);

    return m_titleBar;
}

bool MainWindow::isInTitleBarDragArea(const QPoint &localPos) const
{
    // 标题栏高度以内：只有“空白处”可拖动（logo、tab、按钮除外）
    if (localPos.y() >= titleBarHeight() || !m_titleBar)
        return false;

    QWidget *child = m_titleBar->childAt(localPos);
    if (child == m_logo)
        return true;                     // logo 区域允许拖动
    if (child == m_tabBar) {
        // TabBar 空白可拖；标签本体和 “+” 按钮不可
        const QPoint p = m_tabBar->mapFrom(const_cast<MainWindow *>(this), localPos);
        return !m_tabBar->addButtonRect().contains(p);
    }
    if (!child || child == m_titleBar)
        return true;                     // 布局间隙
    return false;                        // 按钮、设置等
}

bool MainWindow::isInMaximizeButtonArea(const QPoint &localPos) const
{
    if (!m_titleBar)
        return false;
    WindowButton *maxButton = m_titleBar->maximizeButton();
    if (!maxButton)
        return false;
    // 按钮相对主窗口的矩形（纯 Qt 树内几何计算，无 native 调用）
    const QPoint topLeft = maxButton->mapTo(const_cast<MainWindow *>(this), QPoint(0, 0));
    return QRect(topLeft, maxButton->size()).contains(localPos);
}

void MainWindow::onMaximizeChanged(bool maximized)
{
    if (m_titleBar)
        m_titleBar->maximizeButton()->setKind(maximized ? WindowButton::Kind::Restore
                                                        : WindowButton::Kind::Maximize);
}

void MainWindow::addDocumentTab(HomePage::DocType type)
{
    ++m_documentCounter;

    // 按类型命名：文档 N / Markdown N / 表格 N / 演示 N / 便签 N
    QString kind;
    switch (type) {
    case HomePage::DocType::Markdown:     kind = tr("Markdown"); break;
    case HomePage::DocType::Spreadsheet:  kind = tr("表格"); break;
    case HomePage::DocType::Presentation: kind = tr("演示"); break;
    case HomePage::DocType::Note:         kind = tr("便签"); break;
    default:                              kind = tr("文档"); break;
    }

    const QString title = tr("%1 %2").arg(kind).arg(m_documentCounter);
    const QString routeKey = QStringLiteral("doc-%1").arg(m_documentCounter);

    QWidget *page = nullptr;
    if (type == HomePage::DocType::Document) {
        // “新建文档” = 记事本式空白编辑页
        auto *editor = new TextEditorPage(QString(), this);
        connectEditorSignals(editor, routeKey);
        page = editor;
    } else if (type == HomePage::DocType::Markdown) {
        // “新建 Markdown” = Typedown 式 Markdown 编辑页
        auto *editor = new MarkdownPage(QString(), this);
        connectMarkdownSignals(editor, routeKey);
        page = editor;
    } else {
        auto *docPage = new DocumentPage(title, this);
        connect(docPage, &DocumentPage::backToHomeRequested, this, [this] {
            m_tabBar->setCurrentTab(kHomeRouteKey);
        });
        page = docPage;
    }

    page->setProperty("routeKey", routeKey);
    m_stack->addWidget(page);
    m_tabBar->addTab(routeKey, title, FluentIcon::Document);
    m_tabBar->setCurrentTab(routeKey);
}

void MainWindow::onOpenFileRequested()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开文件"), QString(),
        tr("所有支持的文件 (*.txt *.md *.log *.json *.xml *.docx *.xlsx *.pptx *.pdf);;所有文件 (*)"));
    if (path.isEmpty())
        return;
    addFileTab(path);
}

void MainWindow::addFileTab(const QString &path)
{
    const QFileInfo info(path);
    const QString canonical = info.absoluteFilePath();

    // 同一文件已打开 → 直接切换到已有标签（不重复开，重复窗口）
    for (int i = 0; i < m_stack->count(); ++i) {
        QWidget *w = m_stack->widget(i);
        if (QFileInfo(w->property("filePath").toString()).absoluteFilePath() == canonical) {
            const QString key = w->property("routeKey").toString();
            if (!key.isEmpty())
                m_tabBar->setCurrentTab(key);
            return;
        }
    }

    const QString title = info.fileName();
    const QString routeKey = QStringLiteral("file-%1").arg(++m_documentCounter);

    RecentFiles::instance()->add(path);   // 记入最近文件（去重置顶）

    QWidget *page = nullptr;
    if (isMarkdownFile(path)) {
        // Markdown → Typedown 式编辑页（源码高亮 + 实时预览 + 大纲）
        auto *editor = new MarkdownPage(path, this);
        connectMarkdownSignals(editor, routeKey);
        page = editor;
    } else if (isPdfFile(path)) {
        // PDF → PyMuPDF 引擎渲染 + 编辑（旋转/删页/高亮/文字）
        auto *pdf = new PdfPage(path, this);
        connectPdfSignals(pdf, routeKey);
        page = pdf;
    } else if (isTextFile(path)) {
        // 文本文档 → 记事本式编辑页
        auto *editor = new TextEditorPage(path, this);
        connectEditorSignals(editor, routeKey);
        page = editor;
    } else {
        page = new DocumentPage(title, this);
    }

    page->setProperty("routeKey", routeKey);
    page->setProperty("filePath", canonical);
    m_stack->addWidget(page);
    m_tabBar->addTab(routeKey, title, FluentIcon::Document);
    m_tabBar->setCurrentTab(routeKey);
}

bool MainWindow::isTextFile(const QString &path) const
{
    static const QStringList suffixes = {
        QStringLiteral("txt"), QStringLiteral("log"),
        QStringLiteral("ini"), QStringLiteral("cfg"), QStringLiteral("conf"),
        QStringLiteral("json"), QStringLiteral("xml"), QStringLiteral("html"),
        QStringLiteral("css"), QStringLiteral("js"), QStringLiteral("py"),
        QStringLiteral("cpp"), QStringLiteral("cc"), QStringLiteral("cxx"),
        QStringLiteral("h"), QStringLiteral("hpp"), QStringLiteral("java"),
        QStringLiteral("cs"), QStringLiteral("yml"), QStringLiteral("yaml"),
        QStringLiteral("bat"), QStringLiteral("ps1"), QStringLiteral("csv"),
    };
    return suffixes.contains(QFileInfo(path).suffix().toLower());
}

bool MainWindow::isPdfFile(const QString &path) const
{
    return QFileInfo(path).suffix().toLower() == QStringLiteral("pdf");
}

/// PDF 页的信号接线（同 connectEditorSignals：标题/路径/退出）
void MainWindow::connectPdfSignals(PdfPage *page, const QString &routeKey)
{
    connect(page, &PdfPage::tabTitleChanged, this, [this, routeKey](const QString &title) {
        for (int i = 0; i < m_tabBar->count(); ++i) {
            if (m_tabBar->tabItem(i) && m_tabBar->tabItem(i)->routeKey() == routeKey) {
                m_tabBar->setTabText(i, title);
                break;
            }
        }
    });
    connect(page, &PdfPage::filePathChanged, this, [this, routeKey](const QString &path) {
        for (int i = 0; i < m_stack->count(); ++i) {
            QWidget *w = m_stack->widget(i);
            if (w->property("routeKey").toString() == routeKey) {
                w->setProperty("filePath", QFileInfo(path).absoluteFilePath());
                break;
            }
        }
    });
    connect(page, &PdfPage::closeRequested, this, [this, routeKey] {
        m_tabBar->setCurrentTab(routeKey);
        onCloseTabRequested(m_tabBar->currentIndex());
    });
}

bool MainWindow::isMarkdownFile(const QString &path) const
{
    static const QStringList suffixes = {
        QStringLiteral("md"), QStringLiteral("markdown"), QStringLiteral("mdown"),
        QStringLiteral("mkd"), QStringLiteral("mdtxt"), QStringLiteral("mdtext"),
    };
    return suffixes.contains(QFileInfo(path).suffix().toLower());
}

/// Markdown 页的信号接线（同 connectEditorSignals：标题/路径/退出）
void MainWindow::connectMarkdownSignals(MarkdownPage *editor, const QString &routeKey)
{
    connect(editor, &MarkdownPage::tabTitleChanged, this, [this, routeKey](const QString &title) {
        for (int i = 0; i < m_tabBar->count(); ++i) {
            if (m_tabBar->tabItem(i) && m_tabBar->tabItem(i)->routeKey() == routeKey) {
                m_tabBar->setTabText(i, title);
                break;
            }
        }
    });
    connect(editor, &MarkdownPage::filePathChanged, this, [this, routeKey](const QString &path) {
        for (int i = 0; i < m_stack->count(); ++i) {
            QWidget *w = m_stack->widget(i);
            if (w->property("routeKey").toString() == routeKey) {
                w->setProperty("filePath", QFileInfo(path).absoluteFilePath());
                break;
            }
        }
    });
    connect(editor, &MarkdownPage::closeRequested, this, [this, routeKey] {
        m_tabBar->setCurrentTab(routeKey);
        onCloseTabRequested(m_tabBar->currentIndex());
    });
}

void MainWindow::connectEditorSignals(TextEditorPage *editor, const QString &routeKey)
{
    // 编辑器标题变化（另存为、修改状态）→ 更新标签文本
    connect(editor, &TextEditorPage::tabTitleChanged, this, [this, routeKey](const QString &title) {
        for (int i = 0; i < m_tabBar->count(); ++i) {
            if (m_tabBar->tabItem(i) && m_tabBar->tabItem(i)->routeKey() == routeKey) {
                m_tabBar->setTabText(i, title);
                break;
            }
        }
    });
    // 另存为成功 → 同步页面的 filePath 属性（供“同文件不重复开”判断）
    connect(editor, &TextEditorPage::filePathChanged, this, [this, routeKey](const QString &path) {
        for (int i = 0; i < m_stack->count(); ++i) {
            QWidget *w = m_stack->widget(i);
            if (w->property("routeKey").toString() == routeKey) {
                w->setProperty("filePath", QFileInfo(path).absoluteFilePath());
                break;
            }
        }
    });
    // 菜单“退出”= 关闭本标签
    connect(editor, &TextEditorPage::closeRequested, this, [this, routeKey] {
        m_tabBar->setCurrentTab(routeKey);
        onCloseTabRequested(m_tabBar->currentIndex());
    });
}

void MainWindow::debugClickRecent(int index)
{
    m_tabBar->setCurrentTab(kHomeRouteKey);
    m_homePage->debugClickRecent(index);
}

void MainWindow::debugShowDialog(const QString &name)
{
    if (name == QStringLiteral("settings")) {
        auto *dlg = new SettingsDialog(this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();   // 非阻塞，便于调试截图
        return;
    }

    // find/replace/goto 需要一个文本编辑页（没有就先开一个）
    TextEditorPage *editor = nullptr;
    for (int i = 0; i < m_stack->count(); ++i) {
        if ((editor = qobject_cast<TextEditorPage *>(m_stack->widget(i))))
            break;
    }
    if (!editor) {
        addDocumentTab(HomePage::DocType::Document);
        editor = qobject_cast<TextEditorPage *>(m_stack->currentWidget());
    }
    if (!editor)
        return;

    if (name == QStringLiteral("find"))
        editor->showFindWidget(FindWidget::Mode::Find);
    else if (name == QStringLiteral("replace"))
        editor->showFindWidget(FindWidget::Mode::Replace);
    else if (name == QStringLiteral("goto")) {
        auto *dlg = new GoToDialog(editor);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    }
}

void MainWindow::debugMarkdownMode(const QString &mode)
{
    for (int i = 0; i < m_stack->count(); ++i) {
        if (auto *md = qobject_cast<MarkdownPage *>(m_stack->widget(i))) {
            if (mode == QStringLiteral("source"))
                md->setMode(MarkdownPage::Mode::Source);
            else if (mode == QStringLiteral("split"))
                md->setMode(MarkdownPage::Mode::Split);
            else if (mode == QStringLiteral("read"))
                md->setMode(MarkdownPage::Mode::Read);
            else
                md->setMode(MarkdownPage::Mode::Visual);
            return;
        }
    }
}

void MainWindow::debugMarkdownCommand(const QString &name)
{
    for (int i = 0; i < m_stack->count(); ++i) {
        if (auto *md = qobject_cast<MarkdownPage *>(m_stack->widget(i))) {
            md->debugApplyCommand(name);
            return;
        }
    }
    // 没有 Markdown 页（如刚启动只有首页）：自动新建一页再执行（回归自足）
    addDocumentTab(HomePage::DocType::Markdown);
    if (auto *md = qobject_cast<MarkdownPage *>(m_stack->currentWidget()))
        md->debugApplyCommand(name);
}

void MainWindow::onCloseTabRequested(int index)
{
    TabItem *item = m_tabBar->tabItem(index);
    if (!item || item->routeKey() == kHomeRouteKey)
        return;   // 首页标签不可关闭

    // 找到对应页面；文本编辑器有未保存改动时先确认
    const QString routeKey = item->routeKey();
    QWidget *page = nullptr;
    for (int i = 0; i < m_stack->count(); ++i) {
        QWidget *w = m_stack->widget(i);
        if (w->property("routeKey").toString() == routeKey) {
            page = w;
            break;
        }
    }
    if (!page)
        return;

    // 未保存改动：文本编辑页与 Markdown 页先确认
    bool needConfirm = false;
    std::function<bool()> saveFn;
    if (auto *editor = qobject_cast<TextEditorPage *>(page)) {
        needConfirm = editor->isModified();
        saveFn = [editor] { return editor->saveOrAsk(); };
    } else if (auto *pdf = qobject_cast<PdfPage *>(page)) {
        needConfirm = pdf->isModified();
        saveFn = [pdf] { return pdf->saveOrAsk(); };
    } else if (auto *md = qobject_cast<MarkdownPage *>(page)) {
        needConfirm = md->isModified();
        saveFn = [md] { return md->saveOrAsk(); };
    }

    if (needConfirm) {
        // Fluent 消息框：保存（主按钮）/ 不保存 / 取消
        FluentMessageBox box(this, tr("FluentOffice"),
                             tr("是否将更改保存到“%1”？").arg(item->text()),
                             tr("保存"), tr("取消"));
        bool discarded = false;
        QPushButton *discardBtn = box.addButton(tr("不保存"), false);
        connect(discardBtn, &QPushButton::clicked, &box, [&] {
            discarded = true;
            box.accept();
        });
        const int ret = box.exec();
        if (!discarded && ret != QDialog::Accepted)
            return;   // 取消或关闭，不关闭标签
        if (!discarded && !saveFn())
            return;   // 保存被取消（另存为未完成），不关闭
    }

    m_stack->removeWidget(page);
    page->deleteLater();
    m_tabBar->removeTab(index);
}
