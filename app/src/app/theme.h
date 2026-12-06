#ifndef FLUENTOFFICE_THEME_H
#define FLUENTOFFICE_THEME_H

#include <QObject>
#include <QColor>
#include <QPalette>
#include <QString>

/**
 * Fluent 主题（亮/暗）与主题色管理。
 *
 * 配色规则移植自 PyQt-Fluent-Widgets:
 *   - 默认主题色 #0078d4 (Fluent 蓝)
 *   - ThemeColorLight1~3 / ThemeColorDark1~3 的 HSV 推导公式
 *     (common/style_sheet.py ThemeColor.color)
 *   - qss 文件原样拷贝自 _rc/qss/{light,dark}/，
 *     其中的 --ThemeColorXxx / --FontFamilies 变量在加载时替换。
 */
class Theme : public QObject
{
    Q_OBJECT

public:
    enum class ColorRole {
        Primary,   // ThemeColorPrimary
        Dark1,     // ThemeColorDark1
        Dark2,
        Dark3,
        Light1,
        Light2,
        Light3,
    };

    /// 主题模式（持久化）
    enum class Mode { Auto, Light, Dark };

    static Theme *instance();

    /// 系统是否为暗色主题（读取 Windows 注册表 AppsUseLightTheme）
    bool isDark() const;

    /// 当前主题模式
    Mode mode() const { return m_mode; }
    void setMode(Mode mode);          ///< 持久化 + 发 themeChanged

    /// 主题色（持久化；默认 #0078d4 Fluent 蓝）
    QColor themeColor() const;
    void setThemeColor(const QColor &color);   ///< 持久化 + 发 themeChanged

    /// 主题变化后调用：重设全局 qss、repolish 所有控件并重绘
    void refreshAll(class QApplication *app);

    /// 按原库公式推导主题色变体
    QColor themeColor(ColorRole role) const;

    /// 加载并渲染 qss（替换 --ThemeColorXxx、--FontFamilies 变量）
    QString qss(const QString &name) const;

    /// 把某个控件的样式设为指定 qss（类名需与 qss 选择器一致）
    void applyWidgetStyleSheet(QWidget *widget, const QString &name) const;

    /// 应用启动时全局加载一次所有 qss（同时应用全局调色板）
    void applyApplicationStyleSheet(class QApplication *app);

    /// 全局事件过滤：给所有顶层窗口（含原生 文件/字体/打印 对话框）
    /// 设置 DWM 暗色标题栏，修复暗色主题下对话框标题栏发白
    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void themeChanged();

private:
    Theme();
    void loadSettings();

    void applyApplicationPalette(class QApplication *app);
    void applyNativeTitleBar(class QWidget *window);

    Mode m_mode = Mode::Auto;
    QColor m_themeColor{0x00, 0x78, 0xd4};
    QPalette m_defaultPalette;   ///< 亮色主题恢复用（启动时捕获）
    bool m_filterInstalled = false;

    QString renderQss(const QString &content) const;
    static QString readAll(const QString &resourcePath);
};

#endif // FLUENTOFFICE_THEME_H
