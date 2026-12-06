#include "settings_dialog.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QApplication>

#include "../app/theme.h"
#include "buttons.h"

namespace {

/// Fluent 常用主题色色板
const QColor kPalette[] = {
    QColor(0x00, 0x78, 0xd4),   // 蓝
    QColor(0x00, 0x9f, 0xaa),   // 青（默认）
    QColor(0x03, 0x83, 0x87),   // 墨青
    QColor(0x10, 0x7c, 0x10),   // 绿
    QColor(0x49, 0x82, 0x05),   // 草绿
    QColor(0xff, 0x8c, 0x00),   // 橙
    QColor(0xc4, 0x2b, 0x1c),   // 红
    QColor(0xe3, 0x00, 0x8c),   // 桃红
    QColor(0x87, 0x64, 0xb8),   // 紫
    QColor(0x51, 0x51, 0x51),   // 灰
};

/// 圆形色块按钮（选中带描边）
class ColorSwatch : public QPushButton
{
public:
    ColorSwatch(const QColor &color, QWidget *parent = nullptr)
        : QPushButton(parent), m_color(color)
    {
        setFixedSize(30, 30);
        setCursor(Qt::PointingHandCursor);
        setCheckable(true);
        refreshChecked(false);
    }

    void refreshChecked(bool checked)
    {
        const QString border = checked ? QStringLiteral("border: 2px solid %1;").arg(
            Theme::instance()->isDark() ? QStringLiteral("#ffffff") : QStringLiteral("#1a1a1a"))
            : QStringLiteral("border: 1px solid rgba(0,0,0,0.1);");
        setStyleSheet(QStringLiteral(
            "QPushButton { background-color: %1; border-radius: 15px; %2 }"
            "QPushButton:hover { border-width: 2px; }")
            .arg(m_color.name(QColor::HexRgb), border));
    }

private:
    QColor m_color;
};

} // namespace

SettingsDialog::SettingsDialog(QWidget *parent)
    : FluentDialog(parent)
{
    setCardWidth(480);
    setTitle(tr("设置"));
    setCloseButtonVisible(true);

    auto *lay = contentLayout();
    lay->setSpacing(16);
    lay->addWidget(buildThemeGroup());
    lay->addWidget(buildColorGroup());

    // 主题切换时：色块描边随亮/暗重画（其余样式由全局 qss repolish 处理）
    connect(Theme::instance(), &Theme::themeChanged, this, &SettingsDialog::refreshTheme);
}

void SettingsDialog::refreshTheme()
{
    for (QWidget *w : m_swatches) {
        if (auto *s = dynamic_cast<ColorSwatch *>(w))
            s->refreshChecked(s->isChecked());
    }
}

QWidget *SettingsDialog::buildThemeGroup()
{
    auto *box = new QWidget(centerWidget());
    box->setStyleSheet(QStringLiteral("background: transparent;"));
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    auto *title = new QLabel(tr("主题"), box);
    title->setObjectName(QStringLiteral("contentLabel"));
    title->setStyleSheet(QStringLiteral("font-size: 14px; font-weight: 600;"));

    const Theme *theme = Theme::instance();
    m_autoRadio  = new RadioButton(tr("跟随系统"), box);
    m_lightRadio = new RadioButton(tr("亮色"), box);
    m_darkRadio  = new RadioButton(tr("暗色"), box);

    switch (theme->mode()) {
    case Theme::Mode::Light: m_lightRadio->setChecked(true); break;
    case Theme::Mode::Dark:  m_darkRadio->setChecked(true);  break;
    default:                 m_autoRadio->setChecked(true);  break;
    }

    v->addWidget(title);
    v->addWidget(m_autoRadio);
    v->addWidget(m_lightRadio);
    v->addWidget(m_darkRadio);

    auto apply = [this] {
        if (m_autoRadio->isChecked())
            Theme::instance()->setMode(Theme::Mode::Auto);
        else if (m_lightRadio->isChecked())
            Theme::instance()->setMode(Theme::Mode::Light);
        else
            Theme::instance()->setMode(Theme::Mode::Dark);
        Theme::instance()->refreshAll(qApp);
    };
    connect(m_autoRadio,  &QRadioButton::toggled, this, apply);
    connect(m_lightRadio, &QRadioButton::toggled, this, apply);
    connect(m_darkRadio,  &QRadioButton::toggled, this, apply);
    return box;
}

QWidget *SettingsDialog::buildColorGroup()
{
    auto *box = new QWidget(centerWidget());
    box->setStyleSheet(QStringLiteral("background: transparent;"));
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);

    auto *title = new QLabel(tr("主题色"), box);
    title->setObjectName(QStringLiteral("contentLabel"));
    title->setStyleSheet(QStringLiteral("font-size: 14px; font-weight: 600;"));

    auto *row = new QHBoxLayout;
    row->setSpacing(8);
    const QColor current = Theme::instance()->themeColor();

    for (const QColor &c : kPalette) {
        auto *swatch = new ColorSwatch(c, box);
        swatch->setChecked(c == current);
        swatch->refreshChecked(c == current);
        m_swatches.append(swatch);
        connect(swatch, &QPushButton::clicked, this, [this, swatch, c] {
            Theme::instance()->setThemeColor(c);
            for (QWidget *w : m_swatches) {
                if (auto *s = dynamic_cast<ColorSwatch *>(w))
                    s->refreshChecked(s == swatch);
            }
            Theme::instance()->refreshAll(qApp);
        });
        row->addWidget(swatch);
    }
    row->addStretch(1);

    v->addWidget(title);
    v->addLayout(row);
    return box;
}
