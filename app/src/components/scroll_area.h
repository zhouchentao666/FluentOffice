#ifndef FLUENTOFFICE_SCROLLAREA_H
#define FLUENTOFFICE_SCROLLAREA_H

#include <QScrollArea>
#include <QPropertyAnimation>

/**
 * Fluent 滚动区 —— 对应原库 SmoothScrollArea：
 *   1. 细圆角半透明滚动条（qss 绘制，随主题刷新，无箭头按钮）
 *   2. 滚轮平滑滚动（QPropertyAnimation 插值，参数同原库
 *      smooth_scroll.py：stepRatio 1.5、COSINE 缓动）
 *   3. 默认隐藏水平滚动条（主页整页只纵向滚动，杜绝横向滚动栏）
 */
class SmoothScrollArea : public QScrollArea
{
    Q_OBJECT

public:
    explicit SmoothScrollArea(QWidget *parent = nullptr);

    /// 滚轮滚动是否平滑（默认开）
    void setSmoothEnabled(bool on) { m_smooth = on; }
    bool isSmoothEnabled() const { return m_smooth; }

protected:
    void wheelEvent(QWheelEvent *e) override;

private:
    void applyScrollBarStyle();
    void scrollBy(int dy);

    bool m_smooth = true;
    int m_scrollTarget = -1;                        // 本次动画的目标值（<0 表示空闲）
    QPropertyAnimation *m_ani = nullptr;
};

#endif // FLUENTOFFICE_SCROLLAREA_H
