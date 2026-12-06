#include "code_editor.h"

#include <QPainter>
#include <QTextBlock>
#include <QResizeEvent>
#include <QScrollBar>

#include "../app/theme.h"

/// 琛屽彿鍖虹敾甯冿細缁樺埗濮旀墭缁?CodeEditor
class LineNumberArea : public QWidget
{
public:
    explicit LineNumberArea(CodeEditor *editor) : QWidget(editor), m_editor(editor)
    {
        setObjectName(QStringLiteral("lineNumberArea"));
    }

    QSize sizeHint() const override { return QSize(m_editor->lineNumberAreaWidth(), 0); }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QPainter painter(this);
        const bool dark = Theme::instance()->isDark();

        // 鑳屾櫙
        painter.fillRect(event->rect(), dark ? QColor(0x1b, 0x1b, 0x1b) : QColor(0xf5, 0xf5, 0xf5));
        // 鍙充晶鍒嗛殧绾?        painter.setPen(dark ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 15));
        painter.drawLine(width() - 1, 0, width() - 1, height());

        const QColor normalColor = dark ? QColor(255, 255, 255, 110) : QColor(0, 0, 0, 110);
        const QColor currentColor = Theme::instance()->themeColor();
        const int currentLine = m_editor->textCursor().blockNumber();

        painter.setFont(m_editor->font());
        QTextBlock block = m_editor->firstVisibleBlock();
        int blockNumber = block.blockNumber();
        int top = qRound(m_editor->blockBoundingGeometry(block)
                             .translated(m_editor->contentOffset()).top());
        int bottom = top + qRound(m_editor->blockBoundingRect(block).height());

        while (block.isValid() && top <= event->rect().bottom()) {
            if (block.isVisible() && bottom >= event->rect().top()) {
                const QString number = QString::number(blockNumber + 1);
                painter.setPen(blockNumber == currentLine ? currentColor : normalColor);
                painter.drawText(0, top, width() - 8, fontMetrics().height(),
                                 Qt::AlignRight, number);
            }

            block = block.next();
            top = bottom;
            bottom = top + qRound(m_editor->blockBoundingRect(block).height());
            ++blockNumber;
        }
    }

private:
    CodeEditor *m_editor;
};

CodeEditor::CodeEditor(QWidget *parent) : QPlainTextEdit(parent)
{
    m_lineNumberArea = new LineNumberArea(this);

    connect(this, &QPlainTextEdit::blockCountChanged, this, &CodeEditor::updateLineNumberAreaWidth);
    connect(this, &QPlainTextEdit::updateRequest, this, &CodeEditor::updateLineNumberArea);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, &CodeEditor::highlightCurrentLine);

    updateLineNumberAreaWidth();
    highlightCurrentLine();
}

void CodeEditor::setLineNumbersVisible(bool on)
{
    m_lineNumbersOn = on;
    m_lineNumberArea->setVisible(on);
    updateLineNumberAreaWidth();
}

int CodeEditor::lineNumberAreaWidth() const
{
    if (!m_lineNumbersOn)
        return 0;

    int digits = 1;
    const int maxLine = qMax(1, blockCount());
    for (int max = maxLine; max >= 10; max /= 10)
        ++digits;

    return 14 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * digits;
}

void CodeEditor::updateLineNumberAreaWidth()
{
    setViewportMargins(lineNumberAreaWidth(), 0, 0, 0);
}

void CodeEditor::updateLineNumberArea(const QRect &rect, int dy)
{
    if (dy)
        m_lineNumberArea->scroll(0, dy);
    else
        m_lineNumberArea->update(0, rect.y(), m_lineNumberArea->width(), rect.height());

    if (rect.contains(viewport()->rect()))
        updateLineNumberAreaWidth();
}

void CodeEditor::resizeEvent(QResizeEvent *e)
{
    QPlainTextEdit::resizeEvent(e);
    const QRect cr = contentsRect();
    m_lineNumberArea->setGeometry(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height());
}

void CodeEditor::highlightCurrentLine()
{
    QList<QTextEdit::ExtraSelection> selections;
    if (!isReadOnly()) {
        QTextEdit::ExtraSelection selection;
        const bool dark = Theme::instance()->isDark();
        selection.format.setBackground(dark ? QColor(255, 255, 255, 12) : QColor(0, 0, 0, 14));
        selection.format.setProperty(QTextFormat::FullWidthSelection, true);
        selection.cursor = textCursor();
        selection.cursor.clearSelection();
        selections.append(selection);
    }
    setExtraSelections(selections);
}

void CodeEditor::repaintLineNumberArea()
{
    m_lineNumberArea->update();
}
