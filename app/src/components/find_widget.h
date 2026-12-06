#ifndef FLUENTOFFICE_FINDWIDGET_H
#define FLUENTOFFICE_FINDWIDGET_H

#include <QFrame>
#include <QTextCursor>
#include <QTextDocument>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QTextEdit;
class QToolButton;

/**
 * VSCode 风格查找/替换浮层：显示在编辑器右上角（非模态、悬浮于文本之上）。
 *
 *   ┌──────────────────────────────────────┐
 *   │ [查找内容     ] [1/8] ▲ ▼ ✕          │
 *   │ [替换为       ]    ⇥ ⇄               │ ← 替换模式才显示
 *   └──────────────────────────────────────┘
 *
 * Enter/▼ 下一个，Shift+Enter/▲ 上一个，Esc 关闭并交还焦点。
 * 目标编辑器可以是 QPlainTextEdit（源码模式）或 QTextEdit（所见即所得），
 * 可随时通过 setTarget() 切换（Markdown 页在 可视/源码 模式间切换查找目标）。
 */
class FindWidget : public QFrame
{
    Q_OBJECT

public:
    enum class Mode { Find, Replace };

    /// editor：目标文本编辑器；parent：浮层悬挂的页面（编辑器父级）
    FindWidget(QPlainTextEdit *editor, QWidget *parent);
    FindWidget(QTextEdit *editor, QWidget *parent);

    /// 运行期切换目标编辑器（两个构造参数类型各一个重载）
    void setTarget(QPlainTextEdit *editor);
    void setTarget(QTextEdit *editor);

    /// 打开（可重复调用切换模式/重新聚焦）
    void open(Mode mode);
    void closeAndRestoreFocus();

    /// 当前查找词（供 F3 菜单同步）
    QString searchText() const;

    /// 吸附到父控件右上角（页面 resize 时调用）
    void snapToTopRight();

    bool eventFilter(QObject *watched, QEvent *event) override;

protected:
    void paintEvent(QPaintEvent *e) override;

private slots:
    void refreshMatches();
    void findNext();
    void findPrev();
    void replaceOne();
    void replaceAll();
    void refreshTheme();

private:
    QWidget *targetWidget() const;
    QTextDocument *targetDoc() const;
    QTextCursor targetCursor() const;
    void setTargetCursor(const QTextCursor &cursor);
    void ensureTargetVisible();
    void connectTarget();
    QTextDocument::FindFlags baseFlags() const;
    int totalMatches(int *firstAfter = nullptr, int fromPos = -1) const;
    void updateCountLabel();
    void buildUi();

    QPlainTextEdit *m_plain = nullptr;
    QTextEdit *m_rich = nullptr;
    Mode m_mode = Mode::Find;

    QLineEdit *m_findEdit = nullptr;
    QLineEdit *m_replaceEdit = nullptr;
    QLabel *m_countLabel = nullptr;
    QToolButton *m_caseButton = nullptr;
    QToolButton *m_prevButton = nullptr;
    QToolButton *m_nextButton = nullptr;
    QToolButton *m_closeButton = nullptr;
    QToolButton *m_replaceOneButton = nullptr;
    QToolButton *m_replaceAllButton = nullptr;

    int m_total = 0;
    int m_current = 0;   // 1-based；0 = 无匹配
};

#endif // FLUENTOFFICE_FINDWIDGET_H
