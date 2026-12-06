#include "document_page.h"

#include <QVBoxLayout>
#include <QLabel>

#include "../app/theme.h"
#include "../components/buttons.h"

DocumentPage::DocumentPage(const QString &title, QWidget *parent)
    : QWidget(parent), m_title(title)
{
    auto *layout = new QVBoxLayout(this);
    layout->setAlignment(Qt::AlignCenter);
    layout->setSpacing(14);

    m_titleLabel = new QLabel(title, this);
    m_titleLabel->setStyleSheet(QStringLiteral(
        "font-size: 22px; font-weight: 600; color: %1;")
        .arg(Theme::instance()->isDark() ? QStringLiteral("white")
                                         : QStringLiteral("#1a1a1a")));
    m_titleLabel->setAlignment(Qt::AlignCenter);

    auto *hint = new QLabel(tr("文档编辑器开发中，敬请期待"), this);
    hint->setStyleSheet(QStringLiteral(
        "font-size: 13px; color: %1;")
        .arg(Theme::instance()->isDark() ? QStringLiteral("rgba(255,255,255,140)")
                                         : QStringLiteral("rgba(0,0,0,140)")));
    hint->setAlignment(Qt::AlignCenter);

    m_backButton = new PrimaryPushButton(tr("返回首页"), this);
    m_backButton->setFixedWidth(140);
    connect(m_backButton, &QPushButton::clicked, this, &DocumentPage::backToHomeRequested);

    layout->addWidget(m_titleLabel);
    layout->addWidget(hint);
    layout->addSpacing(10);
    layout->addWidget(m_backButton, 0, Qt::AlignHCenter);
}

void DocumentPage::setTitle(const QString &title)
{
    m_title = title;
    m_titleLabel->setText(title);
}
