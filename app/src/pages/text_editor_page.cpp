#include "text_editor_page.h"

#include <QPlainTextEdit>
#include "../components/fluent_menu.h"
#include <QTextBlock>
#include <QMenuBar>
#include <QMenu>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QFileDialog>
#include <QFontDialog>
#include <QMessageBox>
#include <QDateTime>
#include <QTextStream>
#include <QFile>
#include <QFileInfo>
#include <QPrinter>
#include <QPrintDialog>
#include <QPageSetupDialog>
#include <QPushButton>
#include <QCheckBox>
#include <QSpinBox>
#include <QKeyEvent>
#include <QSettings>

#include "../app/theme.h"
#include "../app/recent_files.h"
#include "../components/buttons.h"
#include "../components/code_editor.h"
#include "../components/find_widget.h"
#include "../components/fluent_dialog.h"
#include "../components/search_line_edit.h"

namespace {

// ---- 编辑器偏好（跨标签、跨会话持久化：行号 / 自动换行）----
constexpr const char *kKeyLineNumbers = "editor/lineNumbers";
constexpr const char *kKeyWordWrap = "editor/wordWrap";

bool editorLineNumbersOn()
{
    QSettings s(QStringLiteral("FluentOffice"), QStringLiteral("FluentOffice"));
    return s.value(QLatin1String(kKeyLineNumbers), true).toBool();
}

bool editorWordWrapOn()
{
    QSettings s(QStringLiteral("FluentOffice"), QStringLiteral("FluentOffice"));
    return s.value(QLatin1String(kKeyWordWrap), true).toBool();
}

/// 应用自动换行；开启时横向滚动栏永不出现
void setEditorWordWrap(QPlainTextEdit *editor, bool on)
{
    editor->setWordWrapMode(on ? QTextOption::WordWrap : QTextOption::NoWrap);
    editor->setLineWrapMode(on ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
    editor->setHorizontalScrollBarPolicy(on ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
}

QPlainTextEdit *createEditor()
{
    auto *editor = new CodeEditor;
    // 行号 / 自动换行按持久化设置（默认开）
    editor->setLineNumbersVisible(editorLineNumbersOn());
    setEditorWordWrap(editor, editorWordWrapOn());
    const bool dark = Theme::instance()->isDark();
    editor->setStyleSheet(dark ? QStringLiteral(
        "QPlainTextEdit { background-color: #202020; color: #ffffff; border: none;"
        " selection-background-color: %1; }")
        .arg(Theme::instance()->themeColor().name(QColor::HexRgb))
        : QStringLiteral(
        "QPlainTextEdit { background-color: white; color: #1a1a1a; border: none;"
        " selection-background-color: %1; }")
        .arg(Theme::instance()->themeColor().name(QColor::HexRgb)));
    QFont font(QStringLiteral("Consolas"), 11);
    editor->setFont(font);
    editor->setTabStopDistance(4 * QFontMetricsF(editor->font()).horizontalAdvance(u' '));
    return editor;
}

} // namespace

// ============================ TextEditorPage ============================

TextEditorPage::TextEditorPage(const QString &filePath, QWidget *parent)
    : QWidget(parent), m_filePath(filePath)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_menuBar = new QMenuBar(this);
    m_menuBar->setStyleSheet(QStringLiteral("font-size: 13px;"));
    layout->addWidget(m_menuBar);

    m_editor = createEditor();
    layout->addWidget(m_editor, 1);

    buildStatusBar();
    layout->addWidget(m_statusBar);

    // 查找/替换浮层（VSCode 风格，右上角）
    m_findWidget = new FindWidget(m_editor, this);

    buildMenus();

    // 内容变化 -> 状态栏字符数与标签标题（未保存 * 标记）
    connect(m_editor, &QPlainTextEdit::textChanged, this, [this] {
        m_countLabel->setText(tr("%1 个字符").arg(m_editor->document()->characterCount() - 1));
        emit tabTitleChanged(displayTitle());
    });
    connect(m_editor, &QPlainTextEdit::cursorPositionChanged, this, [this] {
        const QTextCursor c = m_editor->textCursor();
        m_posLabel->setText(tr("Ln %1，Col %2").arg(c.blockNumber() + 1).arg(c.columnNumber() + 1));
        m_countLabel->setText(tr("%1 个字符").arg(m_editor->document()->characterCount() - 1));
    });

    if (!m_filePath.isEmpty())
        loadFile(m_filePath);

    connect(Theme::instance(), &Theme::themeChanged, this, &TextEditorPage::refreshTheme);

    emit tabTitleChanged(displayTitle());
}

void TextEditorPage::showFindWidget(FindWidget::Mode mode)
{
    m_findWidget->open(mode);
}

void TextEditorPage::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    if (m_findWidget && m_findWidget->isVisible())
        m_findWidget->snapToTopRight();
}

void TextEditorPage::refreshTheme()
{
    const bool dark = Theme::instance()->isDark();
    // 编辑区
    m_editor->setStyleSheet(dark ? QStringLiteral(
        "QPlainTextEdit { background-color: #202020; color: #ffffff; border: none;"
        " selection-background-color: %1; }")
        .arg(Theme::instance()->themeColor().name(QColor::HexRgb))
        : QStringLiteral(
        "QPlainTextEdit { background-color: white; color: #1a1a1a; border: none;"
        " selection-background-color: %1; }")
        .arg(Theme::instance()->themeColor().name(QColor::HexRgb)));
    // 状态栏
    m_statusBar->setStyleSheet(QStringLiteral(
        "background-color: %1; border-top: 1px solid %2;")
        .arg(dark ? QStringLiteral("#272727") : QStringLiteral("#f3f3f3"),
             dark ? QStringLiteral("rgba(255,255,255,20)") : QStringLiteral("rgba(0,0,0,15)")));
    const QString labelColor = dark ? QStringLiteral("rgba(255,255,255,150)")
                                    : QStringLiteral("rgba(0,0,0,120)");
    for (QLabel *l : {m_posLabel, m_countLabel, m_encLabel})
        l->setStyleSheet(QStringLiteral("color: %1; font-size: 12px; background: transparent;").arg(labelColor));
    // 行号区
    if (auto *ce = qobject_cast<CodeEditor *>(m_editor))
        ce->repaintLineNumberArea();   // 触发重绘（行号颜色在 paint 中动态读取）
}

void TextEditorPage::buildStatusBar()
{
    m_statusBar = new QWidget(this);
    m_statusBar->setFixedHeight(26);
    m_statusBar->setStyleSheet(QStringLiteral(
        "background-color: %1; border-top: 1px solid %2;")
        .arg(Theme::instance()->isDark() ? QStringLiteral("#272727") : QStringLiteral("#f3f3f3"),
             Theme::instance()->isDark() ? QStringLiteral("rgba(255,255,255,20)")
                                         : QStringLiteral("rgba(0,0,0,15)")));

    const QString labelColor = Theme::instance()->isDark()
        ? QStringLiteral("rgba(255,255,255,150)") : QStringLiteral("rgba(0,0,0,120)");

    m_posLabel = new QLabel(tr("Ln 1，Col 1"), m_statusBar);
    m_countLabel = new QLabel(tr("0 个字符"), m_statusBar);
    m_encLabel = new QLabel(QStringLiteral("100%  |  UTF-8"), m_statusBar);

    auto *layout = new QHBoxLayout(m_statusBar);
    layout->setContentsMargins(12, 0, 12, 0);
    for (QLabel *l : {m_posLabel, m_countLabel}) {
        l->setStyleSheet(QStringLiteral("color: %1; font-size: 12px; background: transparent;").arg(labelColor));
        layout->addWidget(l);
    }
    layout->addStretch(1);
    m_encLabel->setStyleSheet(QStringLiteral("color: %1; font-size: 12px; background: transparent;").arg(labelColor));
    layout->addWidget(m_encLabel);
}

/// 辅助：创建带快捷键的 action（快捷键仅编辑区聚焦时生效）
namespace {

QAction *makeAction(QMenu *menu, const QString &text, const QKeySequence &shortcut,
                    QPlainTextEdit *editor)
{
    QAction *act = menu->addAction(text);
    if (!shortcut.isEmpty()) {
        act->setShortcut(shortcut);
        act->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        editor->addAction(act);       // 只在当前编辑页内生效，避免多标签冲突
    }
    return act;
}

} // namespace

void TextEditorPage::buildMenus()
{
    auto translucent = [](QMenu *m) {
        return m;   // FluentMenu 自带样式（面板/条目自绘）
    };

    // ---------------- 文件(F) ----------------
    QMenu *fileMenu = translucent(new FluentMenu(tr("文件(&F)"), this));
    connect(makeAction(fileMenu, tr("新建(&N)"), QKeySequence::New, m_editor),
            &QAction::triggered, this, [this] {
        m_filePath.clear();
        m_editor->clear();
        m_editor->document()->setModified(false);
        emit tabTitleChanged(displayTitle());
    });
    connect(makeAction(fileMenu, tr("打开(&O)..."), QKeySequence::Open, m_editor),
            &QAction::triggered, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("打开"), QString(),
            tr("文本文档 (*.txt *.log *.ini *.cfg *.json *.xml *.html *.css *.js *.py *.cpp *.h);;所有文件 (*)"));
        if (!path.isEmpty())
            loadFile(path);
    });
    connect(makeAction(fileMenu, tr("保存(&S)"), QKeySequence::Save, m_editor),
            &QAction::triggered, this, [this] {
        if (m_filePath.isEmpty())
            writeFile(QString());
        else
            writeFile(m_filePath);
    });
    connect(makeAction(fileMenu, tr("另存为(&A)..."), QKeySequence::SaveAs, m_editor),
            &QAction::triggered, this, [this] { writeFile(QString()); });
    fileMenu->addSeparator();
    connect(makeAction(fileMenu, tr("页面设置(&U)..."), QKeySequence(), m_editor),
            &QAction::triggered, this, [this] {
        if (!m_printer)
            m_printer = new QPrinter(QPrinter::HighResolution);
        QPageSetupDialog dlg(m_printer, this);
        dlg.exec();
    });
    connect(makeAction(fileMenu, tr("打印(&P)..."), QKeySequence::Print, m_editor),
            &QAction::triggered, this, [this] {
        if (!m_printer)
            m_printer = new QPrinter(QPrinter::HighResolution);
        QPrintDialog dlg(m_printer, this);
        if (dlg.exec() == QDialog::Accepted)
            m_editor->print(m_printer);
    });
    fileMenu->addSeparator();
    connect(makeAction(fileMenu, tr("退出(&X)"), QKeySequence(), m_editor),
            &QAction::triggered, this, &TextEditorPage::closeRequested);
    m_menuBar->addMenu(fileMenu);

    // ---------------- 编辑(E) ----------------
    QMenu *editMenu = translucent(new FluentMenu(tr("编辑(&E)"), this));
    connect(makeAction(editMenu, tr("撤销(&U)"), QKeySequence::Undo, m_editor),
            &QAction::triggered, m_editor, &QPlainTextEdit::undo);
    connect(makeAction(editMenu, tr("重做(&R)"), QKeySequence::Redo, m_editor),
            &QAction::triggered, m_editor, &QPlainTextEdit::redo);
    editMenu->addSeparator();
    connect(makeAction(editMenu, tr("剪切(&T)"), QKeySequence::Cut, m_editor),
            &QAction::triggered, m_editor, &QPlainTextEdit::cut);
    connect(makeAction(editMenu, tr("复制(&C)"), QKeySequence::Copy, m_editor),
            &QAction::triggered, m_editor, &QPlainTextEdit::copy);
    connect(makeAction(editMenu, tr("粘贴(&P)"), QKeySequence::Paste, m_editor),
            &QAction::triggered, m_editor, &QPlainTextEdit::paste);
    connect(makeAction(editMenu, tr("删除(&L)"), QKeySequence::Delete, m_editor),
            &QAction::triggered, m_editor, [this] { m_editor->textCursor().deleteChar(); });
    editMenu->addSeparator();
    connect(makeAction(editMenu, tr("查找(&F)..."), QKeySequence::Find, m_editor),
            &QAction::triggered, this, [this] {
        showFindWidget(FindWidget::Mode::Find);
    });
    connect(makeAction(editMenu, tr("查找下一个(&N)"), QKeySequence("F3"), m_editor),
            &QAction::triggered, this, [this] {
        // 浮层打开时同步最新查找词
        if (m_findWidget && !m_findWidget->isHidden() && !m_findWidget->searchText().isEmpty())
            m_lastFind = m_findWidget->searchText();
        if (!m_lastFind.isEmpty()) {
            QTextDocument::FindFlags flags;
            QTextCursor cur = m_editor->textCursor();
            QTextCursor found = m_editor->document()->find(m_lastFind, cur, flags);
            if (found.isNull())   // 到文件尾，从头再找
                found = m_editor->document()->find(m_lastFind, 0, flags);
            if (!found.isNull())
                m_editor->setTextCursor(found);
        }
    });
    connect(makeAction(editMenu, tr("替换(&R)..."), QKeySequence::Replace, m_editor),
            &QAction::triggered, this, [this] {
        showFindWidget(FindWidget::Mode::Replace);
    });
    connect(makeAction(editMenu, tr("转到(&G)..."), QKeySequence("Ctrl+G"), m_editor),
            &QAction::triggered, this, [this] {
        GoToDialog dlg(this);
        dlg.exec();
    });
    editMenu->addSeparator();
    connect(makeAction(editMenu, tr("全选(&A)"), QKeySequence::SelectAll, m_editor),
            &QAction::triggered, m_editor, &QPlainTextEdit::selectAll);
    connect(makeAction(editMenu, tr("时间/日期(&D)"), QKeySequence("F5"), m_editor),
            &QAction::triggered, m_editor, [this] {
        // 同记事本格式：10:58 2026/12/6
        m_editor->insertPlainText(QDateTime::currentDateTime().toString("hh:mm yyyy/M/d"));
    });
    m_menuBar->addMenu(editMenu);

    // ---------------- 格式(O) ----------------
    QMenu *formatMenu = translucent(new FluentMenu(tr("格式(&O)"), this));
    QAction *wrapAct = makeAction(formatMenu, tr("自动换行(&W)"), QKeySequence(), m_editor);
    wrapAct->setCheckable(true);
    wrapAct->setChecked(editorWordWrapOn());
    connect(wrapAct, &QAction::toggled, m_editor, [this](bool on) {
        setEditorWordWrap(m_editor, on);
        // 持久化：新开的编辑标签沿用该设置
        QSettings s(QStringLiteral("FluentOffice"), QStringLiteral("FluentOffice"));
        s.setValue(QLatin1String(kKeyWordWrap), on);
    });
    formatMenu->addSeparator();
    connect(makeAction(formatMenu, tr("字体(&F)..."), QKeySequence(), m_editor),
            &QAction::triggered, m_editor, [this] {
        bool ok = false;
        const QFont font = QFontDialog::getFont(&ok, m_editor->font(), this, tr("字体"));
        if (ok)
            m_editor->setFont(font);   // 仅影响显示，不写入文件
    });
    m_menuBar->addMenu(formatMenu);

    // ---------------- 查看(V) ----------------
    QMenu *viewMenu = translucent(new FluentMenu(tr("查看(&V)"), this));
    // 自动换行：与格式菜单共享同一 action，状态互相同步
    viewMenu->addAction(wrapAct);
    QAction *lineNumAct = makeAction(viewMenu, tr("显示行号(&L)"), QKeySequence(), m_editor);
    lineNumAct->setCheckable(true);
    lineNumAct->setChecked(editorLineNumbersOn());
    connect(lineNumAct, &QAction::toggled, m_editor, [this](bool on) {
        if (auto *ce = qobject_cast<CodeEditor *>(m_editor))
            ce->setLineNumbersVisible(on);
        // 持久化：新开的编辑标签沿用该设置
        QSettings s(QStringLiteral("FluentOffice"), QStringLiteral("FluentOffice"));
        s.setValue(QLatin1String(kKeyLineNumbers), on);
    });
    QAction *statusAct = makeAction(viewMenu, tr("状态栏(&S)"), QKeySequence(), m_editor);
    statusAct->setCheckable(true);
    statusAct->setChecked(true);
    connect(statusAct, &QAction::toggled, m_statusBar, &QWidget::setVisible);
    m_menuBar->addMenu(viewMenu);

    // ---------------- 帮助(H) ----------------
    QMenu *helpMenu = translucent(new FluentMenu(tr("帮助(&H)"), this));
    connect(makeAction(helpMenu, tr("查看帮助(&V)"), QKeySequence(), m_editor),
            &QAction::triggered, this, [this] {
        FluentMessageBox::information(this, tr("帮助"),
                                      tr("FluentOffice 文本编辑器\n\n"
                                         "· 保存 Ctrl+S，查找 Ctrl+F，替换 Ctrl+H，转到 Ctrl+G\n"
                                         "· F5 插入时间/日期，F3 查找下一个\n"
                                         "· 文件以 UTF-8 编码读写；字体设置只影响显示"),
                                      tr("确定"), QString());
    });
    m_menuBar->addMenu(helpMenu);
}

QString TextEditorPage::displayTitle() const
{
    QString name = m_filePath.isEmpty() ? tr("无标题") : QFileInfo(m_filePath).fileName();
    if (isModified())
        name += QStringLiteral(" *");
    return name;
}

bool TextEditorPage::isModified() const
{
    return m_editor->document()->isModified();
}

bool TextEditorPage::saveOrAsk()
{
    return m_filePath.isEmpty() ? writeFile(QString()) : writeFile(m_filePath);
}

bool TextEditorPage::loadFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        FluentMessageBox::warning(this, tr("打开失败"), tr("无法打开文件：\n%1").arg(path),
                                  tr("确定"), QString());
        return false;
    }
    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);
    m_editor->setPlainText(in.readAll());
    m_editor->document()->setModified(false);
    m_filePath = path;
    RecentFiles::instance()->add(path);          // 记入最近文件
    emit filePathChanged(path);
    emit tabTitleChanged(displayTitle());
    return true;
}

bool TextEditorPage::writeFile(const QString &path)
{
    QString target = path;
    if (target.isEmpty()) {
        target = QFileDialog::getSaveFileName(
            this, tr("另存为"), m_filePath.isEmpty() ? tr("无标题.txt") : m_filePath,
            tr("文本文档 (*.txt);;Markdown (*.md);;所有文件 (*)"));
        if (target.isEmpty())
            return false;
    }

    QFile file(target);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        FluentMessageBox::warning(this, tr("保存失败"), tr("无法写入文件：\n%1").arg(target),
                                  tr("确定"), QString());
        return false;
    }
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << m_editor->toPlainText();
    file.close();

    m_editor->document()->setModified(false);
    m_filePath = target;
    RecentFiles::instance()->add(target);        // 记入最近文件
    emit filePathChanged(target);
    emit tabTitleChanged(displayTitle());
    return true;
}

// ============================ GoToDialog ============================

GoToDialog::GoToDialog(TextEditorPage *page)
    : FluentDialog(page), m_page(page)
{
    setCardWidth(380);
    setTitle(tr("转到"));

    m_lineSpin = new SpinBox(this);
    m_lineSpin->setRange(1, qMax(1, page->m_editor->document()->blockCount()));
    m_lineSpin->setMinimumWidth(180);

    auto *form = new QFormLayout;
    form->setSpacing(12);
    form->addRow(tr("行号(&L)："), m_lineSpin);
    contentLayout()->addLayout(form);

    auto *okBtn = addButton(tr("转到(&G)"), true);
    auto *cancelBtn = addButton(tr("取消"), false);
    connect(okBtn, &QPushButton::clicked, this, [this] {
        const int line = m_lineSpin->value() - 1;
        const QTextBlock block = m_page->m_editor->document()->findBlockByNumber(line);
        if (block.isValid()) {
            QTextCursor cursor(block);
            cursor.movePosition(QTextCursor::EndOfBlock);
            m_page->m_editor->setTextCursor(cursor);
            m_page->m_editor->centerCursor();
        }
        accept();
    });
    connect(cancelBtn, &QPushButton::clicked, this, &FluentDialog::reject);
}
