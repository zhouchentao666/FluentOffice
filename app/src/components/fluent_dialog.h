#ifndef FLUENTOFFICE_FLUENTDIALOG_H
#define FLUENTOFFICE_FLUENTDIALOG_H

#include <QDialog>
#include <QFrame>
#include <QLabel>
#include <QVBoxLayout>

class QPushButton;
class QGraphicsDropShadowEffect;
class QPropertyAnimation;
class QHBoxLayout;
class TransparentToolButton;

/**
 * Fluent ContentDialog（移植自 PyQt-Fluent-Widgets 的 MaskDialogBase + MessageBox）。
 *
 * 结构：
 *   FluentDialog（无边框半透明窗口，铺满父窗口 = 遮罩层）
 *     ├─ windowMask        黑色半透明遮罩（跟随父窗口尺寸）
 *     └─ centerWidget 卡片（圆角 10px、阴影、主题色边框）
 *          ├─ 标题行         titleLabel(20px) + 可选关闭按钮
 *          ├─ contentLayout  内容区（子类往里放表单/文本）
 *          └─ buttonGroup    底部按钮条（高 81px，按钮平分宽度）
 *
 * 样式见 qss/{light,dark}/dialog.qss（#centerWidget/#titleLabel/#buttonGroup...），
 * 颜色随主题切换自动刷新。Esc 关闭；点击遮罩不关闭（同参考库默认）。
 */
class FluentDialog : public QDialog
{
    Q_OBJECT

public:
    explicit FluentDialog(QWidget *parent = nullptr);

    /// 卡片内容布局（标题行之下、按钮条之上）
    QVBoxLayout *contentLayout() const { return m_contentLayout; }
    QFrame *centerWidget() const { return m_card; }

    void setTitle(const QString &title);
    /// 显示卡片右上角关闭按钮（设置框用；消息框默认无）
    void setCloseButtonVisible(bool on);

    /// 卡片固定宽度（默认 452，WinUI ContentDialog 标准宽）
    void setCardWidth(int width);

    /// 底部按钮条追加按钮（primary=true 时为主题色实心按钮），按钮平分剩余宽度
    QPushButton *addButton(const QString &text, bool primary);
    /// 消息正文标签（14px 自动换行）；重复调用返回同一标签
    QLabel *messageLabel();

public slots:
    void accept() override;
    void reject() override;

protected:
    void showEvent(QShowEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void syncGeometry();
    void fadeIn();
    void fadeOut(int code);

    QWidget *m_mask = nullptr;              ///< 遮罩层
    QFrame *m_card = nullptr;               ///< 圆角卡片
    QWidget *m_titleRow = nullptr;
    QLabel *m_titleLabel = nullptr;
    TransparentToolButton *m_closeButton = nullptr;   ///< 标题行关闭按钮（主题切换时重绘图标）
    QLabel *m_contentLabel = nullptr;
    QVBoxLayout *m_contentLayout = nullptr;
    QFrame *m_buttonGroup = nullptr;
    QHBoxLayout *m_buttonLayout = nullptr;
    QGraphicsDropShadowEffect *m_shadow = nullptr;
    QPropertyAnimation *m_fade = nullptr;
    int m_pendingResult = -1;
    bool m_fadingOut = false;
};

/**
 * Fluent 消息框（MessageBox），替代 QMessageBox：
 * 标题 20px + 正文 14px 自动换行 + 底部按钮条。
 */
class FluentMessageBox : public FluentDialog
{
    Q_OBJECT

public:
    /// cancelText 传空串 = 只有确定按钮（information 场景）
    FluentMessageBox(QWidget *parent, const QString &title, const QString &content,
                     const QString &yesText = QString(), const QString &cancelText = QString());

    /// 便捷封装：模态弹出并返回按钮序号（0=取消/关闭，1=确定/yesText）
    static int information(QWidget *parent, const QString &title, const QString &content,
                           const QString &yesText = QString(), const QString &cancelText = QString());
    static int warning(QWidget *parent, const QString &title, const QString &content,
                       const QString &yesText = QString(), const QString &cancelText = QString());
};

#endif // FLUENTOFFICE_FLUENTDIALOG_H
