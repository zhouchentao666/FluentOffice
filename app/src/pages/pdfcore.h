#ifndef FLUENTOFFICE_PDFCORE_H
#define FLUENTOFFICE_PDFCORE_H

#include <QColor>
#include <QHash>
#include <QImage>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QThread>
#include <QVector>

struct pdf_document;
struct fz_context;

/**
 * MuPDF 引擎封装（纯 C++，进程内渲染，参考 SweetPDF 的 core 边界设计）：
 *   - PdfCore 对象整体 moveToThread 到一个工作线程，所有 fz_/pdf_ 调用
 *     都在该线程串行执行（MuPDF 非线程安全，单线程无锁即可）；
 *     GUI 线程通过普通方法调用 → 队列化到工作线程 → 信号返回结果。
 *   - 坐标约定：
 *       * "视图空间" = 点（1/72"）× zoom，y 向下，原点页面左上；
 *         旋转页的宽高已经是旋转后的（fz_bound_page 语义）。
 *       * MuPDF 内部 PDF 用户空间（y 向上、未旋转）只在引擎内转换，
 *         对外一律暴露视图空间。
 *   - 渲染：pixmap 直接写入 QImage 缓冲（BGR 无 alpha → Format_RGB32），
 *     分辨率 = zoom × dpr，避免高分屏发虚。
 */
class PdfCore : public QObject
{
    Q_OBJECT

public:
    /// 页面几何（点；旋转页 w/h 为旋转后尺寸）
    struct PageInfo {
        double w = 0, h = 0;
        int rot = 0;
    };

    explicit PdfCore(QObject *parent = nullptr);
    ~PdfCore() override;

    // ---- 以下方法线程安全：内部排队到工作线程执行 ----
    void open(const QString &path);
    void renderPage(int page, double zoom, double dpr);
    void search(const QString &query);
    void rotatePage(int page, int deg);
    void deletePage(int page);
    void insertBlankPage(int at, double w, double h);
    /// rects：视图空间（点）高亮矩形（可多条，合成一个注释）
    void addHighlight(int page, const QList<QRectF> &rects, const QColor &color);
    /// pos：视图空间点击点；text 为要插入的文字（支持中文，FreeText 注释）
    void addText(int page, const QPointF &pos, const QString &text, double size);
    void saveTo(const QString &path);
    void closeDoc();

signals:
    void opened(bool ok, const QString &error, const QVector<PdfCore::PageInfo> &pages);
    void pageRendered(int page, double zoom, double dpr, const QImage &image);
    void searchFinished(bool ok, const QString &error, const QHash<int, QList<QRectF>> &hits);
    void structureChanged(bool ok, const QString &error, const QVector<PdfCore::PageInfo> &pages);
    void editFinished(int page, bool ok, const QString &error);
    void saveFinished(bool ok, const QString &error);

private slots:
    // 工作线程内的实际实现（由公开方法 invokeMethod 队列调用）
    void doOpen(const QString &path);
    void doRenderPage(int page, double zoom, double dpr);
    void doSearch(const QString &query);
    void doRotatePage(int page, int deg);
    void doDeletePage(int page);
    void doInsertBlankPage(int at, double w, double h);
    void doAddHighlight(int page, const QList<QRectF> &rects, const QColor &color);
    void doAddText(int page, const QPointF &pos, const QString &text, double size);
    void doSaveTo(const QString &path);
    void doCloseDoc();

private:
    /// 打开文件（读入内存流，规避个别构建的 CRT 文件问题；PDF 与纯文本通用）
    bool ensureDocument(const QString &path, QString *error);
    void dropDocument();
    QVector<PdfCore::PageInfo> gatherPages() const;
    /// 视图空间（点，旋转页）→ PDF 用户空间（未旋转，y 向上）
    QList<QRectF> viewRectsToPdfSpace(int page, const QList<QRectF> &viewRects, QString *error) const;

    QThread m_worker;
    fz_context *m_ctx = nullptr;
    pdf_document *m_doc = nullptr;
    QByteArray m_docData;   ///< fz_open_memory 不拷贝缓冲区：文档存续期间必须保持存活
    QString m_openPath;
};

#endif // FLUENTOFFICE_PDFCORE_H
