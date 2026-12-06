#ifndef FLUENTOFFICE_CODEEDITOR_H
#define FLUENTOFFICE_CODEEDITOR_H

#include <QPlainTextEdit>
#include <QWidget>

/**
 * 带行号区的文本编辑器（Qt 官方 CodeEditor 示例的 C++ 实现）。
 * 通过 setLineNumbersVisible() 开关行号。
 */
class CodeEditor : public QPlainTextEdit
{
    Q_OBJECT

public:
    explicit CodeEditor(QWidget *parent = nullptr);

    void setLineNumbersVisible(bool on);
    bool isLineNumbersVisible() const { return m_lineNumbersOn; }

    /// 重绘行号区（主题切换时调用，颜色在 paint 中动态读取）
    void repaintLineNumberArea();

    /// 行号区宽度（px）
    int lineNumberAreaWidth() const;

protected:
    void resizeEvent(QResizeEvent *e) override;

private slots:
    void updateLineNumberAreaWidth();
    void updateLineNumberArea(const QRect &rect, int dy);
    void highlightCurrentLine();

private:
    QWidget *m_lineNumberArea = nullptr;
    bool m_lineNumbersOn = true;

    friend class LineNumberArea;
};

#endif // FLUENTOFFICE_CODEEDITOR_H
