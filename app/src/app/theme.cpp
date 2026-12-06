#include "theme.h"

#include <QApplication>
#include <QEvent>
#include <QStyle>
#include <QColor>
#include <QFile>
#include <QRegularExpression>
#include <QSettings>
#include <QWidget>

#ifdef Q_OS_WIN
#include <dwmapi.h>
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#endif

namespace {

const char *kDefaultThemeColor = "#0078d4";   // Fluent 蓝（用户要求：默认蓝，不再用青绿）
const char *kLegacyDefaultThemeColor = "#009faa";   // 旧默认（青绿）：已存此值视为未设置

bool systemIsDark()
{
#ifdef Q_OS_WIN
    // 同原库 common/config.py: 读注册表 AppsUseLightTheme
    QSettings settings(QStringLiteral(
        "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"),
        QSettings::NativeFormat);
    return settings.value(QStringLiteral("AppsUseLightTheme"), 1).toInt() == 0;
#else
    return false;
#endif
}

} // namespace

Theme::Theme()
{
    loadSettings();
}

void Theme::loadSettings()
{
    QSettings settings(QStringLiteral("FluentOffice"), QStringLiteral("FluentOffice"));
    const QString mode = settings.value(QStringLiteral("theme/mode"), QStringLiteral("auto")).toString();
    if (mode == QStringLiteral("light"))
        m_mode = Mode::Light;
    else if (mode == QStringLiteral("dark"))
        m_mode = Mode::Dark;
    else
        m_mode = Mode::Auto;

    const QString color = settings.value(QStringLiteral("theme/color"), QString()).toString();
    // 旧版默认（青绿）已写进注册表的用户：视为未自定义，跟随新默认蓝
    if (QColor c(color); c.isValid() && color.compare(QLatin1String(kLegacyDefaultThemeColor),
                                                      Qt::CaseInsensitive) != 0)
        m_themeColor = c;
}

Theme *Theme::instance()
{
    static Theme inst;
    return &inst;
}

bool Theme::isDark() const
{
    switch (m_mode) {
    case Mode::Dark:  return true;
    case Mode::Light: return false;
    default:          return systemIsDark();
    }
}

void Theme::setMode(Mode mode)
{
    if (mode == m_mode)
        return;
    m_mode = mode;
    QSettings settings(QStringLiteral("FluentOffice"), QStringLiteral("FluentOffice"));
    settings.setValue(QStringLiteral("theme/mode"),
                      mode == Mode::Light ? QStringLiteral("light")
                    : mode == Mode::Dark  ? QStringLiteral("dark") : QStringLiteral("auto"));
    emit themeChanged();
}

QColor Theme::themeColor() const
{
    return m_themeColor;
}

void Theme::setThemeColor(const QColor &color)
{
    if (!color.isValid() || color == m_themeColor)
        return;
    m_themeColor = color;
    QSettings settings(QStringLiteral("FluentOffice"), QStringLiteral("FluentOffice"));
    settings.setValue(QStringLiteral("theme/color"), color.name(QColor::HexRgb));
    emit themeChanged();
}

void Theme::refreshAll(QApplication *app)
{
    // 1) 重设全局 qss + 调色板（新主题下的 light/dark 文件 + 新主题色变量）
    applyApplicationStyleSheet(app);
    // 2) 重新求值所有控件的样式并重绘（自绘控件在 paintEvent 里动态读 isDark）
    for (QWidget *w : app->allWidgets()) {
        w->style()->unpolish(w);
        w->style()->polish(w);
        w->update();
        // 已显示的顶层窗口：标题栏随主题切换
        if (w->isWindow() && w->isVisible() && w->windowHandle())
            applyNativeTitleBar(w);
    }
    // 注意：不再 emit themeChanged —— setMode/setThemeColor 已发过，
    // 重复发射会对打开中的对话框多次做 DWM 操作（设置框关闭卡死诱因之一）
}

QColor Theme::themeColor(ColorRole role) const
{
    // 移植自原库 style_sheet.py ThemeColor.color()：HSV 空间推导
    QColor color = themeColor();
    float h, s, v, a;
    color.getHsvF(&h, &s, &v, &a);

    if (isDark()) {
        s *= 0.84;
        v = 1;
        switch (role) {
        case ColorRole::Dark1:  v *= 0.9;  break;
        case ColorRole::Dark2:  s *= 0.977; v *= 0.82; break;
        case ColorRole::Dark3:  s *= 0.95;  v *= 0.7;  break;
        case ColorRole::Light1: s *= 0.92;  break;
        case ColorRole::Light2: s *= 0.78;  break;
        case ColorRole::Light3: s *= 0.65;  break;
        default: break;
        }
    } else {
        switch (role) {
        case ColorRole::Dark1:  v *= 0.75;  break;
        case ColorRole::Dark2:  s *= 1.05;  v *= 0.5;  break;
        case ColorRole::Dark3:  s *= 1.1;   v *= 0.4;  break;
        case ColorRole::Light1: v *= 1.05;  break;
        case ColorRole::Light2: s *= 0.75;  v *= 1.05; break;
        case ColorRole::Light3: s *= 0.65;  v *= 1.05; break;
        default: break;
        }
    }

    return QColor::fromHsvF(h, qMin(s, 1.0f), qMin(v, 1.0f), a);
}

QString Theme::readAll(const QString &resourcePath)
{
    QFile file(resourcePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(file.readAll());
}

QString Theme::renderQss(const QString &content) const
{
    QString qss = content;
    qss.replace(QStringLiteral("--FontFamilies"),
                QStringLiteral("'Microsoft YaHei UI', 'Microsoft YaHei'"));

    // --ThemeColorPrimary / Dark1-3 / Light1-3
    static const QRegularExpression pattern(QStringLiteral("--(ThemeColor(?:Primary|Dark[123]|Light[123]))\\b"));
    QRegularExpressionMatchIterator it = pattern.globalMatch(qss);
    while (it.hasNext()) {
        QRegularExpressionMatch m = it.next();
        const QString var = m.captured(0);          // 含 "--" 前缀，如 "--ThemeColorPrimary"
        const QString role = m.captured(1);         // 如 "ThemeColorPrimary"
        QColor c;
        if (role == QStringLiteral("ThemeColorPrimary"))
            c = themeColor(ColorRole::Primary);
        else if (role == QStringLiteral("ThemeColorDark1"))
            c = themeColor(ColorRole::Dark1);
        else if (role == QStringLiteral("ThemeColorDark2"))
            c = themeColor(ColorRole::Dark2);
        else if (role == QStringLiteral("ThemeColorDark3"))
            c = themeColor(ColorRole::Dark3);
        else if (role == QStringLiteral("ThemeColorLight1"))
            c = themeColor(ColorRole::Light1);
        else if (role == QStringLiteral("ThemeColorLight2"))
            c = themeColor(ColorRole::Light2);
        else
            c = themeColor(ColorRole::Light3);
        qss.replace(var, c.name(QColor::HexRgb));
    }
    return qss;
}

QString Theme::qss(const QString &name) const
{
    const QString dir = isDark() ? QStringLiteral("dark") : QStringLiteral("light");
    const QString path = QStringLiteral(":/qss/%1/%2.qss").arg(dir, name);
    return renderQss(readAll(path));
}

void Theme::applyWidgetStyleSheet(QWidget *widget, const QString &name) const
{
    widget->setStyleSheet(qss(name));
}

void Theme::applyApplicationStyleSheet(QApplication *app)
{
    // 与原库一致：button/line_edit/tool_tip 全局生效，tab_view 中 TabBar 规则全局命中；
    // dialog/check_box/spin_box 为 Fluent 对话框体系（移植自原库 dialog.qss 等）
    QString all;
    for (const QString &name : {QStringLiteral("button"), QStringLiteral("line_edit"),
                                QStringLiteral("tab_view"), QStringLiteral("tool_tip"),
                                QStringLiteral("dialog"), QStringLiteral("check_box"),
                                QStringLiteral("spin_box"), QStringLiteral("custom")}) {
        all += qss(name) + QLatin1Char('\n');
    }
    app->setStyleSheet(all);

    // 全局调色板：修复暗色模式下未被 qss 覆盖的控件文字发黑（QLabel/QRadioButton、
    // 原生 文件/字体/打印 对话框等）
    applyApplicationPalette(app);

    // 顶层窗口事件过滤：自动套 DWM 暗色标题栏（文件/字体/打印等原生对话框）
    if (!m_filterInstalled) {
        app->installEventFilter(this);
        m_filterInstalled = true;
    }
}

void Theme::applyApplicationPalette(QApplication *app)
{
    if (m_defaultPalette == QPalette())
        m_defaultPalette = app->palette();

    if (!isDark()) {
        app->setPalette(m_defaultPalette);
        return;
    }

    // WinUI 暗色调色板（同 dialog.qss / 原库暗色配色）
    const QColor window(0x27, 0x27, 0x27);
    const QColor base(0x20, 0x20, 0x20);
    const QColor card(0x2b, 0x2b, 0x2b);
    const QColor text(Qt::white);
    const QColor disabled(255, 255, 255, 92);

    QPalette pal;
    pal.setColor(QPalette::Window, window);
    pal.setColor(QPalette::WindowText, text);
    pal.setColor(QPalette::Base, base);
    pal.setColor(QPalette::AlternateBase, card);
    pal.setColor(QPalette::Text, text);
    pal.setColor(QPalette::PlaceholderText, QColor(255, 255, 255, 110));
    pal.setColor(QPalette::Button, card);
    pal.setColor(QPalette::ButtonText, text);
    pal.setColor(QPalette::BrightText, Qt::red);
    pal.setColor(QPalette::Highlight, themeColor(ColorRole::Primary));
    pal.setColor(QPalette::HighlightedText, Qt::white);
    pal.setColor(QPalette::ToolTipBase, card);
    pal.setColor(QPalette::ToolTipText, text);
    pal.setColor(QPalette::Light, QColor(255, 255, 255, 20));
    pal.setColor(QPalette::Midlight, QColor(255, 255, 255, 12));
    pal.setColor(QPalette::Dark, QColor(0, 0, 0, 60));
    pal.setColor(QPalette::Mid, QColor(0, 0, 0, 40));
    pal.setColor(QPalette::Shadow, QColor(0, 0, 0, 120));
    pal.setColor(QPalette::Disabled, QPalette::WindowText, disabled);
    pal.setColor(QPalette::Disabled, QPalette::Text, disabled);
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, disabled);
    app->setPalette(pal);
}

bool Theme::eventFilter(QObject *watched, QEvent *event)
{
    // 所有顶层窗口创建/显示时套用 DWM 暗色标题栏
    if (event->type() == QEvent::Show || event->type() == QEvent::WinIdChange) {
        if (auto *w = qobject_cast<QWidget *>(watched); w && w->isWindow() && w->windowHandle())
            applyNativeTitleBar(w);
    }
    return QObject::eventFilter(watched, event);
}

void Theme::applyNativeTitleBar(QWidget *window)
{
#ifdef Q_OS_WIN
    // 只处理有原生标题栏的窗口（Qt::Window/Qt::Dialog）。菜单、工具提示等
    // 弹窗没有标题栏；无边框/半透明窗口设置该属性还会干扰 DWM 合成
    //（如打开中的 FluentDialog：关闭后主窗口失去响应的诱因）
    const auto type = window->windowFlags() & Qt::WindowType_Mask;
    if (type != Qt::Window && type != Qt::Dialog)
        return;
    if (window->testAttribute(Qt::WA_TranslucentBackground))
        return;
    if (window->windowFlags() & Qt::FramelessWindowHint)
        return;
    if (!window->testAttribute(Qt::WA_DontShowOnScreen) && window->winId()) {
        const BOOL dark = isDark() ? TRUE : FALSE;
        const HWND hwnd = reinterpret_cast<HWND>(window->winId());
        // Win10 20H1+ / Win11: 属性 20；旧 build 回退 19
        if (DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE,
                                  &dark, sizeof(dark)) != S_OK)
            DwmSetWindowAttribute(hwnd, 19, &dark, sizeof(dark));
    }
#else
    Q_UNUSED(window)
#endif
}
