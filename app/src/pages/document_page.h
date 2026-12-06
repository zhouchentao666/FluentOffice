#ifndef FLUENTOFFICE_DOCUMENTPAGE_H
#define FLUENTOFFICE_DOCUMENTPAGE_H

#include <QWidget>

class QLabel;
class PrimaryPushButton;

/**
 * 文档页占位 —— 后续在此实现编辑器。
 */
class DocumentPage : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentPage(const QString &title, QWidget *parent = nullptr);

    void setTitle(const QString &title);
    QString title() const { return m_title; }

signals:
    void backToHomeRequested();

private:
    QString m_title;
    QLabel *m_titleLabel = nullptr;
    PrimaryPushButton *m_backButton = nullptr;
};

#endif // FLUENTOFFICE_DOCUMENTPAGE_H
