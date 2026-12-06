#include "fluent_icon.h"

#include <QSvgRenderer>
#include <QPainter>
#include <QHash>

#include "../app/theme.h"

namespace {

QPixmap renderSvg(const QString &resourcePath, const QSize &size)
{
    QSvgRenderer renderer(QStringLiteral(":/icons/") + resourcePath);
    QPixmap pm(size * 2);          // 2x 以保证高 DPI 下清晰
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter painter(&pm);
    renderer.render(&painter, QRectF(0, 0, size.width(), size.height()));
    return pm;
}

} // namespace

QString FluentIcons::iconName(FluentIcon icon, bool dark)
{
    static const QHash<FluentIcon, QString> names = {
        {FluentIcon::Home,        QStringLiteral("Home")},
        {FluentIcon::HomeFill,    QStringLiteral("HomeFill")},
        {FluentIcon::Add,         QStringLiteral("Add")},
        {FluentIcon::Close,       QStringLiteral("Close")},
        {FluentIcon::Search,      QStringLiteral("Search")},
        {FluentIcon::Setting,     QStringLiteral("Setting")},
        {FluentIcon::Document,    QStringLiteral("Document")},
        {FluentIcon::Folder,      QStringLiteral("Folder")},
        {FluentIcon::FolderAdd,   QStringLiteral("FolderAdd")},
        {FluentIcon::Tiles,       QStringLiteral("Tiles")},
        {FluentIcon::Edit,        QStringLiteral("Edit")},
        {FluentIcon::History,     QStringLiteral("History")},
        {FluentIcon::Delete,      QStringLiteral("Delete")},
        {FluentIcon::Info,        QStringLiteral("Info")},
        {FluentIcon::Calendar,    QStringLiteral("Calendar")},
        {FluentIcon::Album,       QStringLiteral("Album")},
        {FluentIcon::ChevronRight, QStringLiteral("ChevronRight")},
        {FluentIcon::ChevronDown,  QStringLiteral("ChevronDown")},
        {FluentIcon::ChevronUp,    QStringLiteral("ChevronUp")},
        {FluentIcon::Return,       QStringLiteral("Return")},
        {FluentIcon::Sync,         QStringLiteral("Sync")},
        {FluentIcon::Link,         QStringLiteral("Link")},
        {FluentIcon::Image,        QStringLiteral("Image")},
        {FluentIcon::Table,        QStringLiteral("Table")},
        {FluentIcon::Save,        QStringLiteral("Save")},
        {FluentIcon::Mail,        QStringLiteral("Mail")},
        {FluentIcon::Cloud,       QStringLiteral("Cloud")},
    };
    return names.value(icon) + (dark ? QStringLiteral("_white.svg")
                                     : QStringLiteral("_black.svg"));
}

QPixmap FluentIcons::pixmap(FluentIcon icon, const QSize &size, bool dark)
{
    return renderSvg(iconName(icon, dark), size);
}

QIcon FluentIcons::icon(FluentIcon icon, const QSize &size)
{
    const bool dark = Theme::instance()->isDark();
    QIcon ic;
    ic.addPixmap(pixmap(icon, size, dark), QIcon::Mode::Normal);
    // disabled 状态降低透明度
    QPixmap pm = pixmap(icon, size, dark);
    QPixmap dim(pm.size());
    dim.setDevicePixelRatio(pm.devicePixelRatio());
    dim.fill(Qt::transparent);
    QPainter p(&dim);
    p.setOpacity(0.45);
    p.drawPixmap(0, 0, pm);
    p.end();
    ic.addPixmap(dim, QIcon::Mode::Disabled);
    return ic;
}
