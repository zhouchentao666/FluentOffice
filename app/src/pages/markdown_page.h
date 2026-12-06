#ifndef FLUENTOFFICE_MARKDOWNPAGE_H
#define FLUENTOFFICE_MARKDOWNPAGE_H

#include <QSyntaxHighlighter>
#include <QWidget>
#include <QTextCharFormat>

#include "../components/fluent_dialog.h"

class QMenuBar;
class QAction;
class QSplitter;
class QTimer;
class VisualEditor;
class QListWidget;
class QListWidgetItem;
class QLabel;
class QTimer;
class CodeEditor;
class FindWidget;
class LineEdit;
class MarkdownHighlighter;

/**
 * Markdown 编辑页 —— 参考 Typedown-main 的编辑体验：
 *
 *   [菜单栏: 文件 编辑 段落 格式 查看 帮助]      ← 菜单栏，不是一排按钮
 *   [大纲侧栏 | 可视编辑(所见即所得) / 源码]
 *   [状态栏: 模式 · Ln x, Col y · 字符数]
 *
 * - 可视编辑（默认）：QTextEdit 直接编辑渲染后的文档（真所见即所得），
 *   保存时经 QTextDocument::toMarkdown() 回写 Markdown 源码；
 *   光标所在块浮现 Markdown 标记（标题旁出现 #、引用旁出现 >，同 Muya/Typedown）；
 * - 双栏分屏：可视 + 源码左右并列，双向 300ms 防抖同步；
 * - 源码模式：CodeEditor + Markdown 语法高亮，菜单命令转为源码语法变换；
 * - 阅读模式：可视编辑器只读、全宽（Typedown 的阅读模式）。
 * - 段落/格式命令与 Typedown 一致：标题 H1–H6、正文、升级/降级标题、
 *   有序/无序/任务列表、引用、代码块、表格、分割线、加粗/斜体/删除线/行内码/链接/图片。
 * - 大纲侧栏：解析标题树，点击跳转。
 */
class MarkdownPage : public QWidget
{
    Q_OBJECT

public:
    enum class Mode { Visual, Split, Source, Read };

    /// filePath 为空 = 新建（无标题.md）
    explicit MarkdownPage(const QString &filePath, QWidget *parent = nullptr);

    QString filePath() const { return m_filePath; }
    bool isModified() const { return m_dirty; }
    QString displayTitle() const;

    /// 切换 可视/双栏/源码/阅读 模式（查看菜单、调试参数共用）
    void setMode(Mode mode);
    /// 调试/回归：按名称执行一条格式命令（bold/heading/list/quote/code/ruler/table/goh2/roundtrip）
    void debugApplyCommand(const QString &name);

public slots:
    bool saveOrAsk();
    void refreshTheme();

signals:
    void tabTitleChanged(const QString &title);
    void filePathChanged(const QString &path);
    void closeRequested();

protected:
    void resizeEvent(QResizeEvent *e) override;

private:
    void buildUi();
    void buildMenus();
    void buildStatusBar();
    /// 回归调试：按标题找到菜单栏菜单并执行“popup → 键盘激活 → 再 popup”
    void popupDebugMenu(const QString &menuTitle);

    bool loadFile(const QString &path);
    bool writeFile(const QString &path);
    /// 当前应写盘的 Markdown 文本（源码模式取源码，其余取文档导出）
    QString currentMarkdown() const;

    // ---- 模式切换与内容同步 ----
    void applyMode();
    void importMarkdownIntoVisual(const QString &md);
    void decorateImportedDocument();
    void scheduleOutlineRebuild();
    void rebuildOutline();
    void jumpToOutline(QListWidgetItem *item);
    /// 模式切换时的光标映射：去掉行首 Markdown 标记取片段
    QString plainishText(const QString &line) const;
    void moveSourceCaretNear(const QString &needle);
    void moveVisualCaretNear(const QString &needle);

    // ---- 双栏分屏同步 ----
    void splitVisualToSource();     ///< 可视文档 → 源码文本（防抖后调用）
    void splitSourceToVisual();     ///< 源码文本 → 可视文档（防抖后调用）
    void flushSplitSync();          ///< 模式切换前立即结算挂起的同步

    // ---- 标题标记（Muya/Typedown 式：# 是真实可编辑文本）----
    /// 光标块切换：旧块结算标记文本（解析级别并删除），新标题块注入 "#{n} "
    void syncActiveMarker();
    /// 把当前注入标记的块还原为渲染态（结算级别 → blockFormat，删除标记文本）
    void stripActiveHeadingMarker();
    /// 活动标题块内容变化：即时解析行首 # 序列 → 标题级别（Muya 输入规则）
    void restyleActiveHeading();
    /// 导出 Markdown 前：结算标记文本（导出后光标仍在块内则重新注入）
    void flushActiveBlockMarkers();
    /// 标题块样式（blockFormat 级别 + 内容加粗/相对字号），不含标记文本
    void applyHeadingStyle(const QTextBlock &b, int level);
    /// 在块首插入 "#{level} " 标记文本（# 着 .ag-gray 灰），光标自动映射
    void insertHeadingMarkerText(const QTextBlock &b, int level);
    /// 标记 # 字符的灰度格式（Muya .ag-gray：文字色 30%）
    QTextCharFormat markerGrayFormat(const QTextBlock &b, int level) const;
    /// 标记灰的正文色（随主题）
    static QColor markerTextColor();
    /// 当前已注入标记文本的块号（-1 = 无）
    int m_markerBlock = -1;
    /// 标记注入/结算期间的程序性文档变更（内部信号不当作编辑）
    bool m_markerDancing = false;

    // ---- 可视编辑命令（QTextCursor 操作）----
    QTextCursor visualCursor();
    void mergeFormatOnWordOrSelection(const QTextCharFormat &fmt);
    void clearFormatProperty(int key);              ///< 清除选区字符格式中的某属性
    void toggleInlineFormat(int propertyKey);       ///< 加粗/斜体/删除线/行内码（按属性开关）
    void applyHeading(int level);                   ///< level 0 = 正文
    void shiftHeading(int delta);
    void toggleList(QTextListFormat::Style style, bool task);
    void toggleTaskChecked();
    void toggleQuote();
    void toggleCodeBlock();
    void insertRuler();
    void insertTable();
    void insertLink();
    void insertImage();
    void clearInlineFormat();

    // ---- 源码命令（Markdown 文本变换）----
    void wrapSelection(const QString &prefix, const QString &suffix = QString());
    void toggleLinePrefix(const QString &prefix, bool ordered = false);
    void insertFenceSource();
    void insertLinkSource();
    void insertTableSource();
    void insertBlockSource(const QString &snippet);

    /// 把命令路由到当前模式的编辑器
    QMenu *makeMenu(const QString &title);
    /// 带页内快捷键的菜单动作（WidgetWithChildrenShortcut，挂在两个编辑器上）
    QAction *addEditorAction(QMenu *menu, const QString &text, const QKeySequence &shortcut);

    void updateFormatActions();
    void updateModeActions();
    void updateStatusCaret();
    void updateStatusCount();
    void updateFindTarget();       ///< 查找浮层目标跟随模式/焦点（双栏时取焦点编辑器）
    void markDirty();

    QMenuBar *m_menuBar = nullptr;
    QSplitter *m_splitter = nullptr;
    VisualEditor *m_visual = nullptr;       ///< 可视编辑（所见即所得）
    CodeEditor *m_source = nullptr;         ///< 源码编辑（高亮）
    MarkdownHighlighter *m_highlighter = nullptr;
    FindWidget *m_find = nullptr;
    QListWidget *m_outline = nullptr;
    QWidget *m_outlinePanel = nullptr;
    QWidget *m_statusBar = nullptr;
    QLabel *m_modeLabel = nullptr;
    QLabel *m_posLabel = nullptr;
    QLabel *m_countLabel = nullptr;

    QTimer *m_outlineTimer = nullptr;
    QTimer *m_splitSrcTimer = nullptr;      ///< 双栏：可视 → 源码 防抖
    QTimer *m_splitVisTimer = nullptr;      ///< 双栏：源码 → 可视 防抖
    Mode m_mode = Mode::Visual;
    bool m_dirty = false;
    bool m_updating = false;                ///< 程序性导入/导出期间为 true（不计入修改）

    QString m_filePath;

    // 菜单动作（需要动态勾选态的）
    QAction *m_actVisual = nullptr;
    QAction *m_actSplit = nullptr;
    QAction *m_actSource = nullptr;
    QAction *m_actRead = nullptr;
    QAction *m_actBold = nullptr;
    QAction *m_actItalic = nullptr;
    QAction *m_actStrike = nullptr;
    QAction *m_actInlineCode = nullptr;
    QAction *m_actQuote = nullptr;
    QAction *m_actBullet = nullptr;
    QAction *m_actOrdered = nullptr;
    QAction *m_actTask = nullptr;
    QAction *m_actCodeBlock = nullptr;
    QList<QAction *> m_headingActs;         ///< H1..H6（勾选态随光标）
    QAction *m_actBody = nullptr;
};

/// Markdown 语法高亮（源码模式）：标题/粗斜体/删除线/行内码/围栏代码块/引用/列表/链接/分隔线
class MarkdownHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT

public:
    explicit MarkdownHighlighter(QTextDocument *doc);

protected:
    void highlightBlock(const QString &text) override;
};

/// 链接输入对话框（Fluent ContentDialog，模态）
class LinkDialog : public FluentDialog
{
    Q_OBJECT

public:
    explicit LinkDialog(const QString &initial, QWidget *parent);
    QString url() const;

private:
    LineEdit *m_urlEdit = nullptr;
};

#endif // FLUENTOFFICE_MARKDOWNPAGE_H
