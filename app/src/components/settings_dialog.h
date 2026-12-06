#ifndef FLUENTOFFICE_SETTINGSDIALOG_H
#define FLUENTOFFICE_SETTINGSDIALOG_H

#include <QList>

#include "fluent_dialog.h"

class RadioButton;

/**
 * 设置对话框（Fluent ContentDialog）：主题（跟随系统/亮/暗）、主题色（预设色板）。
 * 修改即时生效并持久化。
 */
class SettingsDialog : public FluentDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget *parent = nullptr);

private slots:
    void refreshTheme();

private:
    QWidget *buildThemeGroup();
    QWidget *buildColorGroup();

    RadioButton *m_autoRadio = nullptr;
    RadioButton *m_lightRadio = nullptr;
    RadioButton *m_darkRadio = nullptr;
    QList<QWidget *> m_swatches;
};

#endif // FLUENTOFFICE_SETTINGSDIALOG_H
