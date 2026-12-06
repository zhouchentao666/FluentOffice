#ifndef FLUENTOFFICE_TEXTEDITORPAGE_H
#define FLUENTOFFICE_TEXTEDITORPAGE_H

#include <QWidget>
#include <QTextDocument>

#include "../components/find_widget.h"
#include "../components/fluent_dialog.h"

class QPlainTextEdit;
class QMenuBar;
class QLabel;
class QPrinter;
class QLineEdit;
class QCheckBox;
class QSpinBox;

/**
 * 记事本式文本编辑页：
 *   菜单栏（文件/编辑/格式/查看/帮助）+ 编辑区 + 状态栏。
 * 支持：打开/保存/另存为、页面设置、打印、撤销/剪切/复制/粘贴/删除、
 *       查找/查找下一个/替换/转到、全选、时间日期(F5)、自动换行、字体、状态栏开关。
 * 仅 UTF-8 读写；字体只影响显示、不写入文件。
 */
class TextEditorPage : public QWidget
{
    Q_OBJECT

public:
    /// filePath 为空 = 新建（无标题）
    explicit TextEditorPage(const QString &filePath, QWidget *parent = nullptr);

    QString filePath() const { return m_filePath; }
    bool isModified() const;
    /// 标签页标题：文件名（未保存改动加 *），新建为“无标题”
    QString displayTitle() const;

    /// 打开右上角查找/替换浮层（VSCode 风格）
    void showFindWidget(FindWidget::Mode mode);

public slots:
    /// 保存（有路径直接写；无路径弹另存为）。返回是否保存成功
    bool saveOrAsk();
    /// 主题变化：重刷编辑区/状态栏配色
    void refreshTheme();

signals:
    /// 标题或修改状态变化（含 “*” 前缀逻辑），主窗口更新标签文本
    void tabTitleChanged(const QString &title);
    /// 另存为成功后路径变化
    void filePathChanged(const QString &path);

protected:
    void resizeEvent(QResizeEvent *e) override;

private:
    void buildMenus();
    void buildStatusBar();
    bool loadFile(const QString &path);
    bool writeFile(const QString &path);

    QMenuBar *m_menuBar = nullptr;
    QPlainTextEdit *m_editor = nullptr;
    QWidget *m_statusBar = nullptr;
    QLabel *m_posLabel = nullptr;
    QLabel *m_countLabel = nullptr;
    QLabel *m_encLabel = nullptr;

    QString m_filePath;
    QPrinter *m_printer = nullptr;

    // 查找/替换浮层（VSCode 风格，非模态）
    FindWidget *m_findWidget = nullptr;
    // 最近一次查找内容（供菜单“查找下一个”F3 使用）
    QString m_lastFind;

    friend class GoToDialog;

signals:
    /// 用户点击菜单“退出”：关闭当前标签（由主窗口处理）
    void closeRequested();
};

/// 转到行 对话框（Fluent ContentDialog，模态）
class GoToDialog : public FluentDialog
{
    Q_OBJECT

public:
    explicit GoToDialog(TextEditorPage *page);

private:
    TextEditorPage *m_page;
    QSpinBox *m_lineSpin = nullptr;
};

#endif // FLUENTOFFICE_TEXTEDITORPAGE_H
