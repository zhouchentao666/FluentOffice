#ifndef FLUENTOFFICE_RECENTFILES_H
#define FLUENTOFFICE_RECENTFILES_H

#include <QObject>
#include <QList>
#include <QDateTime>

/**
 * 最近文件管理（跨会话持久化，QSettings 存储）。
 * 打开/保存文件时 add()；HomePage 监听 changed() 刷新列表。
 * 支持：置顶、排序（按时间/按名称）、视图（详细/紧凑）。
 */
class RecentFiles : public QObject
{
    Q_OBJECT

public:
    /// 排序方式
    enum class Sort { TimeDesc, NameAsc };
    /// 视图方式
    enum class View { Detailed, Compact };

    struct Entry {
        QString path;
        QDateTime time;
        bool pinned = false;
    };

    static RecentFiles *instance();

    /// 排序后的列表：置顶优先，其余按 sortMode
    QList<Entry> entries(int max = 12) const;

    void add(const QString &path);            ///< 置顶去重
    void remove(const QString &path);         ///< 不显示（仅移出列表）
    void clear();

    bool isPinned(const QString &path) const;
    void setPinned(const QString &path, bool on);

    Sort sortMode() const { return m_sort; }
    void setSortMode(Sort mode);              ///< 持久化 + changed

    View viewMode() const { return m_view; }
    void setViewMode(View mode);              ///< 持久化 + changed

signals:
    void changed();

private:
    RecentFiles();
    void load();
    void save();

    QList<Entry> m_entries;
    Sort m_sort = Sort::TimeDesc;
    View m_view = View::Detailed;
};

#endif // FLUENTOFFICE_RECENTFILES_H
