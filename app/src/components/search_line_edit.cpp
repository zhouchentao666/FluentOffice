#include "search_line_edit.h"

#include <QAction>
#include <QPainter>

#include "../app/theme.h"
#include "fluent_icon.h"

namespace {
/// 原库 line_edit.qss 中 `LineEdit` 规则被改写为命中本类的形式（变量已渲染）
QString searchLineQss()
{
    const Theme *t = Theme::instance();
    const bool dark = t->isDark();
    if (dark) {
        return QStringLiteral(
            "SearchLineEdit { color: white; background-color: rgba(255,255,255,0.0727);"
            " border: 1px solid rgba(255,255,255,0.11); border-bottom: 1px solid rgba(255,255,255,0.18);"
            " border-radius: 6px; padding: 0px 10px 0px 36px; selection-background-color: %1; }"
            "SearchLineEdit:hover { background-color: rgba(255,255,255,0.05); }"
            "SearchLineEdit:focus { border-bottom: 1px solid %1; background-color: rgba(255,255,255,0.09); }")
            .arg(t->themeColor().name(QColor::HexRgb));
    }
    return QStringLiteral(
        "SearchLineEdit { color: black; background-color: rgba(255,255,255,0.7);"
        " border: 1px solid rgba(0,0,0,13); border-bottom: 1px solid rgba(0,0,0,100);"
        " border-radius: 6px; padding: 0px 10px 0px 36px; selection-background-color: %1; }"
        "SearchLineEdit:hover { background-color: rgba(249,249,249,0.5);"
        " border-bottom: 1px solid rgba(0,0,0,100); }"
        "SearchLineEdit:focus { border-bottom: 1px solid %1; background-color: white; }")
        .arg(t->themeColor().name(QColor::HexRgb));
}
} // namespace

SearchLineEdit::SearchLineEdit(QWidget *parent) : QLineEdit(parent)
{
    setPlaceholderText(tr("搜索文档、表格、演示"));
    setClearButtonEnabled(true);
    setFixedHeight(38);
    setStyleSheet(searchLineQss());

    // 左侧内嵌搜索图标（同原库 LineEditSearchButton 位置）
    QAction *searchAction = addAction(FluentIcons::icon(FluentIcon::Search, QSize(16, 16)),
                                      QLineEdit::LeadingPosition);
    Q_UNUSED(searchAction)

    connect(this, &QLineEdit::returnPressed, this, &SearchLineEdit::onEditingFinished);
}

void SearchLineEdit::onEditingFinished()
{
    const QString text = this->text().trimmed();
    if (!text.isEmpty())
        emit searchRequested(text);
}
