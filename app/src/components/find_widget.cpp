#include "find_widget.h"

#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QTextBlock>
#include <QToolButton>
#include <QVBoxLayout>

#include "../app/theme.h"
#include "buttons.h"
#include "search_line_edit.h"

namespace {

constexpr int kFindInputWidth = 210;
constexpr int kMaxCount = 999;   // 超大文档计数上限（显示 999+）

/// 卡片底色/边框（随主题）
QColor cardBg() { return Theme::instance()->isDark() ? QColor(43, 43, 43, 244)
                                                     : QColor(255, 255, 255, 248); }
QColor cardBorder() { return Theme::instance()->isDark() ? QColor(58, 58, 58)
                                                         : QColor(200, 200, 200); }

/// 命令按钮（透明底，24x24）
QToolButton *makeToolButton(FluentIcon icon, const QString &tip, QWidget *parent)
{
    auto *btn = new TransparentToolButton(icon, parent);
    btn->setToolTip(tip);
    btn->setFixedSize(26, 26);
    btn->setIconSize(QSize(14, 14));
    return btn;
}

} // namespace

FindWidget::FindWidget(QPlainTextEdit *editor, QWidget *parent)
    : QFrame(parent), m_plain(editor)
{
    setObjectName(QStringLiteral("findWidget"));
    setAttribute(Qt::WA_Hover);
    buildUi();

    // 卡片阴影
    auto *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(16);
    shadow->setOffset(0, 2);
    shadow->setColor(QColor(0, 0, 0, 70));
    setGraphicsEffect(shadow);

    // 编辑器内容变化 → 刷新计数
    connectTarget();
    connect(Theme::instance(), &Theme::themeChanged, this, &FindWidget::refreshTheme);

    hide();
    refreshTheme();
}

FindWidget::FindWidget(QTextEdit *editor, QWidget *parent)
    : QFrame(parent), m_rich(editor)
{
    setObjectName(QStringLiteral("findWidget"));
    setAttribute(Qt::WA_Hover);
    buildUi();

    auto *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(16);
    shadow->setOffset(0, 2);
    shadow->setColor(QColor(0, 0, 0, 70));
    setGraphicsEffect(shadow);

    connectTarget();
    connect(Theme::instance(), &Theme::themeChanged, this, &FindWidget::refreshTheme);

    hide();
    refreshTheme();
}

void FindWidget::setTarget(QPlainTextEdit *editor)
{
    if (m_plain == editor)
        return;
    m_plain = editor;
    m_rich = nullptr;
    refreshMatches();
}

void FindWidget::setTarget(QTextEdit *editor)
{
    if (m_rich == editor)
        return;
    m_rich = editor;
    m_plain = nullptr;
    refreshMatches();
}

/// 目标编辑器内容变化 → 刷新计数（两个编辑器类的 textChanged 同签名，统一连接）
void FindWidget::connectTarget()
{
    if (m_plain)
        connect(m_plain, &QPlainTextEdit::textChanged, this, &FindWidget::refreshMatches);
    else if (m_rich)
        connect(m_rich, &QTextEdit::textChanged, this, &FindWidget::refreshMatches);
}

QWidget *FindWidget::targetWidget() const
{
    return m_plain ? static_cast<QWidget *>(m_plain) : static_cast<QWidget *>(m_rich);
}

QTextDocument *FindWidget::targetDoc() const
{
    return m_plain ? m_plain->document() : m_rich->document();
}

QTextCursor FindWidget::targetCursor() const
{
    return m_plain ? m_plain->textCursor() : m_rich->textCursor();
}

void FindWidget::setTargetCursor(const QTextCursor &cursor)
{
    if (m_plain)
        m_plain->setTextCursor(cursor);
    else
        m_rich->setTextCursor(cursor);
}

void FindWidget::ensureTargetVisible()
{
    if (m_plain)
        m_plain->ensureCursorVisible();
    else
        m_rich->ensureCursorVisible();
}

void FindWidget::buildUi()
{
    // 行 1：查找输入 + 计数 + 上一个/下一个/关闭
    m_findEdit = new LineEdit(this);
    m_findEdit->setFixedWidth(kFindInputWidth);
    m_findEdit->setPlaceholderText(tr("查找"));
    m_findEdit->installEventFilter(this);

    m_countLabel = new QLabel(this);
    m_countLabel->setStyleSheet(QStringLiteral("font-size: 12px; background: transparent;"));

    m_caseButton = new ToolButton(this);
    m_caseButton->setText(QStringLiteral("Aa"));
    m_caseButton->setToolTip(tr("区分大小写"));
    m_caseButton->setCheckable(true);
    m_caseButton->setFixedSize(26, 26);

    m_prevButton = makeToolButton(FluentIcon::ChevronUp, tr("上一个匹配 (Shift+Enter)"), this);
    m_nextButton = makeToolButton(FluentIcon::ChevronDown, tr("下一个匹配 (Enter)"), this);
    m_closeButton = makeToolButton(FluentIcon::Close, tr("关闭 (Esc)"), this);

    connect(m_caseButton, &QToolButton::toggled, this, &FindWidget::refreshMatches);
    connect(m_prevButton, &QToolButton::clicked, this, &FindWidget::findPrev);
    connect(m_nextButton, &QToolButton::clicked, this, &FindWidget::findNext);
    connect(m_closeButton, &QToolButton::clicked, this, &FindWidget::closeAndRestoreFocus);

    auto *row1 = new QHBoxLayout;
    row1->setSpacing(4);
    row1->addWidget(m_findEdit);
    row1->addWidget(m_countLabel);
    row1->addStretch(1);
    row1->addWidget(m_caseButton);
    row1->addWidget(m_prevButton);
    row1->addWidget(m_nextButton);
    row1->addWidget(m_closeButton);

    // 行 2（替换模式）：替换为 + 替换/全部替换
    m_replaceEdit = new LineEdit(this);
    m_replaceEdit->setFixedWidth(kFindInputWidth);
    m_replaceEdit->setPlaceholderText(tr("替换"));
    m_replaceEdit->installEventFilter(this);

    m_replaceOneButton = makeToolButton(FluentIcon::Return, tr("替换 (Enter)"), this);
    m_replaceAllButton = makeToolButton(FluentIcon::Sync, tr("全部替换 (Ctrl+Alt+Enter)"), this);
    connect(m_replaceOneButton, &QToolButton::clicked, this, &FindWidget::replaceOne);
    connect(m_replaceAllButton, &QToolButton::clicked, this, &FindWidget::replaceAll);

    auto *row2 = new QHBoxLayout;
    row2->setSpacing(4);
    row2->addWidget(m_replaceEdit);
    row2->addStretch(1);
    row2->addWidget(m_replaceOneButton);
    row2->addWidget(m_replaceAllButton);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 8, 8, 8);
    layout->setSpacing(6);
    layout->addLayout(row1);
    layout->addLayout(row2);
    m_replaceEdit->setVisible(false);
    m_replaceOneButton->setVisible(false);
    m_replaceAllButton->setVisible(false);

    connect(m_findEdit, &QLineEdit::textChanged, this, &FindWidget::refreshMatches);
}

QString FindWidget::searchText() const
{
    return m_findEdit ? m_findEdit->text() : QString();
}

void FindWidget::open(Mode mode)
{
    m_mode = mode;
    const bool replace = mode == Mode::Replace;
    m_replaceEdit->setVisible(replace);
    m_replaceOneButton->setVisible(replace);
    m_replaceAllButton->setVisible(replace);
    snapToTopRight();
    show();
    raise();
    adjustSize();
    snapToTopRight();
    m_findEdit->setFocus();
    m_findEdit->selectAll();
    refreshMatches();
}

void FindWidget::closeAndRestoreFocus()
{
    hide();
    if (targetWidget())
        targetWidget()->setFocus();
}

void FindWidget::snapToTopRight()
{
    if (!parentWidget())
        return;
    // 菜单栏之下、编辑区右上角（留 12px 边距）
    const int y = 34;
    move(qMax(12, parentWidget()->width() - width() - 12), y);
}

void FindWidget::paintEvent(QPaintEvent *e)
{
    Q_UNUSED(e)
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing);
    painter.setPen(QPen(cardBorder(), 1));
    painter.setBrush(cardBg());
    painter.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 8, 8);
}

bool FindWidget::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Escape) {
            closeAndRestoreFocus();
            return true;
        }
        if (ke->key() == Qt::Key_Enter || ke->key() == Qt::Key_Return) {
            if (ke->modifiers() & Qt::ControlModifier && ke->modifiers() & Qt::AltModifier) {
                if (watched == m_replaceEdit)
                    replaceAll();
            } else if (ke->modifiers() & Qt::ShiftModifier) {
                findPrev();
            } else if (watched == m_findEdit) {
                findNext();
            } else {
                replaceOne();
            }
            return true;
        }
    }
    return QFrame::eventFilter(watched, event);
}

QTextDocument::FindFlags FindWidget::baseFlags() const
{
    QTextDocument::FindFlags flags;
    if (m_caseButton->isChecked())
        flags |= QTextDocument::FindCaseSensitively;
    return flags;
}

/// 统计匹配总数；firstAfter 非空时返回"从 fromPos 起第一个匹配"的序号
int FindWidget::totalMatches(int *firstAfter, int fromPos) const
{
    const QString text = m_findEdit->text();
    if (text.isEmpty())
        return 0;

    QTextDocument *doc = targetDoc();
    QTextCursor cur(doc);
    cur.movePosition(QTextCursor::Start);
    int count = 0;
    int first = 0;
    forever {
        cur = doc->find(text, cur, baseFlags());
        if (cur.isNull())
            break;
        ++count;
        if (firstAfter && first == 0 && fromPos >= 0 && cur.selectionStart() >= fromPos)
            first = count;
        if (count >= kMaxCount)
            break;
    }
    if (firstAfter)
        *firstAfter = first;
    return count;
}

void FindWidget::refreshMatches()
{
    const QString text = m_findEdit->text();
    if (text.isEmpty()) {
        m_total = 0;
        m_current = 0;
        updateCountLabel();
        return;
    }

    const int from = targetCursor().selectionStart();
    int first = 0;
    m_total = totalMatches(&first, from);
    m_current = first > 0 ? first : (m_total > 0 ? m_total : 0);
    updateCountLabel();
}

void FindWidget::updateCountLabel()
{
    if (m_findEdit->text().isEmpty()) {
        m_countLabel->clear();
    } else if (m_total <= 0) {
        m_countLabel->setText(tr("无结果"));
        m_countLabel->setStyleSheet(Theme::instance()->isDark()
            ? QStringLiteral("font-size: 12px; background: transparent; color: #ff99a4;")
            : QStringLiteral("font-size: 12px; background: transparent; color: #c42b1c;"));
    } else {
        m_countLabel->setText(m_total >= kMaxCount
            ? tr("%1/999+").arg(m_current)
            : tr("%1/%2").arg(m_current).arg(m_total));
        m_countLabel->setStyleSheet(Theme::instance()->isDark()
            ? QStringLiteral("font-size: 12px; background: transparent; color: rgba(255,255,255,150);")
            : QStringLiteral("font-size: 12px; background: transparent; color: rgba(0,0,0,120);"));
    }
}

void FindWidget::findNext()
{
    const QString text = m_findEdit->text();
    if (text.isEmpty())
        return;
    QTextDocument *doc = targetDoc();
    QTextCursor found = doc->find(text, targetCursor(), baseFlags());
    if (found.isNull())
        found = doc->find(text, 0, baseFlags());   // 循环查找
    if (!found.isNull()) {
        setTargetCursor(found);
        ensureTargetVisible();
    }
    // 重新计数（相对当前位置）
    const int from = targetCursor().selectionStart();
    int first = 0;
    m_total = totalMatches(&first, from);
    m_current = first > 0 ? first : 1;
    updateCountLabel();
}

void FindWidget::findPrev()
{
    const QString text = m_findEdit->text();
    if (text.isEmpty())
        return;
    QTextDocument *doc = targetDoc();
    QTextDocument::FindFlags flags = baseFlags() | QTextDocument::FindBackward;
    QTextCursor found = doc->find(text, targetCursor(), flags);
    if (found.isNull()) {
        // 从文档末尾循环
        QTextCursor end(doc);
        end.movePosition(QTextCursor::End);
        found = doc->find(text, end, flags);
    }
    if (!found.isNull()) {
        setTargetCursor(found);
        ensureTargetVisible();
    }
    const int from = targetCursor().selectionStart();
    int first = 0;
    m_total = totalMatches(&first, from);
    m_current = first > 0 ? first : 1;
    updateCountLabel();
}

void FindWidget::replaceOne()
{
    if (!m_replaceEdit || m_findEdit->text().isEmpty())
        return;
    QTextCursor cursor = targetCursor();
    const QString selected = cursor.selectedText();
    const QString target = m_findEdit->text();
    const bool caseSensitive = m_caseButton->isChecked();

    // 当前选中文本即目标时直接替换，否则先定位到下一个匹配
    if (selected.compare(target, caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive) != 0) {
        findNext();
        cursor = targetCursor();
        if (cursor.selectedText().compare(target, caseSensitive ? Qt::CaseSensitive
                                                                 : Qt::CaseInsensitive) != 0)
            return;
    }
    cursor.insertText(m_replaceEdit->text());
    refreshMatches();
    findNext();
}

void FindWidget::replaceAll()
{
    const QString text = m_findEdit->text();
    if (text.isEmpty())
        return;
    QTextDocument *doc = targetDoc();
    QTextCursor cursor(doc);
    cursor.beginEditBlock();
    forever {
        QTextCursor found = doc->find(text, cursor, baseFlags());
        if (found.isNull())
            break;
        found.insertText(m_replaceEdit->text());
        cursor = found;
    }
    cursor.endEditBlock();
    refreshMatches();
}

void FindWidget::refreshTheme()
{
    update();
    updateCountLabel();
    // Aa 切换按钮选中态
    if (m_caseButton->isChecked()) {
        m_caseButton->setStyleSheet(QStringLiteral(
            "ToolButton { border: 1px solid %1; border-radius: 4px; }")
            .arg(Theme::instance()->themeColor().name(QColor::HexRgb)));
    } else {
        m_caseButton->setStyleSheet(QString());
    }
}
