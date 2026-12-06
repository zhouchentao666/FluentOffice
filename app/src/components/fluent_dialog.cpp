#include "fluent_dialog.h"

#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QKeyEvent>
#include <QHBoxLayout>
#include <QShowEvent>
#include <QPropertyAnimation>
#include <QTimer>
#include <QPushButton>
#include <QToolButton>

#include "../app/theme.h"
#include "buttons.h"

namespace {

/// WinUI ContentDialog 遮罩：亮色 = 黑 30%，暗色 = 黑 60%
QColor maskColor()
{
    return Theme::instance()->isDark() ? QColor(0, 0, 0, 153) : QColor(0, 0, 0, 76);
}

} // namespace

// ============================ FluentDialog ============================

FluentDialog::FluentDialog(QWidget *parent)
    : QDialog(parent ? parent->window() : nullptr, Qt::Dialog | Qt::FramelessWindowHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setObjectName(QStringLiteral("fluentMaskWindow"));
    setModal(true);

    // 遮罩层：铺满父窗口
    m_mask = new QWidget(this);
    m_mask->setObjectName(QStringLiteral("windowMask"));
    const QColor mask = maskColor();
    m_mask->setStyleSheet(QStringLiteral("background: rgba(%1, %2, %3, %4);")
                              .arg(mask.red()).arg(mask.green()).arg(mask.blue()).arg(mask.alpha()));

    // 圆角卡片：所有内容以它为父级
    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("centerWidget"));

    // 标题行：标题 + 弹性 + 可选关闭按钮
    m_titleRow = new QWidget(m_card);
    m_titleRow->setStyleSheet(QStringLiteral("background: transparent;"));
    m_titleLabel = new QLabel(m_titleRow);
    m_titleLabel->setObjectName(QStringLiteral("titleLabel"));
    auto *titleLayout = new QHBoxLayout(m_titleRow);
    titleLayout->setContentsMargins(0, 0, 0, 0);
    titleLayout->setSpacing(8);
    titleLayout->addWidget(m_titleLabel, 0, Qt::AlignVCenter);
    titleLayout->addStretch(1);

    m_contentLayout = new QVBoxLayout;
    m_contentLayout->setSpacing(12);
    m_contentLayout->setContentsMargins(0, 8, 0, 24);

    // 底部按钮条（加第一个按钮时才显示）
    m_buttonGroup = new QFrame(m_card);
    m_buttonGroup->setObjectName(QStringLiteral("buttonGroup"));
    m_buttonGroup->setFixedHeight(81);
    m_buttonGroup->hide();
    m_buttonLayout = new QHBoxLayout(m_buttonGroup);
    m_buttonLayout->setSpacing(12);
    m_buttonLayout->setContentsMargins(24, 24, 24, 24);

    auto *cardLayout = new QVBoxLayout(m_card);
    cardLayout->setContentsMargins(24, 24, 24, 0);
    cardLayout->setSpacing(0);
    cardLayout->addWidget(m_titleRow, 0, Qt::AlignTop);
    cardLayout->addLayout(m_contentLayout, 1);
    cardLayout->addWidget(m_buttonGroup, 0, Qt::AlignBottom);

    auto *outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(m_card, 1, Qt::AlignCenter);

    // 卡片投影（参考库 MessageBox: blur=60, offset=(0,10), black 50）
    m_shadow = new QGraphicsDropShadowEffect(m_card);
    m_shadow->setBlurRadius(60);
    m_shadow->setOffset(0, 10);
    m_shadow->setColor(QColor(0, 0, 0, 90));
    m_card->setGraphicsEffect(m_shadow);

    // 渐隐动画（进入 200ms / 退出 100ms，参考 MaskDialogBase）
    m_fade = new QPropertyAnimation(this, "windowOpacity", this);
    m_fade->setDuration(200);
    m_fade->setStartValue(0.0);
    m_fade->setEndValue(1.0);
    m_fade->setEasingCurve(QEasingCurve::InSine);

    // 跟随父窗口尺寸（遮罩铺满、卡片居中）
    if (parentWidget())
        parentWidget()->installEventFilter(this);

    // 主题切换时：关闭按钮图标随亮/暗重绘（否则暗色下黑色图标不可见），
    // 遮罩透明度也随亮/暗切换（主题切换正是在设置对话框里操作的）
    connect(Theme::instance(), &Theme::themeChanged, this, [this] {
        if (m_closeButton)
            m_closeButton->setFluentIcon(FluentIcon::Close);
        if (m_mask) {
            const QColor mask = maskColor();
            m_mask->setStyleSheet(QStringLiteral("background: rgba(%1, %2, %3, %4);")
                                      .arg(mask.red()).arg(mask.green())
                                      .arg(mask.blue()).arg(mask.alpha()));
        }
    });

    syncGeometry();
    setCardWidth(452);
}

void FluentDialog::setTitle(const QString &title)
{
    m_titleLabel->setText(title);
}

void FluentDialog::setCloseButtonVisible(bool on)
{
    // 关闭按钮放在标题行末尾（首次创建，之后仅切换可见性）
    auto *closeBtn = m_titleRow->findChild<TransparentToolButton *>();
    if (!closeBtn && on) {
        closeBtn = new TransparentToolButton(FluentIcon::Close, m_titleRow);
        closeBtn->setToolTip(tr("关闭"));
        closeBtn->setFixedSize(36, 32);
        connect(closeBtn, &QToolButton::clicked, this, &FluentDialog::reject);
        // 插在 stretch 之后：标题、弹性、关闭按钮（贴卡片右上角）
        auto *lay = static_cast<QHBoxLayout *>(m_titleRow->layout());
        lay->addWidget(closeBtn, 0, Qt::AlignVCenter);
    }
    if (closeBtn)
        closeBtn->setVisible(on);
    m_closeButton = on ? closeBtn : nullptr;
}

void FluentDialog::setCardWidth(int width)
{
    if (m_card->minimumWidth() == width)
        return;
    m_card->setMinimumWidth(width);
    m_card->setMaximumWidth(width);
    adjustSize();
}

QPushButton *FluentDialog::addButton(const QString &text, bool primary)
{
    QPushButton *btn = primary ? static_cast<QPushButton *>(new PrimaryPushButton(text, m_buttonGroup))
                               : static_cast<QPushButton *>(new PushButton(text, m_buttonGroup));
    btn->setMinimumHeight(32);
    btn->setFocusPolicy(Qt::StrongFocus);
    m_buttonLayout->addWidget(btn, 1, Qt::AlignVCenter);
    m_buttonGroup->show();
    if (m_buttonLayout->count() == 1) {
        btn->setDefault(true);
        btn->setFocus();
    }
    return btn;
}

QLabel *FluentDialog::messageLabel()
{
    if (!m_contentLabel) {
        m_contentLabel = new QLabel(m_card);
        m_contentLabel->setObjectName(QStringLiteral("contentLabel"));
        m_contentLabel->setWordWrap(true);
        m_contentLayout->insertWidget(0, m_contentLabel, 0, Qt::AlignTop);
    }
    return m_contentLabel;
}

void FluentDialog::accept()
{
    fadeOut(QDialog::Accepted);
}

void FluentDialog::reject()
{
    fadeOut(QDialog::Rejected);
}

void FluentDialog::showEvent(QShowEvent *e)
{
    syncGeometry();
    fadeIn();
    QDialog::showEvent(e);
}

void FluentDialog::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape) {
        fadeOut(QDialog::Rejected);
        return;
    }
    QDialog::keyPressEvent(e);
}

bool FluentDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize)
        syncGeometry();
    return QDialog::eventFilter(watched, event);
}

void FluentDialog::syncGeometry()
{
    if (!parentWidget())
        return;
    // 铺满父窗口客户区（全局坐标）
    setGeometry(parentWidget()->geometry());
}

void FluentDialog::fadeIn()
{
    m_fade->stop();
    m_fade->setDuration(200);
    m_fade->setStartValue(0.0);
    m_fade->setEndValue(1.0);
    m_fade->start();
}

void FluentDialog::fadeOut(int code)
{
    if (m_fadingOut)
        return;
    m_fadingOut = true;
    m_pendingResult = code;
    m_fade->stop();
    m_fade->setDuration(100);
    m_fade->setStartValue(windowOpacity());
    m_fade->setEndValue(0.0);
    m_fade->setEasingCurve(QEasingCurve::OutCubic);
    disconnect(m_fade, &QPropertyAnimation::finished, nullptr, nullptr);
    connect(m_fade, &QPropertyAnimation::finished, this, [this] {
        m_fadingOut = false;
        QDialog::done(m_pendingResult);
    });
    m_fade->start();
    // 兜底：动画/DWM 合成异常导致 finished 未触发时，强制退出模态
    // （否则对话框透明不可见却仍 ApplicationModal，主窗口表现为“卡死”）
    QTimer::singleShot(200, this, [this] {
        if (!m_fadingOut)
            return;   // 动画正常完成，无需兜底
        m_fadingOut = false;
        m_fade->stop();
        QDialog::done(m_pendingResult);
    });
}

// ============================ FluentMessageBox ============================

FluentMessageBox::FluentMessageBox(QWidget *parent, const QString &title, const QString &content,
                                   const QString &yesText, const QString &cancelText)
    : FluentDialog(parent)
{
    setTitle(title);
    if (!content.isEmpty())
        messageLabel()->setText(content);

    if (!yesText.isEmpty()) {
        QPushButton *yes = addButton(yesText, true);
        connect(yes, &QPushButton::clicked, this, &FluentDialog::accept);
    }
    if (!cancelText.isEmpty()) {
        QPushButton *cancel = addButton(cancelText, false);
        connect(cancel, &QPushButton::clicked, this, &FluentDialog::reject);
    }
}

int FluentMessageBox::information(QWidget *parent, const QString &title, const QString &content,
                                  const QString &yesText, const QString &cancelText)
{
    FluentMessageBox box(parent, title, content,
                         yesText.isEmpty() ? FluentMessageBox::tr("确定") : yesText, cancelText);
    return box.exec();
}

int FluentMessageBox::warning(QWidget *parent, const QString &title, const QString &content,
                              const QString &yesText, const QString &cancelText)
{
    return information(parent, title, content, yesText, cancelText);
}
