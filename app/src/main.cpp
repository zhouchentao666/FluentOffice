#include <QApplication>
#include <QScreen>
#include <QTimer>

#include "app/theme.h"
#include "main_window.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // Fluent 默认字体（原库 font.py: "Microsoft YaHei UI", 9pt）
    QFont font(QStringLiteral("Microsoft YaHei UI"), 9);
    app.setFont(font);

    // 全局 qss：button / line_edit / tab_view / tool_tip / custom（随主题选择 light|dark）
    Theme::instance()->applyApplicationStyleSheet(&app);

    MainWindow window;
    window.show();

    // --tabs=N: 启动时预开 N 个文档标签（调试多标签布局）
    for (const QString &arg : app.arguments()) {
        if (arg.startsWith(QStringLiteral("--tabs="))) {
            bool ok = false;
            const int n = arg.mid(QStringLiteral("--tabs=").length()).toInt(&ok);
            if (ok)
                window.debugOpenTabs(n);
        }
        // --open=path: 启动时直接打开文件（与点击最近文件同路径，会记入最近文件）
        else if (arg.startsWith(QStringLiteral("--open="))) {
            const QString path = arg.mid(QStringLiteral("--open=").length());
            QTimer::singleShot(300, &window, [&window, path] { window.debugOpenFile(path); });
        }
    }

    // --click-recent[=N]: 稳定后模拟点击主页第 N 个最近文件（回归测试：真实打开 + 不闪退）
    int clickRecent = -1;
    for (const QString &arg : app.arguments()) {
        if (arg == QStringLiteral("--click-recent"))
            clickRecent = 0;
        else if (arg.startsWith(QStringLiteral("--click-recent=")))
            clickRecent = arg.mid(QStringLiteral("--click-recent=").length()).toInt();
    }
    if (clickRecent >= 0)
        QTimer::singleShot(700, &window, [&window, clickRecent] { window.debugClickRecent(clickRecent); });

    // --screenshot[=path]: 启动后自动截图退出（用于无人值守验证界面）
    QString shotPath;
    for (const QString &arg : app.arguments()) {
        if (arg == QStringLiteral("--screenshot"))
            shotPath = QStringLiteral("screenshot.png");
        else if (arg.startsWith(QStringLiteral("--screenshot=")))
            shotPath = arg.mid(QStringLiteral("--screenshot=").length());
    }
    // --screenshot-delay=ms: 截图等待时长（覆盖默认值；验证异步渲染完成后状态）
    int shotExtraDelay = 0;
    for (const QString &arg : app.arguments()) {
        if (arg.startsWith(QStringLiteral("--screenshot-delay=")))
            shotExtraDelay = arg.mid(QStringLiteral("--screenshot-delay=").length()).toInt();
    }

    // --debug-dialog=name: 启动后弹出对话框/浮层再截图（settings/find/replace/goto）
    QString dialogName;
    for (const QString &arg : app.arguments()) {
        if (arg.startsWith(QStringLiteral("--debug-dialog=")))
            dialogName = arg.mid(QStringLiteral("--debug-dialog=").length());
    }
    if (!dialogName.isEmpty())
        QTimer::singleShot(500, &window, [&window, dialogName] { window.debugShowDialog(dialogName); });

    // --debug-mdmode=visual|source|read: 启动后把 Markdown 页切到指定模式（回归截图）
    QString mdMode;
    for (const QString &arg : app.arguments()) {
        if (arg.startsWith(QStringLiteral("--debug-mdmode=")))
            mdMode = arg.mid(QStringLiteral("--debug-mdmode=").length());
    }
    if (!mdMode.isEmpty())
        QTimer::singleShot(600, &window, [&window, mdMode] { window.debugMarkdownMode(mdMode); });

    // --debug-open=<path>: 启动后以编程方式打开文件（回归：PDF/文档页冒烟）
    for (const QString &arg : app.arguments()) {
        if (arg.startsWith(QStringLiteral("--debug-open="))) {
            const QString path = arg.mid(QStringLiteral("--debug-open=").length());
            QTimer::singleShot(600, &window, [&window, path] { window.debugOpenFile(path); });
        }
    }

    // --debug-mdcmd=name: 启动后对 Markdown 页执行一条格式命令（bold/heading/list/...）
    QString mdCmd;
    for (const QString &arg : app.arguments()) {
        if (arg.startsWith(QStringLiteral("--debug-mdcmd=")))
            mdCmd = arg.mid(QStringLiteral("--debug-mdcmd=").length());
    }
    if (!mdCmd.isEmpty())
        QTimer::singleShot(700, &window, [&window, mdCmd] { window.debugMarkdownCommand(mdCmd); });

    if (!shotPath.isEmpty()) {
        const int delay = (clickRecent >= 0 || !mdMode.isEmpty() || !mdCmd.isEmpty()) ? 1600 : (dialogName.isEmpty() ? 900 : 1600);
        QTimer::singleShot(delay + shotExtraDelay, &window, [&window, shotPath] {
            // 优先截取当前模态对话框（FluentDialog 是独立顶层窗口）
            if (QWidget *dlg = QApplication::activeModalWidget())
                dlg->grab().save(shotPath);
            else
                window.grab().save(shotPath);
            QApplication::quit();
        });
    }

    return app.exec();
}
