#ifndef FLUENTOFFICE_MAINWINDOW_H
#define FLUENTOFFICE_MAINWINDOW_H

#include <QMainWindow>

#include "pages/home_page.h"
#include "components/frameless_window.h"

class QStackedWidget;
class QLabel;
class QToolButton;
class TabBar;
class HomePage;
class DocumentPage;
class TextEditorPage;
class MarkdownPage;
class PdfPage;
class TitleBar;
class WindowButton;
class TransparentToolButton;

/**
 * WPS 式主窗口（无边框）：
 *   标题栏 = logo + 多标签栏 + 新建/设置按钮 + 最小化/最大化/关闭
 *   内容   = QStackedWidget（首页 / 各文档页）
 * 无原生标题栏，标签栏即标题栏；系统动画/Snap/圆角由 FramelessWindow 保留。
 */
class MainWindow : public FramelessWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    /// 调试：预开 N 个文档标签
    void debugOpenTabs(int n) { for (int i = 0; i < n; ++i) addDocumentTab(HomePage::DocType::Document); }

    /// 调试/回归测试：模拟点击主页第 index 个最近文件（验证真实打开且不闪退）
    void debugClickRecent(int index);
    /// 调试/回归测试：以编程方式打开文件（等同点击最近文件）
    void debugOpenFile(const QString &path) { addFileTab(path); }
    /// 调试：打开对话框供截图（settings / find / replace / goto）
    void debugShowDialog(const QString &name);
    /// 调试：把当前 Markdown 页切到指定模式（visual / source / read），供回归截图
    void debugMarkdownMode(const QString &mode);
    /// 调试：对当前 Markdown 页执行一条格式命令（冒烟测试）
    void debugMarkdownCommand(const QString &name);

private slots:
    /// 点击 “+”：弹出新建/打开菜单
    void onAddTabRequested();
    /// 弹出文件对话框并打开
    void onOpenFileRequested();
    /// 关闭指定标签
    void onCloseTabRequested(int index);

private:
    void addDocumentTab(HomePage::DocType type);
    void addFileTab(const QString &path);
    bool isTextFile(const QString &path) const;
    bool isMarkdownFile(const QString &path) const;
    bool isPdfFile(const QString &path) const;
    void connectEditorSignals(TextEditorPage *editor, const QString &routeKey);
    void connectMarkdownSignals(MarkdownPage *editor, const QString &routeKey);
    void connectPdfSignals(PdfPage *page, const QString &routeKey);
    QWidget *createTopBar();
    void refreshTheme();

    bool isInTitleBarDragArea(const QPoint &localPos) const override;
    bool isInMaximizeButtonArea(const QPoint &localPos) const override;
    void onMaximizeChanged(bool maximized) override;

    TitleBar *m_titleBar = nullptr;
    QLabel *m_logo = nullptr;
    TransparentToolButton *m_settingButton = nullptr;
    TabBar *m_tabBar = nullptr;
    QStackedWidget *m_stack = nullptr;
    HomePage *m_homePage = nullptr;
    int m_documentCounter = 0;

    static const QString kHomeRouteKey;
};

#endif // FLUENTOFFICE_MAINWINDOW_H
