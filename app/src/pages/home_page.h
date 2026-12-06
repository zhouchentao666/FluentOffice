#ifndef FLUENTOFFICE_HOMEPAGE_H
#define FLUENTOFFICE_HOMEPAGE_H

#include <QWidget>

#include "../components/fluent_icon.h"

class QVBoxLayout;
class SearchLineEdit;
class CardWidget;
class QScrollArea;

/**
 * WPS 风格主页（起始页）：
 *   搜索框 / 快捷新建卡片 / 最近打开列表（真实持久化，来自 RecentFiles）/ 版本信息。
 * 整页放在 Fluent 平滑滚动区（SmoothScrollArea）：内容超出一屏时纵向平滑滚动，
 * 无横向滚动栏；最近文件变化时只重建列表（延迟删除，绝不同步删除点击中的卡片）。
 */
class HomePage : public QWidget
{
    Q_OBJECT

public:
    /// 新建类型（决定图标与文案）
    enum class DocType { Document, Markdown, Spreadsheet, Presentation, Note };

    explicit HomePage(QWidget *parent = nullptr);

    /// 调试/测试：模拟点击第 index 个最近文件卡片
    void debugClickRecent(int index);

signals:
    /// 点击“新建 xx”卡片，主窗口据此开新标签
    void createDocumentRequested(DocType type);
    /// 点击“打开文件”卡片
    void openFileRequested();
    /// 双击/点击最近文件
    void openRecentRequested(const QString &filePath);

private:
    QWidget *createSearchArea();
    QWidget *createQuickActions();
    QWidget *createRecentArea();
    QWidget *createRecentRow(const QString &path, const QDateTime &time);
    void rebuildContent();
    void clearLayoutWidgets(QLayout *layout);
    static QString relativeTime(const QDateTime &time);
    static FluentIcon iconForFile(const QString &path);

    QScrollArea *m_scroll = nullptr;
    QWidget *m_content = nullptr;
    QVBoxLayout *m_recentListLayout = nullptr;   ///< 最近文件列表布局（增量重建）
};

#endif // FLUENTOFFICE_HOMEPAGE_H
