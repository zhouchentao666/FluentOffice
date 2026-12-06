#include "markdown_page.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QListWidget>
#include <QMenuBar>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSplitter>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QTextLayout>
#include <QTextList>
#include <QTextStream>
#include <QTextTable>
#include <QTimer>
#include <QVBoxLayout>

#include "../app/theme.h"
#include "../app/recent_files.h"
#include "../components/code_editor.h"
#include "../components/find_widget.h"
#include "../components/fluent_menu.h"
#include "../components/search_line_edit.h"

// ============================ MarkdownHighlighter ============================

namespace {

/// 各语法元素配色（随主题）
struct MdPalette {
    QColor heading;
    QColor bold;
    QColor italic;
    QColor strike;
    QColor codeBg;
    QColor codeText;
    QColor quote;
    QColor marker;
    QColor link;
    QColor hr;

    static MdPalette make(bool dark, const QColor &primary)
    {
        MdPalette p;
        p.heading = primary;
        p.bold = dark ? QColor(255, 255, 255, 235) : QColor(26, 26, 26, 235);
        p.italic = p.bold;
        p.strike = dark ? QColor(255, 255, 255, 130) : QColor(0, 0, 0, 130);
        p.codeBg = dark ? QColor(255, 255, 255, 18) : QColor(0, 0, 0, 14);
        p.codeText = dark ? QColor(0x9c, 0xd1, 0xd9) : QColor(0x0b, 0x5e, 0x66);
        p.quote = dark ? QColor(255, 255, 255, 130) : QColor(0, 0, 0, 120);
        p.marker = primary;
        p.link = primary;
        p.hr = dark ? QColor(255, 255, 255, 60) : QColor(0, 0, 0, 60);
        return p;
    }
};

/// 可视模式行内代码 / 代码块背景（随主题）
QColor codeBlockBackground(bool dark)
{
    return dark ? QColor(255, 255, 255, 26) : QColor(0, 0, 0, 12);
}

} // namespace

MarkdownHighlighter::MarkdownHighlighter(QTextDocument *doc)
    : QSyntaxHighlighter(doc)
{
    // highlightBlock 会在主题变化后经 rehighlight 重新取色（format 由 make 动态生成）
    connect(Theme::instance(), &Theme::themeChanged, this, [this] {
        rehighlight();
    });
}

void MarkdownHighlighter::highlightBlock(const QString &text)
{
    const bool dark = Theme::instance()->isDark();
    const QColor primary = Theme::instance()->themeColor();
    const MdPalette pal = MdPalette::make(dark, primary);
    const QFont mono = QFont(QStringLiteral("Consolas"), 10);

    // ---- 围栏代码块（多行状态机：0=普通 1=代码内）----
    const int prev = previousBlockState();
    bool inCode = prev == 1;
    const QString trimmed = text.trimmed();
    const bool fence = trimmed.startsWith(QStringLiteral("```"))
                       || trimmed.startsWith(QStringLiteral("~~~"));
    if (fence)
        inCode = !inCode;   // 开/闭围栏行本身也按代码块着色
    setCurrentBlockState(inCode ? 1 : 0);
    if (inCode || fence) {
        QTextCharFormat f;
        f.setFont(mono);
        f.setForeground(pal.codeText);
        f.setBackground(pal.codeBg);
        setFormat(0, text.length(), f);
        if (fence)   // 围栏行仅此处理
            return;
    }

    // ---- 标题 # ~ ###### ----
    static const QRegularExpression headingRe(QStringLiteral("^#{1,6}(?=\\s)"));
    if (auto m = headingRe.match(text); m.hasMatch()) {
        QTextCharFormat f;
        f.setFontWeight(QFont::Bold);
        f.setForeground(pal.heading);
        // 级别越高字越大（H1 15pt ... H6 11.5pt）
        const int level = m.capturedLength();
        f.setFontPointSize(15.5 - level);
        setFormat(0, text.length(), f);
        return;   // 标题行不再叠加行内规则
    }

    // ---- 行内规则 ----
    struct InlineRule {
        QRegularExpression re;
        std::function<QTextCharFormat(const MdPalette &)> make;
        int capture = 0;   // 着色的捕获组（0=整个匹配）
    };
    const QList<InlineRule> rules = {
        { QRegularExpression(QStringLiteral("(`+)([^`]+)(`+)")),
          [mono](const MdPalette &p) { QTextCharFormat f; f.setFont(mono); f.setForeground(p.codeText); f.setBackground(p.codeBg); return f; }, 2 },
        { QRegularExpression(QStringLiteral("\\*\\*[^*\\s][^*]*\\*\\*|__[^_\\s][^_]*__")),
          [](const MdPalette &p) { QTextCharFormat f; f.setFontWeight(QFont::Bold); f.setForeground(p.bold); return f; }, 0 },
        { QRegularExpression(QStringLiteral("(?<![\\w*])\\*[^\\s*][^*]*\\*(?![\\w*])|(?<![\\w_])_[^\\s_][^_]*_(?![\\w_])")),
          [](const MdPalette &p) { QTextCharFormat f; f.setFontItalic(true); f.setForeground(p.italic); return f; }, 0 },
        { QRegularExpression(QStringLiteral("~~[^~]+~~")),
          [](const MdPalette &p) { QTextCharFormat f; f.setFontStrikeOut(true); f.setForeground(p.strike); return f; }, 0 },
        { QRegularExpression(QStringLiteral("!\\[[^\\]]*\\]\\([^)]*\\)|\\[[^\\]]*\\]\\([^)]*\\)")),
          [](const MdPalette &p) { QTextCharFormat f; f.setForeground(p.link); f.setFontUnderline(true); return f; }, 0 },
        { QRegularExpression(QStringLiteral("^\\s*(?:[-*+]|\\d+\\.)\\s(?:\\[[ xX]\\]\\s)?")),
          [](const MdPalette &p) { QTextCharFormat f; f.setForeground(p.marker); f.setFontWeight(QFont::Bold); return f; }, 0 },
        { QRegularExpression(QStringLiteral("^\\s*>\\s?.*")),
          [](const MdPalette &p) { QTextCharFormat f; f.setFontItalic(true); f.setForeground(p.quote); return f; }, 0 },
        { QRegularExpression(QStringLiteral("^(?:---+|===+|\\*\\*\\*+|___+)\\s*$")),
          [](const MdPalette &p) { QTextCharFormat f; f.setForeground(p.hr); return f; }, 0 },
    };

    for (const InlineRule &rule : rules) {
        auto it = rule.re.globalMatch(text);
        while (it.hasNext()) {
            const auto m = it.next();
            const int idx = m.capturedStart(rule.capture);
            const int len = m.capturedLength(rule.capture);
            if (len > 0)
                setFormat(idx, len, rule.make(pal));
        }
    }
}

// ============================ LinkDialog ============================

LinkDialog::LinkDialog(const QString &initial, QWidget *parent)
    : FluentDialog(parent)
{
    setCardWidth(420);
    setTitle(tr("插入链接"));

    m_urlEdit = new LineEdit(this);
    m_urlEdit->setText(initial);
    m_urlEdit->setMinimumWidth(220);
    m_urlEdit->setPlaceholderText(QStringLiteral("https://example.com"));

    auto *form = new QFormLayout;
    form->setSpacing(12);
    form->addRow(tr("链接地址(&U)："), m_urlEdit);
    contentLayout()->addLayout(form);

    auto *okBtn = addButton(tr("确定(&O)"), true);
    auto *cancelBtn = addButton(tr("取消"), false);
    connect(okBtn, &QPushButton::clicked, this, &FluentDialog::accept);
    connect(cancelBtn, &QPushButton::clicked, this, &FluentDialog::reject);
    connect(m_urlEdit, &QLineEdit::returnPressed, this, &FluentDialog::accept);
    m_urlEdit->setFocus();
}

QString LinkDialog::url() const
{
    return m_urlEdit->text().trimmed();
}

// ============================ VisualEditor ============================

/**
 * 可视编辑器（Muya/Typedown 式所见即所得）：
 * 标题 # 标记是真实可编辑文本（进入标题块时由 MarkdownPage 注入，离开时结算），
 * 引用块常驻一条左缘竖条（同 Muya blockquote 的左边框）。
 * （全局作用域：与 markdown_page.h 的前向声明对应）
 */
class VisualEditor : public QTextEdit
{
public:
    explicit VisualEditor(QWidget *parent = nullptr)
        : QTextEdit(parent)
    {
        setCursorWidth(2);
    }

protected:
    void paintEvent(QPaintEvent *e) override
    {
        QTextEdit::paintEvent(e);

        QPainter p(viewport());
        p.setRenderHint(QPainter::Antialiasing);
        const bool dark = Theme::instance()->isDark();
        const QColor barColor = dark ? QColor(255, 255, 255, 45) : QColor(0, 0, 0, 40);

        // ---- 所有引用块的左缘竖条（首行高度）----
        for (QTextBlock it = document()->firstBlock(); it.isValid(); it = it.next()) {
            const int quote = it.blockFormat().intProperty(QTextFormat::BlockQuoteLevel);
            if (quote <= 0)
                continue;
            QTextCursor c(it);
            const QRect r = cursorRect(c);
            if (r.top() > height() || r.bottom() < 0)
                continue;
            p.fillRect(r.left() - quote * 40 + 6, r.top() + 2, 3, r.height() - 4, barColor);
        }
    }
};

// ============================ MarkdownPage ============================

MarkdownPage::MarkdownPage(const QString &filePath, QWidget *parent)
    : QWidget(parent), m_filePath(filePath)
{
    buildUi();
    buildMenus();
    buildStatusBar();
    refreshTheme();

    // 可视文档变化（用户输入）→ 修改标记 + 字数 + 大纲防抖重建 + 标题级别即时生效
    connect(m_visual->document(), &QTextDocument::contentsChanged, this, [this] {
        if (m_markerDancing || m_updating)
            return;   // 标记注入/结算、导入导出的程序性变更不算编辑
        markDirty();
        updateStatusCount();
        scheduleOutlineRebuild();
        // 活动标题块：解析行首 # 序列 → 级别即时生效（Muya 输入规则：
        // 增删 # 变级别，删光退化为正文，在正文块首键入 "# " 直接成标题）
        if (m_markerBlock >= 0 && m_visual->textCursor().blockNumber() == m_markerBlock) {
            restyleActiveHeading();
        } else if (m_markerBlock < 0) {
            const QTextBlock cur = m_visual->textCursor().block();
            static const QRegularExpression re(QStringLiteral("^(#{1,6}) "));
            if (auto m = re.match(cur.text());
                m.hasMatch() && m_visual->textCursor().positionInBlock() <= m.captured(1).length() + 1
                && cur.blockFormat().headingLevel() <= 0) {
                applyHeadingStyle(cur, m.captured(1).length());
                insertHeadingMarkerText(cur, m.captured(1).length());
            }
        }
        if (m_mode == Mode::Split)
            m_splitSrcTimer->start();
    });
    // 源码变化 → 同上（双栏时反向同步到可视）
    connect(m_source, &QPlainTextEdit::textChanged, this, [this] {
        if (m_updating)
            return;
        markDirty();
        updateStatusCount();
        scheduleOutlineRebuild();
        if (m_mode == Mode::Split)
            m_splitVisTimer->start();
    });

    // 光标 → 状态栏 + 格式菜单勾选态 + 光标处 Markdown 标记
    connect(m_visual, &QTextEdit::cursorPositionChanged, this, [this] {
        syncActiveMarker();
        updateStatusCaret();
        updateFormatActions();
    });
    connect(m_visual, &QTextEdit::selectionChanged, this, [this] {
        updateFormatActions();
    });
    connect(m_source, &QPlainTextEdit::cursorPositionChanged, this, [this] {
        updateStatusCaret();
    });

    // 大纲防抖重建
    m_outlineTimer = new QTimer(this);
    m_outlineTimer->setSingleShot(true);
    m_outlineTimer->setInterval(300);
    connect(m_outlineTimer, &QTimer::timeout, this, [this] { rebuildOutline(); });

    // 双栏同步防抖（300ms）
    m_splitSrcTimer = new QTimer(this);
    m_splitSrcTimer->setSingleShot(true);
    m_splitSrcTimer->setInterval(300);
    connect(m_splitSrcTimer, &QTimer::timeout, this, &MarkdownPage::splitVisualToSource);
    m_splitVisTimer = new QTimer(this);
    m_splitVisTimer->setSingleShot(true);
    m_splitVisTimer->setInterval(300);
    connect(m_splitVisTimer, &QTimer::timeout, this, &MarkdownPage::splitSourceToVisual);

    if (!m_filePath.isEmpty())
        loadFile(m_filePath);

    connect(Theme::instance(), &Theme::themeChanged, this, &MarkdownPage::refreshTheme);

    // 初始即为 Visual 模式（m_mode 初值）：应用可见性并刷新勾选态/状态栏/大纲
    applyMode();
    updateModeActions();
    updateStatusCaret();
    updateStatusCount();
    updateFormatActions();
    syncActiveMarker();   // 载入后光标若在标题块，注入可编辑 # 标记
    rebuildOutline();
    emit tabTitleChanged(displayTitle());
}

void MarkdownPage::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_menuBar = new QMenuBar(this);
    root->addWidget(m_menuBar);

    // 大纲 + 编辑器栈
    auto *body = new QHBoxLayout;
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);

    m_outlinePanel = new QWidget(this);
    m_outlinePanel->setFixedWidth(190);
    auto *ov = new QVBoxLayout(m_outlinePanel);
    ov->setContentsMargins(0, 0, 0, 0);
    ov->setSpacing(0);
    auto *outlineTitle = new QLabel(tr("大纲"), m_outlinePanel);
    outlineTitle->setObjectName(QStringLiteral("outlineTitle"));
    outlineTitle->setAlignment(Qt::AlignCenter);
    ov->addWidget(outlineTitle);
    m_outline = new QListWidget(m_outlinePanel);
    m_outline->setFrameShape(QFrame::NoFrame);
    m_outline->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ov->addWidget(m_outline, 1);
    connect(m_outline, &QListWidget::itemClicked, this, &MarkdownPage::jumpToOutline);
    body->addWidget(m_outlinePanel);

    // 分屏容器：可视 + 源码（四种模式靠可见性组合：可视/双栏/源码/阅读）
    m_splitter = new QSplitter(Qt::Horizontal, this);
    m_splitter->setChildrenCollapsible(false);
    body->addWidget(m_splitter, 1);

    // 可视编辑器（所见即所得）：直接编辑渲染后的文档
    m_visual = new VisualEditor(this);
    m_visual->setFrameShape(QFrame::NoFrame);
    m_visual->setObjectName(QStringLiteral("visualEditor"));
    m_visual->document()->setDefaultFont(QFont(QStringLiteral("Microsoft YaHei UI"), 11));
    m_visual->document()->setDocumentMargin(16);
    m_splitter->addWidget(m_visual);

    // 源码编辑器：CodeEditor + 语法高亮
    m_source = new CodeEditor(this);
    m_source->setFrameShape(QFrame::NoFrame);
    m_source->setFont(QFont(QStringLiteral("Consolas"), 11));
    m_source->setTabStopDistance(4 * QFontMetricsF(m_source->font()).horizontalAdvance(u' '));
    m_highlighter = new MarkdownHighlighter(m_source->document());
    m_splitter->addWidget(m_source);

    root->addLayout(body, 1);

    m_statusBar = new QWidget(this);
    m_statusBar->setFixedHeight(26);
    root->addWidget(m_statusBar);

    // 查找/替换浮层（初始目标 = 可视编辑器，可切换）
    m_find = new FindWidget(m_visual, this);

    // 快捷键随主题刷新高亮器（构造于 refreshTheme 之前也可）
}

void MarkdownPage::buildStatusBar()
{
    m_modeLabel = new QLabel(tr("可视编辑"), m_statusBar);
    m_posLabel = new QLabel(tr("Ln 1，Col 1"), m_statusBar);
    m_countLabel = new QLabel(tr("0 个字符"), m_statusBar);

    auto *layout = new QHBoxLayout(m_statusBar);
    layout->setContentsMargins(12, 0, 12, 0);
    layout->addWidget(m_modeLabel);
    layout->addSpacing(10);
    layout->addWidget(m_posLabel);
    layout->addWidget(m_countLabel);
    layout->addStretch(1);
}

QMenu *MarkdownPage::makeMenu(const QString &title)
{
    // Fluent 圆角菜单（手绘面板 + 条目高亮 + 软阴影，亮暗主题自适应）
    return new FluentMenu(title, this);
}

/// 页内快捷键 action：加到两个编辑器上（WidgetWithChildrenShortcut），
/// 只在编辑区聚焦时生效，避免与查找浮层输入框等子控件冲突。
QAction *MarkdownPage::addEditorAction(QMenu *menu, const QString &text, const QKeySequence &shortcut)
{
    QAction *act = menu->addAction(text);
    if (!shortcut.isEmpty()) {
        act->setShortcut(shortcut);
        act->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        m_visual->addAction(act);
        m_source->addAction(act);
    }
    return act;
}

void MarkdownPage::buildMenus()
{
    // ---------------- 文件(F) ----------------
    QMenu *fileMenu = makeMenu(tr("文件(&F)"));
    connect(addEditorAction(fileMenu, tr("新建(&N)"), QKeySequence::New), &QAction::triggered,
            this, [this] {
        m_updating = true;
        m_visual->document()->clear();
        m_source->clear();
        m_updating = false;
        m_filePath.clear();
        m_dirty = false;
        emit filePathChanged(m_filePath);
        emit tabTitleChanged(displayTitle());
        rebuildOutline();
    });
    connect(addEditorAction(fileMenu, tr("打开(&O)..."), QKeySequence::Open), &QAction::triggered,
            this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("打开"), QString(),
            tr("Markdown (*.md *.markdown *.mdown *.mkd);;所有文件 (*)"));
        if (!path.isEmpty())
            loadFile(path);
    });
    connect(addEditorAction(fileMenu, tr("保存(&S)"), QKeySequence::Save), &QAction::triggered,
            this, [this] { saveOrAsk(); });
    connect(addEditorAction(fileMenu, tr("另存为(&A)..."), QKeySequence::SaveAs), &QAction::triggered,
            this, [this] { writeFile(QString()); });
    fileMenu->addSeparator();
    connect(addEditorAction(fileMenu, tr("关闭标签(&C)"), QKeySequence(QStringLiteral("Ctrl+W"))),
            &QAction::triggered, this, &MarkdownPage::closeRequested);
    m_menuBar->addMenu(fileMenu);

    // ---------------- 编辑(E) ----------------
    QMenu *editMenu = makeMenu(tr("编辑(&E)"));
    connect(addEditorAction(editMenu, tr("撤销(&U)"), QKeySequence::Undo), &QAction::triggered,
            this, [this] { m_mode == Mode::Source ? m_source->undo() : m_visual->undo(); });
    connect(addEditorAction(editMenu, tr("重做(&R)"), QKeySequence::Redo), &QAction::triggered,
            this, [this] { m_mode == Mode::Source ? m_source->redo() : m_visual->redo(); });
    editMenu->addSeparator();
    connect(addEditorAction(editMenu, tr("剪切(&T)"), QKeySequence::Cut), &QAction::triggered,
            this, [this] { m_mode == Mode::Source ? m_source->cut() : m_visual->cut(); });
    connect(addEditorAction(editMenu, tr("复制(&C)"), QKeySequence::Copy), &QAction::triggered,
            this, [this] { m_mode == Mode::Source ? m_source->copy() : m_visual->copy(); });
    connect(addEditorAction(editMenu, tr("粘贴(&P)"), QKeySequence::Paste), &QAction::triggered,
            this, [this] { m_mode == Mode::Source ? m_source->paste() : m_visual->paste(); });
    editMenu->addSeparator();
    connect(addEditorAction(editMenu, tr("查找(&F)..."), QKeySequence::Find), &QAction::triggered,
            this, [this] {
        updateFindTarget();
        m_find->open(FindWidget::Mode::Find);
    });
    connect(addEditorAction(editMenu, tr("替换(&R)..."), QKeySequence(QStringLiteral("Ctrl+H"))),
            &QAction::triggered, this, [this] {
        updateFindTarget();
        m_find->open(FindWidget::Mode::Replace);
    });
    editMenu->addSeparator();
    connect(addEditorAction(editMenu, tr("全选(&A)"), QKeySequence::SelectAll), &QAction::triggered,
            this, [this] { m_mode == Mode::Source ? m_source->selectAll() : m_visual->selectAll(); });
    m_menuBar->addMenu(editMenu);

    // ---------------- 段落(P) ----------------
    QMenu *paraMenu = makeMenu(tr("段落(&P)"));

    auto *headingMenu = new FluentMenu(tr("标题(&H)"), this);
    paraMenu->addMenu(headingMenu);
    QActionGroup *headingGroup = new QActionGroup(headingMenu);
    headingGroup->setExclusive(true);
    for (int level = 1; level <= 6; ++level) {
        QAction *act = addEditorAction(headingMenu,
                                    tr("标题 %1").arg(level), QKeySequence(QStringLiteral("Ctrl+%1").arg(level)));
        act->setCheckable(true);
        connect(act, &QAction::triggered, this, [this, level] { applyHeading(level); });
        m_headingActs.append(act);
        headingGroup->addAction(act);
    }
    headingMenu->addSeparator();
    m_actBody = addEditorAction(headingMenu, tr("正文"), QKeySequence(QStringLiteral("Ctrl+0")));
    m_actBody->setCheckable(true);
    connect(m_actBody, &QAction::triggered, this, [this] { applyHeading(0); });
    headingGroup->addAction(m_actBody);

    connect(addEditorAction(paraMenu, tr("升级标题"), QKeySequence(QStringLiteral("Ctrl+="))),
            &QAction::triggered, this, [this] { shiftHeading(-1); });
    connect(addEditorAction(paraMenu, tr("降级标题"), QKeySequence(QStringLiteral("Ctrl+-"))),
            &QAction::triggered, this, [this] { shiftHeading(1); });
    paraMenu->addSeparator();

    m_actBullet = addEditorAction(paraMenu, tr("无序列表"), QKeySequence(QStringLiteral("Ctrl+Shift+U")));
    m_actBullet->setCheckable(true);
    connect(m_actBullet, &QAction::triggered, this,
            [this] { toggleList(QTextListFormat::ListDisc, false); });
    m_actOrdered = addEditorAction(paraMenu, tr("有序列表"), QKeySequence(QStringLiteral("Ctrl+Shift+O")));
    m_actOrdered->setCheckable(true);
    connect(m_actOrdered, &QAction::triggered, this,
            [this] { toggleList(QTextListFormat::ListDecimal, false); });
    m_actTask = addEditorAction(paraMenu, tr("任务列表"), QKeySequence(QStringLiteral("Ctrl+Shift+T")));
    m_actTask->setCheckable(true);
    connect(m_actTask, &QAction::triggered, this,
            [this] { toggleList(QTextListFormat::ListDisc, true); });
    connect(addEditorAction(paraMenu, tr("切换任务勾选"), QKeySequence()), &QAction::triggered,
            this, &MarkdownPage::toggleTaskChecked);
    paraMenu->addSeparator();

    m_actQuote = addEditorAction(paraMenu, tr("引用"), QKeySequence(QStringLiteral("Ctrl+Shift+Q")));
    m_actQuote->setCheckable(true);
    connect(m_actQuote, &QAction::triggered, this, &MarkdownPage::toggleQuote);
    m_actCodeBlock = addEditorAction(paraMenu, tr("代码块"), QKeySequence(QStringLiteral("Ctrl+Shift+C")));
    m_actCodeBlock->setCheckable(true);
    connect(m_actCodeBlock, &QAction::triggered, this, &MarkdownPage::toggleCodeBlock);
    connect(addEditorAction(paraMenu, tr("表格(&T)..."), QKeySequence(QStringLiteral("Ctrl+T"))),
            &QAction::triggered, this, &MarkdownPage::insertTable);
    connect(addEditorAction(paraMenu, tr("分割线(&L)"), QKeySequence(QStringLiteral("Ctrl+R"))),
            &QAction::triggered, this, &MarkdownPage::insertRuler);
    m_menuBar->addMenu(paraMenu);

    // ---------------- 格式(M) ----------------
    QMenu *formatMenu = makeMenu(tr("格式(&M)"));
    m_actBold = addEditorAction(formatMenu, tr("加粗(&B)"), QKeySequence::Bold);
    m_actBold->setCheckable(true);
    connect(m_actBold, &QAction::triggered, this, [this] { toggleInlineFormat(QTextFormat::FontWeight); });
    m_actItalic = addEditorAction(formatMenu, tr("斜体(&I)"), QKeySequence::Italic);
    m_actItalic->setCheckable(true);
    connect(m_actItalic, &QAction::triggered, this, [this] { toggleInlineFormat(QTextFormat::FontItalic); });
    m_actStrike = addEditorAction(formatMenu, tr("删除线(&S)"), QKeySequence(QStringLiteral("Ctrl+Shift+D")));
    m_actStrike->setCheckable(true);
    connect(m_actStrike, &QAction::triggered, this, [this] { toggleInlineFormat(QTextFormat::FontStrikeOut); });
    m_actInlineCode = addEditorAction(formatMenu, tr("行内代码(&C)"), QKeySequence(QStringLiteral("Ctrl+`")));
    m_actInlineCode->setCheckable(true);
    connect(m_actInlineCode, &QAction::triggered, this, [this] { toggleInlineFormat(QTextFormat::FontFixedPitch); });
    formatMenu->addSeparator();
    connect(addEditorAction(formatMenu, tr("链接(&K)..."), QKeySequence(QStringLiteral("Ctrl+K"))),
            &QAction::triggered, this, &MarkdownPage::insertLink);
    connect(addEditorAction(formatMenu, tr("图片(&I)..."), QKeySequence(QStringLiteral("Ctrl+Shift+I"))),
            &QAction::triggered, this, &MarkdownPage::insertImage);
    formatMenu->addSeparator();
    connect(addEditorAction(formatMenu, tr("清除格式(&L)"), QKeySequence(QStringLiteral("Ctrl+\\"))),
            &QAction::triggered, this, &MarkdownPage::clearInlineFormat);
    m_menuBar->addMenu(formatMenu);

    // ---------------- 查看(V) ----------------
    QMenu *viewMenu = makeMenu(tr("查看(&V)"));
    QActionGroup *modeGroup = new QActionGroup(viewMenu);
    modeGroup->setExclusive(true);
    m_actVisual = addEditorAction(viewMenu, tr("可视编辑"), QKeySequence(QStringLiteral("F8")));
    m_actVisual->setCheckable(true);
    connect(m_actVisual, &QAction::triggered, this, [this] { setMode(Mode::Visual); });
    m_actSplit = addEditorAction(viewMenu, tr("双栏分屏"), QKeySequence(QStringLiteral("F9")));
    m_actSplit->setCheckable(true);
    connect(m_actSplit, &QAction::triggered, this, [this] { setMode(Mode::Split); });
    m_actSource = addEditorAction(viewMenu, tr("源码模式"), QKeySequence(QStringLiteral("F10")));
    m_actSource->setCheckable(true);
    connect(m_actSource, &QAction::triggered, this, [this] { setMode(Mode::Source); });
    m_actRead = addEditorAction(viewMenu, tr("阅读模式"), QKeySequence(QStringLiteral("F11")));
    m_actRead->setCheckable(true);
    connect(m_actRead, &QAction::triggered, this, [this] { setMode(Mode::Read); });
    for (QAction *act : {m_actVisual, m_actSplit, m_actSource, m_actRead})
        modeGroup->addAction(act);
    viewMenu->addSeparator();
    QAction *outlineAct = addEditorAction(viewMenu, tr("大纲侧栏"), QKeySequence(QStringLiteral("Ctrl+Shift+O")));
    outlineAct->setCheckable(true);
    outlineAct->setChecked(true);
    connect(outlineAct, &QAction::toggled, this, [this](bool on) {
        m_outlinePanel->setVisible(on && m_mode != Mode::Read);
    });
    QAction *statusAct = addEditorAction(viewMenu, tr("状态栏"), QKeySequence());
    statusAct->setCheckable(true);
    statusAct->setChecked(true);
    connect(statusAct, &QAction::toggled, m_statusBar, &QWidget::setVisible);
    m_menuBar->addMenu(viewMenu);

    // ---------------- 帮助(H) ----------------
    QMenu *helpMenu = makeMenu(tr("帮助(&H)"));
    connect(addEditorAction(helpMenu, tr("Markdown 语法速查(&G)"), QKeySequence::HelpContents),
            &QAction::triggered, this, [this] {
        FluentMessageBox::information(this, tr("Markdown 语法速查"),
                                      tr("# 一级标题        ## 二级标题\n"
                                         "**加粗**  *斜体*  ~~删除线~~  `行内代码`\n"
                                         "- 无序列表   1. 有序列表   - [ ] 任务\n"
                                         "> 引用      --- 分割线\n"
                                         "[链接](https://…)  ![图片](图片路径)\n"
                                         "| 表格 | 示例 |\n| --- | --- |\n| A | B |\n"
                                         "\n可视编辑中，光标进入标题块时，行首浮现灰色 # 标记，"
                                         "可直接编辑（增删 # 即时改变标题级别）。\n"
                                         "快捷键：Ctrl+B/I 加粗斜体，Ctrl+1~6 标题，"
                                         "F8 可视 / F9 双栏 / F10 源码 / F11 阅读"),
                                      tr("确定"), QString());
    });
    m_menuBar->addMenu(helpMenu);
}

// ---------------- 调试 / 回归 ----------------

void MarkdownPage::popupDebugMenu(const QString &menuTitle)
{
    QMenu *found = nullptr;
    for (QAction *a : m_menuBar->actions()) {
        if (a->menu() && a->menu()->title().contains(menuTitle))
            found = a->menu();
    }
    if (!found)
        return;
    const QPoint pos = m_menuBar->mapToGlobal(QPoint(8, m_menuBar->height()));
    found->popup(pos);
    QTimer::singleShot(500, this, [found] {
        QKeyEvent down(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier);
        QApplication::sendEvent(found, &down);
        QKeyEvent ret(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
        QApplication::sendEvent(found, &ret);   // 激活条目 → 菜单关闭
    });
    // 1800ms：留足截图余量，避免截图落在条目激活后菜单已关闭的间隙
    QTimer::singleShot(1800, this, [this, pos, found] { found->popup(pos); });
}

void MarkdownPage::debugApplyCommand(const QString &name)
{
    if (name == QStringLiteral("bold"))
        toggleInlineFormat(QTextFormat::FontWeight);
    else if (name == QStringLiteral("heading"))
        applyHeading(2);
    else if (name == QStringLiteral("list"))
        toggleList(QTextListFormat::ListDisc, false);
    else if (name == QStringLiteral("quote"))
        toggleQuote();
    else if (name == QStringLiteral("code"))
        toggleCodeBlock();
    else if (name == QStringLiteral("ruler"))
        insertRuler();
    else if (name == QStringLiteral("table"))
        insertTable();
    else if (name == QStringLiteral("roundtrip")) {
        setMode(Mode::Source);
        setMode(Mode::Visual);
    } else if (name == QStringLiteral("goh2")) {
        // 把光标移进第一个标题块（截图验证光标处 # 标记）
        for (QTextBlock b = m_visual->document()->firstBlock(); b.isValid(); b = b.next()) {
            if (b.blockFormat().headingLevel() > 0) {
                QTextCursor c(b);
                c.movePosition(QTextCursor::EndOfBlock);
                m_visual->setTextCursor(c);
                break;
            }
        }
    } else if (name == QStringLiteral("typeh2")) {
        // 模拟在活动标题块的标记后键入 "#"：级别应即时升为 2（restyle 路径）
        for (QTextBlock b = m_visual->document()->firstBlock(); b.isValid(); b = b.next()) {
            if (b.blockFormat().headingLevel() > 0) {
                QTextCursor c(b);
                c.movePosition(QTextCursor::EndOfBlock);
                m_visual->setTextCursor(c);
                QTextCursor t = m_visual->textCursor();
                t.setPosition(b.position() + 1);   // "# " 的空格前
                t.insertText(QStringLiteral("#"));
                break;
            }
        }
    } else if (name == QStringLiteral("popupmenu")) {
        // 复现“点击菜单条目后第二次打开出现黑边框”：
        // popup → 真实激活条目（Down+Return 走 activateAction 路径，动作真实执行）→ 再 popup
        popupDebugMenu(QStringLiteral("查看"));
    } else if (name == QStringLiteral("popupmenu-edit")) {
        // 弹出“编辑”菜单（验证助记符 & 剥离、快捷键灰字、分隔线渲染）
        popupDebugMenu(QStringLiteral("编辑"));
    } else if (name == QStringLiteral("popupmenu-format")) {
        // 弹出“格式”菜单且保持打开、不注入键盘事件（用于悬停渲染回归）
        for (QAction *a : m_menuBar->actions()) {
            if (a->menu() && a->menu()->title().contains(QStringLiteral("格式")))
                a->menu()->popup(m_menuBar->mapToGlobal(QPoint(8, m_menuBar->height())));
        }
    } else if (name == QStringLiteral("typep2h")) {
        // 模拟在正文块首键入 "# "：应即时成为标题（Muya 输入规则）
        for (QTextBlock b = m_visual->document()->firstBlock(); b.isValid(); b = b.next()) {
            if (b.blockFormat().headingLevel() <= 0 && !b.textList()
                && b.blockFormat().intProperty(QTextFormat::BlockQuoteLevel) <= 0
                && !b.text().trimmed().isEmpty()) {
                QTextCursor c(b);
                c.movePosition(QTextCursor::EndOfBlock);
                m_visual->setTextCursor(c);
                QTextCursor t = m_visual->textCursor();
                t.setPosition(b.position());
                t.insertText(QStringLiteral("# "));
                break;
            }
        }
    }
}

// ---------------- 状态栏 / 大纲 ----------------

void MarkdownPage::updateStatusCaret()
{
    // 双栏模式：跟随最后移动光标的编辑器（用 sender() 判断）；其余按模式
    const bool fromSource = m_mode == Mode::Source
                            || (m_mode == Mode::Split && sender() == m_source);
    QTextCursor c = fromSource ? m_source->textCursor() : m_visual->textCursor();
    m_posLabel->setText(tr("Ln %1，Col %2").arg(c.blockNumber() + 1).arg(c.columnNumber() + 1));
}

void MarkdownPage::updateStatusCount()
{
    const bool fromSource = m_mode == Mode::Source
                            || (m_mode == Mode::Split && sender() == m_source);
    const int count = fromSource
        ? m_source->document()->characterCount() - 1
        : m_visual->document()->characterCount() - 1;
    m_countLabel->setText(tr("%1 个字符").arg(qMax(0, count)));
}

void MarkdownPage::scheduleOutlineRebuild()
{
    m_outlineTimer->start();
}

void MarkdownPage::rebuildOutline()
{
    m_outline->blockSignals(true);
    m_outline->clear();
    if (m_mode == Mode::Source) {
        // 源码模式：按行解析 "# 标题"
        static const QRegularExpression re(QStringLiteral("^(#{1,6})\\s+(.*)$"));
        const QStringList lines = m_source->toPlainText().split(QLatin1Char('\n'));
        for (int i = 0; i < lines.size(); ++i) {
            auto m = re.match(lines.at(i));
            if (!m.hasMatch())
                continue;
            const int level = m.captured(1).length();
            auto *item = new QListWidgetItem(QString(QChar(0x3000)).repeated(level - 1) + m.captured(2));
            item->setToolTip(m.captured(2));
            item->setData(Qt::UserRole, i);   // 行号
            m_outline->addItem(item);
        }
    } else {
        // 可视/阅读：直接读渲染文档的标题块
        for (QTextBlock b = m_visual->document()->firstBlock(); b.isValid(); b = b.next()) {
            const int level = b.blockFormat().headingLevel();
            if (level <= 0 || b.text().trimmed().isEmpty())
                continue;
            // 活动块含注入的 "#{n} " 标记文本，展示时剥离
            QString label = b.text();
            if (b.blockNumber() == m_markerBlock)
                label.remove(QRegularExpression(QStringLiteral("^#{1,6} ")));
            auto *item = new QListWidgetItem(QString(QChar(0x3000)).repeated(level - 1) + label);
            item->setToolTip(label);
            item->setData(Qt::UserRole, b.blockNumber());
            m_outline->addItem(item);
        }
    }
    m_outline->blockSignals(false);
}

void MarkdownPage::jumpToOutline(QListWidgetItem *item)
{
    if (!item)
        return;
    if (m_mode == Mode::Source) {
        const int line = item->data(Qt::UserRole).toInt();
        const QTextBlock block = m_source->document()->findBlockByNumber(line);
        if (block.isValid()) {
            QTextCursor c(block);
            m_source->setTextCursor(c);
            m_source->centerCursor();
            m_source->setFocus();
        }
    } else {
        const int blockNumber = item->data(Qt::UserRole).toInt();
        const QTextBlock block = m_visual->document()->findBlockByNumber(blockNumber);
        if (block.isValid()) {
            QTextCursor c(block);
            m_visual->setTextCursor(c);
            m_visual->ensureCursorVisible();
            m_visual->setFocus();
        }
    }
}

// ---------------- 可视编辑：行内格式 ----------------

QTextCursor MarkdownPage::visualCursor()
{
    return m_visual->textCursor();
}

/// 选区（无选区时为光标所在词）合并字符格式；同步当前输入格式
void MarkdownPage::mergeFormatOnWordOrSelection(const QTextCharFormat &fmt)
{
    QTextCursor c = visualCursor();
    if (!c.hasSelection())
        c.select(QTextCursor::WordUnderCursor);
    c.mergeCharFormat(fmt);
    m_visual->mergeCurrentCharFormat(fmt);
}

/// 清除选区（或光标所在词）字符格式中的指定属性（逐片段处理，不影响其他格式）
void MarkdownPage::clearFormatProperty(int key)
{
    QTextCursor c = visualCursor();
    if (!c.hasSelection())
        c.select(QTextCursor::WordUnderCursor);
    QTextDocument *doc = m_visual->document();
    const int selStart = c.selectionStart();
    const int selEnd = c.selectionEnd();

    QTextBlock b = doc->findBlock(selStart);
    while (b.isValid() && b.position() < selEnd) {
        const QList<QTextLayout::FormatRange> ranges = b.textFormats();
        for (const QTextLayout::FormatRange &r : ranges) {
            const int rs = b.position() + r.start;
            const int re = rs + r.length;
            const int s = qMax(rs, selStart);
            const int e = qMin(re, selEnd);
            if (e <= s)
                continue;
            QTextCharFormat cf = r.format;
            cf.clearProperty(key);
            QTextCursor tc(doc);
            tc.setPosition(s);
            tc.setPosition(e, QTextCursor::KeepAnchor);
            tc.setCharFormat(cf);
        }
        b = b.next();
    }
    m_visual->mergeCurrentCharFormat(QTextCharFormat());
}

/// 行内格式开关：可视模式操作字符格式；源码模式包裹对应 Markdown 语法
void MarkdownPage::toggleInlineFormat(int propertyKey)
{
    if (m_mode == Mode::Source) {
        switch (propertyKey) {
        case QTextFormat::FontWeight:
            wrapSelection(QStringLiteral("**"), QStringLiteral("**"));
            break;
        case QTextFormat::FontItalic:
            wrapSelection(QStringLiteral("*"), QStringLiteral("*"));
            break;
        case QTextFormat::FontStrikeOut:
            wrapSelection(QStringLiteral("~~"), QStringLiteral("~~"));
            break;
        case QTextFormat::FontFixedPitch:
            wrapSelection(QStringLiteral("`"), QStringLiteral("`"));
            break;
        default:
            break;
        }
        return;
    }

    // 判定当前是否已应用该格式
    const QTextCharFormat cur = visualCursor().charFormat();
    bool on = false;
    switch (propertyKey) {
    case QTextFormat::FontWeight:
        on = cur.hasProperty(QTextFormat::FontWeight) && cur.fontWeight() >= QFont::Bold;
        break;
    case QTextFormat::FontItalic:
        on = cur.fontItalic();
        break;
    case QTextFormat::FontStrikeOut:
        on = cur.fontStrikeOut();
        break;
    case QTextFormat::FontFixedPitch:
        on = cur.fontFixedPitch();
        break;
    default:
        break;
    }

    QTextCharFormat setFmt;
    if (on) {
        switch (propertyKey) {
        case QTextFormat::FontWeight:
            setFmt.setFontWeight(QFont::Normal);
            break;
        case QTextFormat::FontItalic:
            setFmt.setFontItalic(false);
            break;
        case QTextFormat::FontStrikeOut:
            setFmt.setFontStrikeOut(false);
            break;
        case QTextFormat::FontFixedPitch:
            // 去掉等宽字体与代码底色
            setFmt.setFontFamilies({ m_visual->document()->defaultFont().family() });
            clearFormatProperty(QTextFormat::BackgroundBrush);
            break;
        default:
            break;
        }
    } else {
        switch (propertyKey) {
        case QTextFormat::FontWeight:
            setFmt.setFontWeight(QFont::Bold);
            break;
        case QTextFormat::FontItalic:
            setFmt.setFontItalic(true);
            break;
        case QTextFormat::FontStrikeOut:
            setFmt.setFontStrikeOut(true);
            break;
        case QTextFormat::FontFixedPitch: {
            const QFont fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
            setFmt.setFontFamilies({ fixed.family() });
            setFmt.setFontFixedPitch(true);
            setFmt.setBackground(codeBlockBackground(Theme::instance()->isDark()));
            break;
        }
        default:
            break;
        }
    }
    mergeFormatOnWordOrSelection(setFmt);
    updateFormatActions();
}

void MarkdownPage::clearInlineFormat()
{
    if (m_mode == Mode::Source)
        return;   // 源码模式无“清除格式”概念
    QTextCursor c = visualCursor();
    if (!c.hasSelection())
        c.select(QTextCursor::WordUnderCursor);
    c.setCharFormat(QTextCharFormat());
    m_visual->mergeCurrentCharFormat(QTextCharFormat());
    updateFormatActions();
}

// ---------------- 可视编辑：块级格式 ----------------

/// 选区覆盖的块范围（含尾块；选区结束在行首时不含该空块）
static void selectedBlockRange(const QTextCursor &c, QTextDocument *doc, int *first, int *last)
{
    *first = doc->findBlock(c.selectionStart()).blockNumber();
    int endPos = qMax(c.selectionStart(), c.selectionEnd());
    if (c.hasSelection() && c.selectionEnd() > c.selectionStart()
        && doc->findBlock(c.selectionEnd()).position() == c.selectionEnd()
        && c.selectionEnd() > 0)
        endPos = c.selectionEnd() - 1;   // 选区末尾恰在块分隔符上 → 不含该块
    *last = doc->findBlock(endPos).blockNumber();
}

void MarkdownPage::applyHeading(int level)
{
    if (m_mode == Mode::Source) {
        // 源码模式：改行首 # 前缀
        static const QRegularExpression re(QStringLiteral("^(\\s*)(#{1,6})\\s+"));
        QTextCursor c = m_source->textCursor();
        QTextDocument *doc = m_source->document();
        int first = 0, last = 0;
        selectedBlockRange(c, doc, &first, &last);
        c.beginEditBlock();
        for (int bn = first; bn <= last; ++bn) {
            QTextBlock block = doc->findBlockByNumber(bn);
            if (!block.isValid())
                continue;
            QString text = block.text();
            auto m = re.match(text);
            const int oldLevel = m.hasMatch() ? m.captured(2).length() : 0;
            if (oldLevel == level)
                continue;   // 已是目标级别
            QTextCursor bc(block);
            if (m.hasMatch()) {
                bc.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, m.captured(1).length());
                bc.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, m.captured(2).length() + 1);
                bc.removeSelectedText();
            }
            if (level > 0) {
                bc.movePosition(QTextCursor::StartOfBlock);
                bc.insertText(QStringLiteral("#").repeated(level) + QStringLiteral(" "));
            }
        }
        c.endEditBlock();
        m_source->setFocus();
        scheduleOutlineRebuild();
        return;
    }

    QTextCursor c = visualCursor();
    QTextDocument *doc = m_visual->document();
    int first = 0, last = 0;
    selectedBlockRange(c, doc, &first, &last);

    c.beginEditBlock();
    for (int bn = first; bn <= last; ++bn) {
        QTextBlock block = doc->findBlockByNumber(bn);
        if (!block.isValid())
            continue;
        // 活动块：# 标记是真实文本 → 先结算，再按新级别重写标记
        const bool wasActive = bn == m_markerBlock;
        if (wasActive)
            stripActiveHeadingMarker();
        applyHeadingStyle(block, level);
        if (wasActive && level > 0)
            insertHeadingMarkerText(block, level);
    }
    c.endEditBlock();
    m_visual->setFocus();
    updateFormatActions();
}

void MarkdownPage::shiftHeading(int delta)
{
    int level = 0;
    if (m_mode == Mode::Source) {
        static const QRegularExpression re(QStringLiteral("^\\s*(#{1,6})\\s"));
        auto m = re.match(m_source->textCursor().block().text());
        level = m.hasMatch() ? m.captured(1).length() : 0;
    } else {
        level = visualCursor().blockFormat().headingLevel();
    }
    applyHeading(qBound(0, level + delta, 6));
}

void MarkdownPage::toggleList(QTextListFormat::Style style, bool task)
{
    if (m_mode == Mode::Source) {
        // 源码模式：行前缀变换
        if (task)
            toggleLinePrefix(QStringLiteral("- [ ] "));
        else if (style == QTextListFormat::ListDecimal)
            toggleLinePrefix(QString(), true);
        else
            toggleLinePrefix(QStringLiteral("- "));
        return;
    }

    QTextCursor c = visualCursor();
    QTextDocument *doc = m_visual->document();
    int first = 0, last = 0;
    selectedBlockRange(c, doc, &first, &last);

    // 判断是否全部已在目标列表中（任务列表按 marker 判断）
    bool anyBlock = false;
    bool allInTarget = true;
    for (int bn = first; bn <= last; ++bn) {
        QTextBlock block = doc->findBlockByNumber(bn);
        if (!block.isValid())
            continue;
        anyBlock = true;
        QTextList *l = block.textList();
        const auto marker = block.blockFormat().marker();
        const bool inTarget = task
            ? (l && marker != QTextBlockFormat::MarkerType::NoMarker)
            : (l && l->format().style() == style && marker == QTextBlockFormat::MarkerType::NoMarker);
        if (!inTarget) {
            allInTarget = false;
            break;
        }
    }
    if (!anyBlock)
        return;

    if (allInTarget) {
        // 取消列表
        c.beginEditBlock();
        for (int bn = first; bn <= last; ++bn) {
            QTextBlock block = doc->findBlockByNumber(bn);
            if (!block.isValid())
                continue;
            if (QTextList *l = block.textList())
                l->remove(block);
            QTextCursor bc(block);
            QTextBlockFormat bf = block.blockFormat();
            bf.clearProperty(QTextFormat::BlockMarker);
            bf.setIndent(0);
            bc.setBlockFormat(bf);
        }
        c.endEditBlock();
    } else {
        // 建立列表（整段选区共用一个列表；任务列表为 Disc + 未勾选标记）
        QTextListFormat fmt;
        fmt.setStyle(task ? QTextListFormat::ListDisc : style);
        fmt.setIndent(1);
        QTextList *list = nullptr;
        c.beginEditBlock();
        for (int bn = first; bn <= last; ++bn) {
            QTextBlock block = doc->findBlockByNumber(bn);
            if (!block.isValid())
                continue;
            if (QTextList *old = block.textList())
                old->remove(block);
            QTextCursor bc(block);
            if (!list)
                list = bc.createList(fmt);
            else
                list->add(block);
            QTextBlockFormat bf = block.blockFormat();
            if (task)
                bf.setMarker(QTextBlockFormat::MarkerType::Unchecked);
            else
                bf.clearProperty(QTextFormat::BlockMarker);
            bc.setBlockFormat(bf);
        }
        c.endEditBlock();
    }
    m_visual->setFocus();
    updateFormatActions();
}

void MarkdownPage::toggleTaskChecked()
{
    if (m_mode == Mode::Source) {
        // 源码模式：翻转 [ ] / [x]
        QTextCursor c = m_source->textCursor();
        QTextDocument *doc = m_source->document();
        int first = 0, last = 0;
        selectedBlockRange(c, doc, &first, &last);
        static const QRegularExpression re(QStringLiteral("^(\\s*[-*+]\\s+)\\[([ xX])\\]"));
        c.beginEditBlock();
        for (int bn = first; bn <= last; ++bn) {
            QTextBlock block = doc->findBlockByNumber(bn);
            if (!block.isValid())
                continue;
            auto m = re.match(block.text());
            if (!m.hasMatch())
                continue;
            QTextCursor bc(block);
            bc.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, m.captured(1).length() + 1);
            bc.deleteChar();
            bc.insertText(m.captured(2) == QLatin1Char(' ') ? QStringLiteral("x") : QStringLiteral(" "));
        }
        c.endEditBlock();
        return;
    }

    QTextCursor c = visualCursor();
    QTextDocument *doc = m_visual->document();
    int first = 0, last = 0;
    selectedBlockRange(c, doc, &first, &last);
    c.beginEditBlock();
    for (int bn = first; bn <= last; ++bn) {
        QTextBlock block = doc->findBlockByNumber(bn);
        if (!block.isValid())
            continue;
        QTextBlockFormat bf = block.blockFormat();
        const auto marker = bf.marker();
        if (marker == QTextBlockFormat::MarkerType::Unchecked)
            bf.setMarker(QTextBlockFormat::MarkerType::Checked);
        else if (marker == QTextBlockFormat::MarkerType::Checked)
            bf.setMarker(QTextBlockFormat::MarkerType::Unchecked);
        else
            continue;
        QTextCursor bc(block);
        bc.setBlockFormat(bf);
    }
    c.endEditBlock();
    m_visual->setFocus();
}

void MarkdownPage::toggleQuote()
{
    if (m_mode == Mode::Source) {
        toggleLinePrefix(QStringLiteral("> "));
        return;
    }

    QTextCursor c = visualCursor();
    QTextDocument *doc = m_visual->document();
    int first = 0, last = 0;
    selectedBlockRange(c, doc, &first, &last);

    // 首块已在引用中 → 取消引用；否则设置引用
    QTextBlock firstBlock = doc->findBlockByNumber(first);
    const bool turningOn = firstBlock.blockFormat().intProperty(QTextFormat::BlockQuoteLevel) <= 0;

    c.beginEditBlock();
    for (int bn = first; bn <= last; ++bn) {
        QTextBlock block = doc->findBlockByNumber(bn);
        if (!block.isValid())
            continue;
        QTextCursor bc(block);
        QTextBlockFormat bf = block.blockFormat();
        if (turningOn) {
            bf.setProperty(QTextFormat::BlockQuoteLevel, 1);
            bf.setLeftMargin(40);
            bf.setRightMargin(40);
        } else {
            bf.clearProperty(QTextFormat::BlockQuoteLevel);
            bf.setLeftMargin(0);
            bf.setRightMargin(0);
        }
        bc.setBlockFormat(bf);
    }
    c.endEditBlock();
    m_visual->setFocus();
    updateFormatActions();
}

void MarkdownPage::toggleCodeBlock()
{
    if (m_mode == Mode::Source) {
        insertFenceSource();
        return;
    }

    QTextCursor c = visualCursor();
    QTextDocument *doc = m_visual->document();
    int first = 0, last = 0;
    selectedBlockRange(c, doc, &first, &last);

    QTextBlock firstBlock = doc->findBlockByNumber(first);
    QTextBlockFormat fbf = firstBlock.blockFormat();
    const bool turningOn = !(fbf.hasProperty(QTextFormat::BlockCodeFence)
                             || fbf.hasProperty(QTextFormat::BlockCodeLanguage)
                             || fbf.nonBreakableLines());

    const QFont fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);

    c.beginEditBlock();
    for (int bn = first; bn <= last; ++bn) {
        QTextBlock block = doc->findBlockByNumber(bn);
        if (!block.isValid())
            continue;
        QTextCursor bc(block);
        QTextBlockFormat bf = block.blockFormat();
        if (turningOn) {
            bf.setNonBreakableLines(true);
            bf.setProperty(QTextFormat::BlockCodeFence, QStringLiteral("`"));
            bf.setProperty(QTextFormat::BlockCodeLanguage, QString());
            bf.setTopMargin(0);
            bf.setBottomMargin(0);
            bc.setBlockFormat(bf);
            // 等宽字体 + 代码底色
            QTextCursor sel(block);
            sel.select(QTextCursor::BlockUnderCursor);
            QTextCharFormat cf;
            cf.setFontFamilies({ fixed.family() });
            cf.setFontFixedPitch(true);
            cf.setBackground(codeBlockBackground(Theme::instance()->isDark()));
            sel.mergeCharFormat(cf);
        } else {
            bf.setNonBreakableLines(false);
            bf.clearProperty(QTextFormat::BlockCodeFence);
            bf.clearProperty(QTextFormat::BlockCodeLanguage);
            bc.setBlockFormat(bf);
            // 恢复普通字符格式（去等宽/底色）
            QTextCursor sel(block);
            sel.select(QTextCursor::BlockUnderCursor);
            sel.setCharFormat(block.charFormat());
        }
    }
    c.endEditBlock();
    m_visual->setFocus();
    updateFormatActions();
}

void MarkdownPage::insertRuler()
{
    if (m_mode == Mode::Source) {
        insertBlockSource(QStringLiteral("\n---\n\n"));
        return;
    }

    QTextCursor c = visualCursor();
    c.beginEditBlock();
    // 只在“光标后无文本”时插入分割线块，避免把行尾文本卷进分割线（导出会丢）
    if (c.positionInBlock() < c.block().length() - 1) {
        c.insertBlock();                                   // 断行，光标后内容留在普通块
        c.movePosition(QTextCursor::PreviousBlock);
        c.movePosition(QTextCursor::EndOfBlock);
    }
    QTextBlockFormat ruler;
    ruler.setProperty(QTextFormat::BlockTrailingHorizontalRulerWidth, 1);
    c.insertBlock(ruler);                                  // 空分割线块（视觉为一条横线）
    c.insertBlock();                                       // 继续输入的普通块（光标在此）
    c.endEditBlock();
    m_visual->setFocus();
}

void MarkdownPage::insertTable()
{
    if (m_mode == Mode::Source) {
        insertTableSource();
        return;
    }

    QTextTableFormat tf;
    tf.setBorder(1);
    tf.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
    tf.setBorderBrush(QColor(128, 128, 128));
    tf.setCellPadding(6);
    tf.setAlignment(Qt::AlignLeft);

    QTextCursor c = visualCursor();
    QTextTable *table = c.insertTable(3, 3, tf);
    for (int col = 0; col < 3; ++col) {
        QTextCursor hc = table->cellAt(0, col).firstCursorPosition();
        QTextCharFormat cf;
        cf.setFontWeight(QFont::Bold);
        hc.mergeCharFormat(cf);
        hc.insertText(tr("列 %1").arg(col + 1));
    }
    // 光标移到首个正文单元格便于输入
    m_visual->setTextCursor(table->cellAt(1, 0).firstCursorPosition());
    m_visual->setFocus();
}

void MarkdownPage::insertLink()
{
    if (m_mode == Mode::Source) {
        insertLinkSource();
        return;
    }

    QTextCursor c = visualCursor();
    const QString sel = c.selectedText();
    LinkDialog dlg(QStringLiteral("https://"), this);
    if (dlg.exec() != QDialog::Accepted || dlg.url().isEmpty())
        return;
    const QString url = dlg.url();
    const QString text = sel.isEmpty() ? url : sel;

    QTextCharFormat cf;
    cf.setAnchor(true);
    cf.setAnchorHref(url);
    cf.setForeground(Theme::instance()->themeColor());
    cf.setFontUnderline(true);
    c.insertText(text, cf);
    m_visual->setFocus();
}

void MarkdownPage::insertImage()
{
    if (m_mode == Mode::Source) {
        insertBlockSource(QStringLiteral("![图片描述](图片路径)\n"));
        return;
    }

    const QString path = QFileDialog::getOpenFileName(
        this, tr("插入图片"), QString(),
        tr("图片 (*.png *.jpg *.jpeg *.bmp *.gif *.webp *.svg);;所有文件 (*)"));
    if (path.isEmpty())
        return;

    QTextImageFormat fmt;
    fmt.setName(path);
    fmt.setProperty(QTextFormat::ImageAltText, QFileInfo(path).completeBaseName());
    visualCursor().insertImage(fmt);
    m_visual->setFocus();
}

// ---------------- 源码命令 ----------------

void MarkdownPage::wrapSelection(const QString &prefix, const QString &suffix)
{
    QTextCursor c = m_source->textCursor();
    const QString sel = c.selectedText();
    c.insertText(prefix + sel + suffix);
    if (sel.isEmpty()) {
        // 无选区：光标移到中间便于输入
        c.movePosition(QTextCursor::Left, QTextCursor::MoveAnchor, suffix.length());
        m_source->setTextCursor(c);
    } else {
        // 保留内部文本选区，便于继续输入
        c.movePosition(QTextCursor::Left, QTextCursor::MoveAnchor, suffix.length() + sel.length());
        c.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, sel.length());
        m_source->setTextCursor(c);
    }
}

void MarkdownPage::toggleLinePrefix(const QString &prefix, bool ordered)
{
    QTextCursor c = m_source->textCursor();
    QTextDocument *doc = m_source->document();
    const int startBlock = doc->findBlock(c.selectionStart()).blockNumber();
    const int endBlock = doc->findBlock(qMax(c.selectionStart(), c.selectionEnd() - (c.hasSelection() ? 1 : 0))).blockNumber();

    static const QRegularExpression markerRe(
        QStringLiteral("^(\\s*)(#{1,6}\\s+|[-*+]\\s(?:\\[[ xX]\\]\\s)?|\\d+\\.\\s|>\\s?)"));

    c.beginEditBlock();
    for (int bn = startBlock; bn <= endBlock; ++bn) {
        QTextBlock block = doc->findBlockByNumber(bn);
        if (!block.isValid())
            continue;
        const QString text = block.text();

        if (ordered) {
            // 有序列表切换：已有数字标记 → 移除；否则追加 N.
            auto m = markerRe.match(text);
            if (m.hasMatch() && m.captured(2).contains(QRegularExpression(QStringLiteral("^\\d+\\.\\s")))) {
                QTextCursor rm(block);
                rm.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, m.captured(1).length());
                rm.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, m.captured(2).length());
                rm.removeSelectedText();
            } else if (m.hasMatch() && !m.captured(2).startsWith(QLatin1Char('#'))) {
                // 已有其他列表标记 → 先移除再加
                QTextCursor rm(block);
                rm.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, m.captured(1).length());
                rm.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, m.captured(2).length());
                rm.insertText(QStringLiteral("%1. ").arg(bn - startBlock + 1));
            } else {
                QTextCursor ins(block);
                ins.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, m.captured(1).length());
                ins.insertText(QStringLiteral("%1. ").arg(bn - startBlock + 1));
            }
            continue;
        }

        auto m = markerRe.match(text);
        const QString existing = m.hasMatch() ? m.captured(2) : QString();
        if (existing == prefix) {
            // 已有该前缀 → 移除（退出列表/标题）
            QTextCursor rm(block);
            rm.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, m.captured(1).length());
            rm.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, prefix.length());
            rm.removeSelectedText();
        } else if (!existing.isEmpty() && existing.startsWith(QLatin1Char('#')) && prefix.startsWith(QLatin1Char('#'))) {
            // 不同级别标题 → 替换
            QTextCursor rm(block);
            rm.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, m.captured(1).length());
            rm.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, existing.length());
            rm.insertText(prefix);
        } else if (!existing.isEmpty() && !existing.startsWith(QLatin1Char('#')) && !prefix.startsWith(QLatin1Char('#'))) {
            // 列表/引用互转
            QTextCursor rm(block);
            rm.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, m.captured(1).length());
            rm.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, existing.length());
            rm.insertText(prefix);
        } else {
            // 追加前缀
            QTextCursor ins(block);
            ins.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor,
                             m.hasMatch() ? m.captured(1).length() : 0);
            ins.insertText(prefix);
        }
    }
    c.endEditBlock();
    m_source->setTextCursor(c);
    m_source->setFocus();
}

void MarkdownPage::insertFenceSource()
{
    QTextCursor c = m_source->textCursor();
    const QString sel = c.selectedText();
    if (!sel.isEmpty()) {
        c.insertText(QStringLiteral("\n```\n") + sel + QStringLiteral("\n```\n"));
    } else {
        c.insertText(QStringLiteral("```\n\n```\n"));
        c.movePosition(QTextCursor::Up);
        m_source->setTextCursor(c);
    }
    m_source->setFocus();
}

void MarkdownPage::insertLinkSource()
{
    QTextCursor c = m_source->textCursor();
    const QString sel = c.selectedText();
    LinkDialog dlg(QStringLiteral("https://"), this);
    if (dlg.exec() != QDialog::Accepted || dlg.url().isEmpty())
        return;
    const QString url = dlg.url();
    c.insertText(QStringLiteral("[") + (sel.isEmpty() ? url : sel) + QStringLiteral("](") + url + QStringLiteral(")"));
    m_source->setFocus();
}

void MarkdownPage::insertTableSource()
{
    insertBlockSource(QStringLiteral("\n| 列1 | 列2 | 列3 |\n| --- | --- | --- |\n| 内容 | 内容 | 内容 |\n\n"));
}

/// 源码插入片段（与旧 insertBlock 等价；名字改为 insertBlockSource 避免混淆）
void MarkdownPage::insertBlockSource(const QString &snippet)
{
    m_source->textCursor().insertText(snippet);
    m_source->setFocus();
}

// ---------------- 模式切换与同步 ----------------

void MarkdownPage::setMode(Mode mode)
{
    if (mode == m_mode)
        return;
    const Mode old = m_mode;

    // 结算双栏挂起的同步，保证导出/导入基于最新内容
    if (old == Mode::Split)
        flushSplitSync();

    if (old != Mode::Source && (mode == Mode::Source || mode == Mode::Split)) {
        // 可视/阅读 → 源码/双栏：导出 Markdown 到源码栏，光标尽量映射
        const QString needle = plainishText(visualCursor().block().text());
        flushActiveBlockMarkers();   // 结算活动块的 # 标记文本，避免导出重复
        m_updating = true;
        m_source->setPlainText(m_visual->document()->toMarkdown(QTextDocument::MarkdownDialectGitHub));
        m_updating = false;
        moveSourceCaretNear(needle);
    } else if (old == Mode::Source && mode != Mode::Source) {
        // 源码 → 可视/双栏/阅读：导入渲染，光标尽量映射
        const QString needle = plainishText(m_source->textCursor().block().text());
        importMarkdownIntoVisual(m_source->toPlainText());
        moveVisualCaretNear(needle);
    }

    m_mode = mode;
    applyMode();
    updateModeActions();
    updateStatusCaret();
    updateStatusCount();
    updateFormatActions();
    rebuildOutline();
    syncActiveMarker();

    m_visual->setFocus();
}

void MarkdownPage::applyMode()
{
    // 可见性组合：可视=仅可视；双栏=两者；源码=仅源码；阅读=仅可视只读
    m_visual->setVisible(m_mode != Mode::Source);
    m_source->setVisible(m_mode == Mode::Source || m_mode == Mode::Split);
    m_visual->setReadOnly(m_mode == Mode::Read);
    if (m_mode == Mode::Split)
        m_splitter->setSizes({ 1, 1 });
    const bool outlineOn = m_mode != Mode::Read;
    if (m_outlinePanel->isVisible() != outlineOn)
        m_outlinePanel->setVisible(outlineOn);
    m_modeLabel->setText(m_mode == Mode::Visual ? tr("可视编辑")
                         : m_mode == Mode::Split ? tr("双栏分屏")
                         : m_mode == Mode::Source ? tr("源码模式") : tr("阅读模式"));
}

// ---------------- 双栏分屏同步 ----------------

void MarkdownPage::splitVisualToSource()
{
    if (m_mode != Mode::Split || m_updating)
        return;
    // 保存源码栏光标/滚动，导出后恢复
    const int pos = m_source->textCursor().position();
    const int scroll = m_source->verticalScrollBar()->value();
    flushActiveBlockMarkers();   // 结算活动块的 # 标记文本，避免导出重复
    m_updating = true;
    m_source->setPlainText(m_visual->document()->toMarkdown(QTextDocument::MarkdownDialectGitHub));
    m_updating = false;
    QTextCursor c = m_source->textCursor();
    c.setPosition(qMin(pos, qMax(0, m_source->document()->characterCount() - 1)));
    m_source->setTextCursor(c);
    m_source->verticalScrollBar()->setValue(scroll);
}

void MarkdownPage::splitSourceToVisual()
{
    if (m_mode != Mode::Split || m_updating)
        return;
    const QString needle = plainishText(m_source->textCursor().block().text());
    importMarkdownIntoVisual(m_source->toPlainText());
    moveVisualCaretNear(needle);
    scheduleOutlineRebuild();
}

void MarkdownPage::flushSplitSync()
{
    if (m_splitSrcTimer->isActive()) {
        m_splitSrcTimer->stop();
        splitVisualToSource();
    }
    if (m_splitVisTimer->isActive()) {
        m_splitVisTimer->stop();
        splitSourceToVisual();
    }
}

// ---------------- 标题标记（Muya/Typedown 式：真实可编辑文本）----------------
//
// 与 Muya 的 contentState 一致：光标所在标题块把行首 "#{n} " 作为真实文本注入
// （.ag-gray 灰、可选中可删除，增删 # 即时改变标题级别）；光标离开时结算 ——
// 解析 # 序列写回 blockFormat，并从文本中删除标记（其余块保持纯渲染态）。

QColor MarkdownPage::markerTextColor()
{
    // Muya .ag-gray：editorColor 30%
    const bool dark = Theme::instance()->isDark();
    QColor fg = dark ? QColor(255, 255, 255) : QColor(0x1a, 0x1a, 0x1a);
    fg.setAlphaF(0.30);
    return fg;
}

QTextCharFormat MarkdownPage::markerGrayFormat(const QTextBlock &b, int level) const
{
    QTextCharFormat f;
    f.setFontWeight(QFont::Bold);
    f.setProperty(QTextFormat::FontSizeAdjustment, 4 - level);
    f.setForeground(markerTextColor());
    return f;
}

void MarkdownPage::applyHeadingStyle(const QTextBlock &b, int level)
{
    QTextCursor bc(b);
    QTextBlockFormat bf = b.blockFormat();
    bf.setHeadingLevel(level);
    bc.setBlockFormat(bf);

    QTextCursor sel(b);
    sel.select(QTextCursor::BlockUnderCursor);
    QTextCharFormat cf;
    cf.setFontWeight(level > 0 ? QFont::Bold : QFont::Normal);
    cf.setProperty(QTextFormat::FontSizeAdjustment, level > 0 ? 4 - level : 0);
    sel.mergeCharFormat(cf);
}

void MarkdownPage::insertHeadingMarkerText(const QTextBlock &b, int level)
{
    if (level <= 0 || !b.isValid())
        return;
    static const QRegularExpression re(QStringLiteral("^#{1,6}(?=\\s)"));
    if (re.match(b.text()).hasMatch()) {
        // 已有标记文本（用户刚键入 "# " / 源码态切回）：直接采纳为活动标记
        m_markerBlock = b.blockNumber();
        return;
    }

    const int base = b.position();
    const int oldPos = m_visual->textCursor().position();
    QTextCursor c(b);
    c.setPosition(base);
    // 空格用正文格式：光标落在空格后键入正文时不继承灰色
    QTextCharFormat content = c.charFormat();
    content.clearProperty(QTextFormat::ForegroundBrush);
    c.insertText(QStringLiteral("#").repeated(level) + QStringLiteral(" "), content);
    // # 字符着灰（.ag-gray）
    c.setPosition(base);
    c.setPosition(base + level, QTextCursor::KeepAnchor);
    c.setCharFormat(markerGrayFormat(b, level));
    m_markerBlock = b.blockNumber();

    // 光标映射：点击进块时的位置按标记长度右移（Muya：点击落在正文首字）
    if (oldPos <= base) {
        QTextCursor nc = m_visual->textCursor();
        nc.setPosition(base + level + 1);
        m_visual->setTextCursor(nc);
    }
}

void MarkdownPage::stripActiveHeadingMarker()
{
    if (m_markerBlock < 0)
        return;
    QTextBlock b = m_visual->document()->findBlockByNumber(m_markerBlock);
    m_markerBlock = -1;
    if (!b.isValid())
        return;
    static const QRegularExpression re(QStringLiteral("^(#{1,6})( |$)"));
    auto m = re.match(b.text());
    // 级别以标记文本为准（键入中级别可能已被 restyle 同步）
    int level = m.hasMatch() ? m.captured(1).length() : b.blockFormat().headingLevel();
    if (m.hasMatch()) {
        const int markerLen = m.captured(1).length()
                              + (m.captured(2) == QLatin1String(" ") ? 1 : 0);
        QTextCursor c(b);
        c.setPosition(b.position());
        c.setPosition(b.position() + markerLen, QTextCursor::KeepAnchor);
        c.removeSelectedText();
    }
    if (level != b.blockFormat().headingLevel())
        applyHeadingStyle(b, level);
}

void MarkdownPage::restyleActiveHeading()
{
    if (m_markerBlock < 0)
        return;
    QTextBlock b = m_visual->document()->findBlockByNumber(m_markerBlock);
    if (!b.isValid()) {
        m_markerBlock = -1;
        return;
    }
    static const QRegularExpression re(QStringLiteral("^(#{1,6})( |$)"));
    auto m = re.match(b.text());
    const int level = m.hasMatch() ? m.captured(1).length() : 0;
    if (level != b.blockFormat().headingLevel())
        applyHeadingStyle(b, level);   // 删光 # → 退化为正文；增删 # → 级别即时生效
    if (level == 0)
        return;
    // 格式归一化：仅在实际漂移时写入，避免每键生成撤销记录
    m_markerDancing = true;
    const int base = b.position();
    QTextCursor probe(b);
    probe.setPosition(base);
    const QTextCharFormat firstHash = probe.charFormat();
    if (firstHash.foreground().color().alphaF() < 0.29
        || firstHash.intProperty(QTextFormat::FontSizeAdjustment) != 4 - level) {
        QTextCursor c(b);
        c.setPosition(base);
        c.setPosition(base + level, QTextCursor::KeepAnchor);
        c.setCharFormat(markerGrayFormat(b, level));
    }
    if (b.text().size() > level && b.text().at(level) == QLatin1Char(' ')) {
        probe.setPosition(base + level + 1);
        if (probe.charFormat().foreground().color().alphaF() > 0.29) {
            // 空格被灰污染（随 # 键入继承）：纠正为正文格式，正文键入不再继承灰
            QTextCursor c(b);
            c.setPosition(base + level);
            c.setPosition(base + level + 1, QTextCursor::KeepAnchor);
            QTextCharFormat content;
            content.setFontWeight(QFont::Bold);
            content.setProperty(QTextFormat::FontSizeAdjustment, 4 - level);
            c.setCharFormat(content);
        }
    }
    m_markerDancing = false;
}

void MarkdownPage::flushActiveBlockMarkers()
{
    if (m_markerBlock < 0)
        return;
    // 结算 + 重新注入合并为一个撤销命令（净效果为零，不污染撤销流）
    QTextCursor c = m_visual->textCursor();
    const int bn = m_markerBlock;
    m_markerDancing = true;
    c.beginEditBlock();
    stripActiveHeadingMarker();
    const QTextBlock b = m_visual->document()->findBlockByNumber(bn);
    if (b.isValid() && b.blockFormat().headingLevel() > 0)
        insertHeadingMarkerText(b, b.blockFormat().headingLevel());
    c.endEditBlock();
    m_markerDancing = false;
}

void MarkdownPage::syncActiveMarker()
{
    if (!m_visual || m_markerDancing)
        return;
    // 只读（阅读模式）不注入标记；已有标记则结算
    if (m_mode == Mode::Read || m_visual->isReadOnly()) {
        stripActiveHeadingMarker();
        return;
    }
    m_markerDancing = true;
    const QTextBlock cur = visualCursor().block();
    // 离开旧块：结算（解析级别 → blockFormat，删除标记文本）
    if (m_markerBlock >= 0 && (!cur.isValid() || cur.blockNumber() != m_markerBlock))
        stripActiveHeadingMarker();
    // 进入标题块：注入可编辑的 "#{n} " 文本
    if (cur.isValid() && cur.blockFormat().headingLevel() > 0
        && cur.blockNumber() != m_markerBlock)
        insertHeadingMarkerText(cur, cur.blockFormat().headingLevel());
    m_markerDancing = false;
}

void MarkdownPage::updateModeActions()
{
    m_actVisual->setChecked(m_mode == Mode::Visual);
    m_actSplit->setChecked(m_mode == Mode::Split);
    m_actSource->setChecked(m_mode == Mode::Source);
    m_actRead->setChecked(m_mode == Mode::Read);
}

/// 供模式切换光标映射：去掉行首 Markdown 标记，取前 24 字符
QString MarkdownPage::plainishText(const QString &line) const
{
    static const QRegularExpression re(QStringLiteral("^(?:\\s*)(?:#{1,6}\\s+|[-*+]\\s+(?:\\[[ xX]\\]\\s+)?|\\d+\\.\\s+|>\\s+)?"));
    QString s = line;
    s.remove(re);
    return s.left(24);
}

void MarkdownPage::moveSourceCaretNear(const QString &needle)
{
    if (needle.trimmed().isEmpty())
        return;
    const QStringList lines = m_source->toPlainText().split(QLatin1Char('\n'));
    for (int i = 0; i < lines.size(); ++i) {
        if (lines.at(i).contains(needle)) {
            const QTextBlock block = m_source->document()->findBlockByNumber(i);
            if (block.isValid()) {
                QTextCursor c(block);
                m_source->setTextCursor(c);
                m_source->centerCursor();
            }
            return;
        }
    }
}

void MarkdownPage::moveVisualCaretNear(const QString &needle)
{
    if (needle.trimmed().isEmpty())
        return;
    for (QTextBlock b = m_visual->document()->firstBlock(); b.isValid(); b = b.next()) {
        if (b.text().contains(needle)) {
            QTextCursor c(b);
            m_visual->setTextCursor(c);
            m_visual->ensureCursorVisible();
            return;
        }
    }
}

void MarkdownPage::importMarkdownIntoVisual(const QString &md)
{
    m_updating = true;
    m_markerBlock = -1;   // 文档整体重建，标记注入态随之失效
    m_visual->document()->setMarkdown(md, QTextDocument::MarkdownDialectGitHub);
    decorateImportedDocument();
    m_updating = false;
}

/// 导入后修饰：代码块/行内码加底色、链接着主题色加下划线、表格加边框
void MarkdownPage::decorateImportedDocument()
{
    QTextDocument *doc = m_visual->document();
    const bool dark = Theme::instance()->isDark();
    const QColor bg = codeBlockBackground(dark);
    const QColor linkColor = Theme::instance()->themeColor();

    for (QTextBlock b = doc->firstBlock(); b.isValid(); b = b.next()) {
        QTextBlockFormat bf = b.blockFormat();

        const bool isCodeBlock = bf.hasProperty(QTextFormat::BlockCodeFence)
                                 || bf.hasProperty(QTextFormat::BlockCodeLanguage)
                                 || bf.nonBreakableLines();
        const QList<QTextLayout::FormatRange> ranges = b.textFormats();
        for (const QTextLayout::FormatRange &r : ranges) {
            QTextCharFormat cf = r.format;
            bool changed = false;
            if ((isCodeBlock || cf.fontFixedPitch()) && !cf.hasProperty(QTextFormat::BackgroundBrush)) {
                cf.setBackground(bg);
                changed = true;
            }
            if (cf.hasProperty(QTextFormat::AnchorHref)) {
                cf.setForeground(linkColor);
                cf.setFontUnderline(true);
                changed = true;
            }
            if (changed) {
                QTextCursor c(doc);
                c.setPosition(b.position() + r.start);
                c.setPosition(b.position() + r.start + r.length, QTextCursor::KeepAnchor);
                c.setCharFormat(cf);
            }
        }
    }

    // 表格边框（导入的表格默认无边框）
    const QList<QTextFrame *> children = doc->rootFrame()->childFrames();
    for (QTextFrame *frame : children) {
        if (auto *table = qobject_cast<QTextTable *>(frame)) {
            QTextTableFormat tf = table->format();
            if (tf.border() <= 0) {
                tf.setBorder(1);
                tf.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
                tf.setBorderBrush(QColor(128, 128, 128));
                tf.setCellPadding(6);
                table->setFormat(tf);
            }
        }
    }
}

// ---------------- 格式动作勾选态 ----------------

void MarkdownPage::updateFormatActions()
{
    if (m_mode == Mode::Source) {
        // 源码模式不展示格式勾选态
        for (QAction *act : { m_actBold, m_actItalic, m_actStrike, m_actInlineCode,
                              m_actQuote, m_actBullet, m_actOrdered, m_actTask, m_actCodeBlock })
            act->setChecked(false);
        for (QAction *act : m_headingActs)
            act->setChecked(false);
        m_actBody->setChecked(false);
        return;
    }

    const QTextCursor c = visualCursor();
    const QTextCharFormat cf = c.charFormat();
    const QTextBlockFormat bf = c.blockFormat();
    const int level = bf.headingLevel();

    m_actBold->setChecked(cf.hasProperty(QTextFormat::FontWeight)
                          && cf.fontWeight() >= QFont::Bold);
    m_actItalic->setChecked(cf.fontItalic());
    m_actStrike->setChecked(cf.fontStrikeOut());
    m_actInlineCode->setChecked(cf.fontFixedPitch());
    for (int i = 0; i < m_headingActs.size(); ++i)
        m_headingActs.at(i)->setChecked(level == i + 1);
    m_actBody->setChecked(level == 0);
    m_actQuote->setChecked(bf.intProperty(QTextFormat::BlockQuoteLevel) > 0);

    if (QTextList *list = c.currentList()) {
        const auto style = list->format().style();
        const auto marker = bf.marker();
        m_actBullet->setChecked(style == QTextListFormat::ListDisc
                                && marker == QTextBlockFormat::MarkerType::NoMarker);
        m_actOrdered->setChecked(style == QTextListFormat::ListDecimal
                                 && marker == QTextBlockFormat::MarkerType::NoMarker);
        m_actTask->setChecked(marker != QTextBlockFormat::MarkerType::NoMarker);
    } else {
        m_actBullet->setChecked(false);
        m_actOrdered->setChecked(false);
        m_actTask->setChecked(false);
    }

    m_actCodeBlock->setChecked(bf.hasProperty(QTextFormat::BlockCodeFence)
                               || bf.hasProperty(QTextFormat::BlockCodeLanguage)
                               || bf.nonBreakableLines());
}

void MarkdownPage::updateFindTarget()
{
    if (m_mode == Mode::Source) {
        m_find->setTarget(m_source);
        return;
    }
    if (m_mode == Mode::Split) {
        const QWidget *fw = QApplication::focusWidget();
        if (fw && (fw == m_source || m_source->isAncestorOf(fw)))
            m_find->setTarget(m_source);
        else
            m_find->setTarget(m_visual);
        return;
    }
    m_find->setTarget(m_visual);
}

// ---------------- 修改标记 / 标题 ----------------

void MarkdownPage::markDirty()
{
    if (m_dirty)
        return;
    m_dirty = true;
    emit tabTitleChanged(displayTitle());
}

QString MarkdownPage::displayTitle() const
{
    QString name = m_filePath.isEmpty() ? tr("无标题.md") : QFileInfo(m_filePath).fileName();
    if (m_dirty)
        name += QStringLiteral(" *");
    return name;
}

// ---------------- 读写 ----------------

QString MarkdownPage::currentMarkdown() const
{
    if (m_mode == Mode::Source)
        return m_source->toPlainText();
    return m_visual->document()->toMarkdown(QTextDocument::MarkdownDialectGitHub);
}

bool MarkdownPage::saveOrAsk()
{
    if (!m_filePath.isEmpty())
        return writeFile(m_filePath);
    const QString target = QFileDialog::getSaveFileName(
        this, tr("另存为"), tr("无标题.md"),
        tr("Markdown (*.md);;所有文件 (*)"));
    if (target.isEmpty())
        return false;
    return writeFile(target);
}

bool MarkdownPage::loadFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        FluentMessageBox::warning(this, tr("打开失败"), tr("无法打开文件：\n%1").arg(path),
                                  tr("确定"), QString());
        return false;
    }
    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);
    const QString text = in.readAll();
    file.close();

    m_updating = true;
    m_source->setPlainText(text);
    m_updating = false;
    importMarkdownIntoVisual(text);

    m_filePath = path;
    m_dirty = false;
    RecentFiles::instance()->add(path);
    emit filePathChanged(path);
    emit tabTitleChanged(displayTitle());
    rebuildOutline();
    updateStatusCount();
    return true;
}

bool MarkdownPage::writeFile(const QString &path)
{
    QString target = path;
    if (target.isEmpty()) {
        target = QFileDialog::getSaveFileName(this, tr("另存为"),
                                              m_filePath.isEmpty() ? tr("无标题.md") : m_filePath,
                                              tr("Markdown (*.md);;所有文件 (*)"));
        if (target.isEmpty())
            return false;
    }

    flushActiveBlockMarkers();   // 结算活动块的 # 标记文本，避免写盘内容重复
    QFile file(target);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        FluentMessageBox::warning(this, tr("保存失败"), tr("无法写入文件：\n%1").arg(target),
                                  tr("确定"), QString());
        return false;
    }
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << currentMarkdown();
    file.close();

    m_filePath = target;
    m_dirty = false;
    RecentFiles::instance()->add(target);
    emit filePathChanged(target);
    emit tabTitleChanged(displayTitle());
    return true;
}

// ---------------- 主题 ----------------

void MarkdownPage::refreshTheme()
{
    const bool dark = Theme::instance()->isDark();
    const QString accent = Theme::instance()->themeColor().name(QColor::HexRgb);

    // 活动标题块的标记灰随主题刷新
    if (m_markerBlock >= 0) {
        QTextBlock b = m_visual->document()->findBlockByNumber(m_markerBlock);
        if (b.isValid() && b.blockFormat().headingLevel() > 0) {
            const int level = b.blockFormat().headingLevel();
            QTextCursor c(b);
            c.setPosition(b.position());
            c.setPosition(b.position() + level, QTextCursor::KeepAnchor);
            c.setCharFormat(markerGrayFormat(b, level));
        }
    }

    // 菜单栏
    m_menuBar->setStyleSheet(QStringLiteral(
        "QMenuBar { background-color: %1; color: %2; border-bottom: 1px solid %3; font-size: 13px; }"
        " QMenuBar::item { background: transparent; padding: 4px 10px; border-radius: 5px; margin: 2px 1px; }"
        " QMenuBar::item:selected { background: %4; }"
        " QMenuBar::item:pressed { background: %5; }")
        .arg(dark ? QStringLiteral("#272727") : QStringLiteral("#f3f3f3"),
             dark ? QStringLiteral("rgba(255,255,255,200)") : QStringLiteral("rgba(0,0,0,180)"),
             dark ? QStringLiteral("rgba(255,255,255,20)") : QStringLiteral("rgba(0,0,0,15)"),
             dark ? QStringLiteral("rgba(255,255,255,25)") : QStringLiteral("rgba(0,0,0,12)"),
             dark ? QStringLiteral("rgba(255,255,255,35)") : QStringLiteral("rgba(0,0,0,20)")));

    // 可视编辑器
    m_visual->setStyleSheet(QStringLiteral(
        "QTextEdit { background-color: %1; color: %2; border: none;"
        " selection-background-color: %3; selection-color: white; }")
        .arg(dark ? QStringLiteral("#202020") : QStringLiteral("white"),
             dark ? QStringLiteral("#ffffff") : QStringLiteral("#1a1a1a"), accent));

    // 源码编辑器
    m_source->setStyleSheet(QStringLiteral(
        "QPlainTextEdit { background-color: %1; color: %2; border: none;"
        " selection-background-color: %3; }")
        .arg(dark ? QStringLiteral("#202020") : QStringLiteral("white"),
             dark ? QStringLiteral("#ffffff") : QStringLiteral("#1a1a1a"), accent));

    // 大纲
    m_outlinePanel->setStyleSheet(dark ? QStringLiteral(
        "background-color: #1b1b1b; border-right: 1px solid rgba(255,255,255,15);")
        : QStringLiteral(
        "background-color: #fafafa; border-right: 1px solid rgba(0,0,0,12);"));
    if (auto *outlineTitle = m_outlinePanel->findChild<QLabel *>(QStringLiteral("outlineTitle")))
        outlineTitle->setStyleSheet(QStringLiteral(
            "font-size: 13px; font-weight: 600; color: %1; background: transparent; padding: 8px;")
            .arg(dark ? QStringLiteral("rgba(255,255,255,200)") : QStringLiteral("rgba(0,0,0,170)")));
    m_outline->setStyleSheet(dark ? QStringLiteral(
        "QListWidget { background: transparent; color: rgba(255,255,255,200); font-size: 13px;"
        " border: none; outline: none; }"
        "QListWidget::item { padding: 5px 10px; border-radius: 5px; }"
        "QListWidget::item:selected { background: %1; color: white; }"
        "QListWidget::item:hover { background: rgba(255,255,255,20); }")
        .arg(accent)
        : QStringLiteral(
        "QListWidget { background: transparent; color: rgba(0,0,0,190); font-size: 13px;"
        " border: none; outline: none; }"
        "QListWidget::item { padding: 5px 10px; border-radius: 5px; }"
        "QListWidget::item:selected { background: %1; color: white; }"
        "QListWidget::item:hover { background: rgba(0,0,0,14); }")
        .arg(accent));

    // 状态栏
    m_statusBar->setStyleSheet(QStringLiteral(
        "background-color: %1; border-top: 1px solid %2;")
        .arg(dark ? QStringLiteral("#272727") : QStringLiteral("#f3f3f3"),
             dark ? QStringLiteral("rgba(255,255,255,20)") : QStringLiteral("rgba(0,0,0,15)")));
    const QString labelColor = dark ? QStringLiteral("rgba(255,255,255,150)")
                                    : QStringLiteral("rgba(0,0,0,120)");
    for (QLabel *l : { m_modeLabel, m_posLabel, m_countLabel })
        l->setStyleSheet(QStringLiteral("color: %1; font-size: 12px; background: transparent;").arg(labelColor));

    // 重新修饰导入的文档（代码底色/链接颜色随主题）
    if (m_visual->document()->characterCount() > 1) {
        m_updating = true;
        decorateImportedDocument();
        m_updating = false;
    }
}

void MarkdownPage::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    if (m_find && m_find->isVisible())
        m_find->snapToTopRight();
}
