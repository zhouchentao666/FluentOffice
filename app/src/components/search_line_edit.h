#ifndef FLUENTOFFICE_SEARCHLINEEDIT_H
#define FLUENTOFFICE_SEARCHLINEEDIT_H

#include <QLineEdit>

/**
 * 单行输入框 —— 类名与 line_edit.qss 的 `LineEdit` 选择器一致，
 * 拷贝自原库的 qss 全局应用时直接命中。
 */
class LineEdit : public QLineEdit
{
    Q_OBJECT

public:
    explicit LineEdit(QWidget *parent = nullptr) : QLineEdit(parent)
    {
        setFixedHeight(30);
    }
};

/**
 * 搜索框 —— 对应原库 SearchLineEdit（自绘 qss）。
 */
class SearchLineEdit : public QLineEdit
{
    Q_OBJECT

public:
    explicit SearchLineEdit(QWidget *parent = nullptr);

signals:
    void searchRequested(const QString &text);

private:
    void onEditingFinished();
};

#endif // FLUENTOFFICE_SEARCHLINEEDIT_H
