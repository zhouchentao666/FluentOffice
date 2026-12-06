#include "recent_files.h"

#include <QSettings>
#include <QFileInfo>
#include <algorithm>

namespace {
constexpr int kMaxEntries = 12;
}

RecentFiles *RecentFiles::instance()
{
    static RecentFiles inst;
    return &inst;
}

RecentFiles::RecentFiles()
{
    load();
}

void RecentFiles::load()
{
    m_entries.clear();
    QSettings settings(QStringLiteral("FluentOffice"), QStringLiteral("FluentOffice"));
    const int size = settings.beginReadArray(QStringLiteral("recentFiles"));
    for (int i = 0; i < size; ++i) {
        settings.setArrayIndex(i);
        Entry e;
        e.path = settings.value(QStringLiteral("path")).toString();
        e.time = settings.value(QStringLiteral("time")).toDateTime();
        e.pinned = settings.value(QStringLiteral("pinned"), false).toBool();
        if (!e.path.isEmpty())
            m_entries.append(e);
    }
    settings.endArray();

    // 枚举用 int 读写，避免 metatype 注册问题
    const int sortInt = settings.value(QStringLiteral("recent/sort"), 0).toInt();
    m_sort = sortInt == int(Sort::NameAsc) ? Sort::NameAsc : Sort::TimeDesc;
    const int viewInt = settings.value(QStringLiteral("recent/view"), 0).toInt();
    m_view = viewInt == int(View::Compact) ? View::Compact : View::Detailed;
}

void RecentFiles::save()
{
    QSettings settings(QStringLiteral("FluentOffice"), QStringLiteral("FluentOffice"));
    // 必须显式传入数组长度：默认值沿用“上次 beginReadArray 读到的大小”，
    // 列表增长时（如从 10 条开到 11 条）会被截断，导致最近文件悄悄丢失
    settings.beginWriteArray(QStringLiteral("recentFiles"), m_entries.size());
    for (int i = 0; i < m_entries.size(); ++i) {
        settings.setArrayIndex(i);
        settings.setValue(QStringLiteral("path"), m_entries.at(i).path);
        settings.setValue(QStringLiteral("time"), m_entries.at(i).time);
        settings.setValue(QStringLiteral("pinned"), m_entries.at(i).pinned);
    }
    settings.endArray();
    settings.setValue(QStringLiteral("recent/sort"), int(m_sort));
    settings.setValue(QStringLiteral("recent/view"), int(m_view));
    settings.sync();
}

QList<RecentFiles::Entry> RecentFiles::entries(int max) const
{
    QList<Entry> list = m_entries;

    // 置顶优先，组内按排序模式
    if (m_sort == Sort::NameAsc) {
        std::stable_sort(list.begin(), list.end(),
                         [](const Entry &a, const Entry &b) {
                             if (a.pinned != b.pinned)
                                 return a.pinned > b.pinned;
                             return QFileInfo(a.path).fileName().compare(
                                        QFileInfo(b.path).fileName(),
                                        Qt::CaseInsensitive) < 0;
                         });
    } else {
        std::stable_sort(list.begin(), list.end(),
                         [](const Entry &a, const Entry &b) {
                             if (a.pinned != b.pinned)
                                 return a.pinned > b.pinned;
                             return a.time > b.time;
                         });
    }

    return list.mid(0, max);
}

void RecentFiles::add(const QString &path)
{
    if (path.isEmpty())
        return;

    // 保留已有置顶状态
    bool pinned = false;
    for (const Entry &e : m_entries) {
        if (e.path == path) {
            pinned = e.pinned;
            break;
        }
    }
    m_entries.removeIf([&path](const Entry &e) { return e.path == path; });

    Entry e;
    e.path = path;
    e.time = QDateTime::currentDateTime();
    e.pinned = pinned;
    m_entries.prepend(e);

    // 置顶条目不计入上限淘汰
    while (m_entries.size() > kMaxEntries) {
        int lastUnpinned = -1;
        for (int i = m_entries.size() - 1; i >= 0; --i) {
            if (!m_entries.at(i).pinned) {
                lastUnpinned = i;
                break;
            }
        }
        if (lastUnpinned < 0)
            m_entries.removeLast();
        else
            m_entries.removeAt(lastUnpinned);
    }

    save();
    emit changed();
}

void RecentFiles::remove(const QString &path)
{
    const int before = m_entries.size();
    m_entries.removeIf([&path](const Entry &e) { return e.path == path; });
    if (m_entries.size() != before) {
        save();
        emit changed();
    }
}

void RecentFiles::clear()
{
    if (m_entries.isEmpty())
        return;
    m_entries.clear();
    save();
    emit changed();
}

bool RecentFiles::isPinned(const QString &path) const
{
    for (const Entry &e : m_entries) {
        if (e.path == path)
            return e.pinned;
    }
    return false;
}

void RecentFiles::setPinned(const QString &path, bool on)
{
    for (Entry &e : m_entries) {
        if (e.path == path) {
            e.pinned = on;
            save();
            emit changed();
            return;
        }
    }
}

void RecentFiles::setSortMode(Sort mode)
{
    if (mode == m_sort)
        return;
    m_sort = mode;
    save();
    emit changed();
}

void RecentFiles::setViewMode(View mode)
{
    if (mode == m_view)
        return;
    m_view = mode;
    save();
    emit changed();
}
