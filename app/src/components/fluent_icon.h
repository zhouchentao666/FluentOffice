#ifndef FLUENTOFFICE_FLUENTICON_H
#define FLUENTOFFICE_FLUENTICON_H

#include <QIcon>
#include <QPixmap>
#include <QSize>

/**
 * Fluent 图标。
 * SVG 资源拷贝自 PyQt-Fluent-Widgets 的 _rc/images/icons，
 * 每个图标提供 black / white 两套，随主题自动选择。
 */
enum class FluentIcon {
    Home,
    HomeFill,
    Add,
    Close,
    Search,
    Setting,
    Document,
    Folder,
    FolderAdd,
    Tiles,
    Edit,
    History,
    Delete,
    Info,
    Calendar,
    Album,
    ChevronRight,
    ChevronDown,
    ChevronUp,
    Return,
    Sync,
    Link,
    Image,
    Table,
    Save,
    Mail,
    Cloud,
};

namespace FluentIcons {

/// 返回图标资源名，如 "Home_black.svg"
QString iconName(FluentIcon icon, bool dark);

/// 渲染为 QPixmap
QPixmap pixmap(FluentIcon icon, const QSize &size, bool dark);

/// 渲染为 QIcon（含 normal/disabled 两种状态）
QIcon icon(FluentIcon icon, const QSize &size = QSize(16, 16));

} // namespace FluentIcons

#endif // FLUENTOFFICE_FLUENTICON_H
