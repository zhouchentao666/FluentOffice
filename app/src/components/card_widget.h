#ifndef FLUENTOFFICE_CARDWIDGET_H
#define FLUENTOFFICE_CARDWIDGET_H

#include <QFrame>

/**
 * Fluent 卡片 —— 对应原库 CardWidget（点击型）。
 * 绘制参数取自原库 card_widget.py 的配色。
 */
class CardWidget : public QFrame
{
    Q_OBJECT

public:
    explicit CardWidget(QWidget *parent = nullptr);

    bool isClickable() const { return m_clickable; }
    void setClickable(bool on);

    int borderRadius() const { return m_borderRadius; }
    void setBorderRadius(int radius);

signals:
    void clicked();

protected:
    void paintEvent(QPaintEvent *e) override;
    void enterEvent(QEnterEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    void updateCursor();

    bool m_hover = false;
    bool m_pressed = false;
    bool m_clickable = true;
    int m_borderRadius = 6;
};

#endif // FLUENTOFFICE_CARDWIDGET_H
