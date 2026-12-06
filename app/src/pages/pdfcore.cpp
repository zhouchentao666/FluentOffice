#include "pdfcore.h"

#include <QFile>
#include <QRect>

#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

namespace {

QRectF toRectF(const fz_rect &r)
{
    return QRectF(r.x0, r.y0, r.x1 - r.x0, r.y1 - r.y0);
}

fz_rect toFzRect(const QRectF &r)
{
    return fz_make_rect(float(r.left()), float(r.top()),
                        float(r.right()), float(r.bottom()));
}

/// 视图空间点（旋转页，y 向下）→ PDF 用户空间（未旋转，y 向上）：
/// fitz 页面空间 = PDF 用户空间 × ctm（pdf_page_transform 给出），
/// 所以反过来：pdf = fitz × ctm⁻¹。
QList<QRectF> mapRectsViaInverseCtm(const QList<QRectF> &rects, fz_matrix ctm)
{
    fz_matrix inv = fz_invert_matrix(ctm);
    QList<QRectF> out;
    out.reserve(rects.size());
    for (const QRectF &r : rects) {
        const fz_rect fr = fz_transform_rect(toFzRect(r), inv);
        out.append(toRectF(fr));
    }
    return out;
}

} // namespace

// ============================ 生命周期 ============================

PdfCore::PdfCore(QObject *parent)
    : QObject(parent)
{
    moveToThread(&m_worker);
    m_worker.start();
}

PdfCore::~PdfCore()
{
    m_worker.quit();
    m_worker.wait(3000);
    // 事件循环已停，无并发访问；此处（GUI 线程）安全清理
    dropDocument();
    if (m_ctx) {
        fz_drop_context(m_ctx);
        m_ctx = nullptr;
    }
}

// ============================ 公开 API（跨线程排队） ============================

void PdfCore::open(const QString &path)
{
    QMetaObject::invokeMethod(this, [this, path] { doOpen(path); }, Qt::QueuedConnection);
}

void PdfCore::renderPage(int page, double zoom, double dpr)
{
    QMetaObject::invokeMethod(this, [this, page, zoom, dpr] { doRenderPage(page, zoom, dpr); },
                              Qt::QueuedConnection);
}

void PdfCore::search(const QString &query)
{
    QMetaObject::invokeMethod(this, [this, query] { doSearch(query); }, Qt::QueuedConnection);
}

void PdfCore::rotatePage(int page, int deg)
{
    QMetaObject::invokeMethod(this, [this, page, deg] { doRotatePage(page, deg); },
                              Qt::QueuedConnection);
}

void PdfCore::deletePage(int page)
{
    QMetaObject::invokeMethod(this, [this, page] { doDeletePage(page); }, Qt::QueuedConnection);
}

void PdfCore::insertBlankPage(int at, double w, double h)
{
    QMetaObject::invokeMethod(this, [this, at, w, h] { doInsertBlankPage(at, w, h); },
                              Qt::QueuedConnection);
}

void PdfCore::addHighlight(int page, const QList<QRectF> &rects, const QColor &color)
{
    QMetaObject::invokeMethod(this, [this, page, rects, color] { doAddHighlight(page, rects, color); },
                              Qt::QueuedConnection);
}

void PdfCore::addText(int page, const QPointF &pos, const QString &text, double size)
{
    QMetaObject::invokeMethod(this, [this, page, pos, text, size] { doAddText(page, pos, text, size); },
                              Qt::QueuedConnection);
}

void PdfCore::saveTo(const QString &path)
{
    QMetaObject::invokeMethod(this, [this, path] { doSaveTo(path); }, Qt::QueuedConnection);
}

void PdfCore::closeDoc()
{
    QMetaObject::invokeMethod(this, [this] { doCloseDoc(); }, Qt::QueuedConnection);
}

// ============================ 工作线程实现 ============================

void PdfCore::doOpen(const QString &path)
{
    dropDocument();
    QString error;
    if (!ensureDocument(path, &error)) {
        emit opened(false, error, {});
        return;
    }
    emit opened(true, QString(), gatherPages());
}

bool PdfCore::ensureDocument(const QString &path, QString *error)
{
    if (!m_ctx) {
        m_ctx = fz_new_context(nullptr, nullptr, 256 << 20);
        if (!m_ctx) {
            *error = QStringLiteral("MuPDF 上下文创建失败");
            return false;
        }
        fz_register_document_handlers(m_ctx);
    }
    // 读入内存后走流式打开：行为稳定，不依赖内部 CRT 的文件打开。
    // 注意 fz_open_memory 不拷贝缓冲区，数据必须随文档存续（m_docData 成员持有）
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        *error = QStringLiteral("无法读取文件：%1").arg(path);
        return false;
    }
    m_docData = f.readAll();
    f.close();

    fz_stream *stm = fz_open_memory(m_ctx, reinterpret_cast<const unsigned char *>(m_docData.constData()),
                                    size_t(m_docData.size()));
    fz_try (m_ctx)
        m_doc = pdf_open_document_with_stream(m_ctx, stm);
    fz_always (m_ctx)
        fz_drop_stream(m_ctx, stm);
    fz_catch (m_ctx) {
        *error = QString::fromUtf8(fz_caught_message(m_ctx));
        m_doc = nullptr;
        return false;
    }
    if (!m_doc) {
        *error = QStringLiteral("不是有效的 PDF 文件");
        return false;
    }
    m_openPath = path;
    return true;
}

void PdfCore::dropDocument()
{
    if (m_doc) {
        fz_drop_document(m_ctx, &m_doc->super);
        m_doc = nullptr;
    }
    m_docData.clear();   // 文档已关，缓冲可释放
    m_openPath.clear();
}

QVector<PdfCore::PageInfo> PdfCore::gatherPages() const
{
    // 任何 MuPDF 异常都不能逃出这里（否则 abort → 闪退）：
    // 单页损坏时用 A4 兜底，保证文档能打开
    QVector<PageInfo> pages;
    int n = 0;
    fz_try (m_ctx)
        n = pdf_count_pages(m_ctx, m_doc);
    fz_catch (m_ctx)
        return pages;
    pages.reserve(n);
    for (int i = 0; i < n; ++i) {
        fz_try (m_ctx) {
            pdf_page *pg = pdf_load_page(m_ctx, m_doc, i);
            fz_rect bounds = pdf_bound_page(m_ctx, pg, FZ_CROP_BOX);
            pages.append({ bounds.x1 - bounds.x0, bounds.y1 - bounds.y0,
                           ((pdf_dict_get_int(m_ctx, pg->obj, PDF_NAME(Rotate)) % 360) + 360) % 360 });
            pdf_drop_page(m_ctx, pg);
        }
        fz_catch (m_ctx) {
            pages.append({ 595, 842, 0 });   // 坏页兜底
        }
    }
    return pages;
}

void PdfCore::doRenderPage(int page, double zoom, double dpr)
{
    if (!m_doc)
        return;
    const double scale = zoom * dpr;

    QImage image;
    fz_try (m_ctx) {
        if (page < 0 || page >= pdf_count_pages(m_ctx, m_doc))
            return;
        pdf_page *pg = pdf_load_page(m_ctx, m_doc, page);
        fz_rect bounds = pdf_bound_page(m_ctx, pg, FZ_CROP_BOX);
        fz_matrix ctm = fz_pre_scale(fz_identity, float(scale), float(scale));
        fz_irect ib = fz_round_rect(fz_transform_rect(bounds, ctm));
        fz_pixmap *pix = fz_new_pixmap_with_bbox(m_ctx, fz_device_bgr(m_ctx), ib, nullptr, 0);
        fz_clear_pixmap_with_value(m_ctx, pix, 0xff);
        fz_device *dev = fz_new_draw_device(m_ctx, ctm, pix);
        fz_run_page(m_ctx, &pg->super, dev, fz_identity, nullptr);
        fz_close_device(m_ctx, dev);
        fz_drop_device(m_ctx, dev);
        // MuPDF bgr（n=3，无 alpha）按 B,G,R 紧密排列 → Format_BGR888 直接映射
        const int stride = fz_pixmap_stride(m_ctx, pix);
        image = QImage(pix->samples, pix->w, pix->h, stride, QImage::Format_BGR888).copy();
        fz_drop_pixmap(m_ctx, pix);
        pdf_drop_page(m_ctx, pg);
    }
    fz_catch (m_ctx) {
        emit pageRendered(page, zoom, dpr, QImage());   // 失败：空图占位
        return;
    }
    emit pageRendered(page, zoom, dpr, image);
}

void PdfCore::doSearch(const QString &query)
{
    if (!m_doc || query.isEmpty()) {
        emit searchFinished(false, QStringLiteral("文档未打开"), {});
        return;
    }
    QHash<int, QList<QRectF>> hits;
    const QByteArray needle = query.toUtf8();
    fz_try (m_ctx) {
        const int n = pdf_count_pages(m_ctx, m_doc);
        for (int i = 0; i < n; ++i) {
            pdf_page *pg = pdf_load_page(m_ctx, m_doc, i);
            fz_quad quads[64];
            int mark = 0;
            for (;;) {
                const int got = fz_search_page(m_ctx, &pg->super, needle.constData(), &mark, quads, 64);
                if (got <= 0)
                    break;
                for (int q = 0; q < got; ++q) {
                    const fz_rect r = fz_rect_from_quad(quads[q]);
                    hits[i].append(toRectF(r));
                }
                if (got < 64)
                    break;
            }
            pdf_drop_page(m_ctx, pg);
        }
    }
    fz_catch (m_ctx) {
        emit searchFinished(false, QString::fromUtf8(fz_caught_message(m_ctx)), {});
        return;
    }
    emit searchFinished(true, QString(), hits);
}

void PdfCore::doRotatePage(int page, int deg)
{
    if (!m_doc)
        return;
    fz_try (m_ctx) {
        pdf_page *pg = pdf_load_page(m_ctx, m_doc, page);
        const int rot = pdf_dict_get_int(m_ctx, pg->obj, PDF_NAME(Rotate));
        pdf_dict_put_int(m_ctx, pg->obj, PDF_NAME(Rotate), ((rot + deg) % 360 + 360) % 360);
        pdf_drop_page(m_ctx, pg);
    }
    fz_catch (m_ctx) {
        emit structureChanged(false, QString::fromUtf8(fz_caught_message(m_ctx)), {});
        return;
    }
    emit structureChanged(true, QString(), gatherPages());
}

void PdfCore::doDeletePage(int page)
{
    if (!m_doc)
        return;
    fz_try (m_ctx)
        pdf_delete_page(m_ctx, m_doc, page);
    fz_catch (m_ctx) {
        emit structureChanged(false, QString::fromUtf8(fz_caught_message(m_ctx)), {});
        return;
    }
    emit structureChanged(true, QString(), gatherPages());
}

void PdfCore::doInsertBlankPage(int at, double w, double h)
{
    if (!m_doc)
        return;
    fz_try (m_ctx) {
        pdf_obj *pagesRoot = pdf_dict_getl(m_ctx, pdf_trailer(m_ctx, m_doc),
                                           PDF_NAME(Root), PDF_NAME(Pages), nullptr);
        pdf_obj *newp = pdf_new_dict(m_ctx, m_doc, 4);
        pdf_dict_put(m_ctx, newp, PDF_NAME(Type), PDF_NAME(Page));
        if (pagesRoot)
            pdf_dict_put(m_ctx, newp, PDF_NAME(Parent), pagesRoot);
        pdf_obj *mb = pdf_new_array(m_ctx, m_doc, 4);
        pdf_array_push_real(m_ctx, mb, 0);
        pdf_array_push_real(m_ctx, mb, 0);
        pdf_array_push_real(m_ctx, mb, w);
        pdf_array_push_real(m_ctx, mb, h);
        pdf_dict_put(m_ctx, newp, PDF_NAME(MediaBox), mb);
        pdf_drop_obj(m_ctx, mb);
        pdf_insert_page(m_ctx, m_doc, at, newp);
        pdf_drop_obj(m_ctx, newp);
    }
    fz_catch (m_ctx) {
        emit structureChanged(false, QString::fromUtf8(fz_caught_message(m_ctx)), {});
        return;
    }
    emit structureChanged(true, QString(), gatherPages());
}

QList<QRectF> PdfCore::viewRectsToPdfSpace(int page, const QList<QRectF> &viewRects, QString *error) const
{
    QList<QRectF> out;
    fz_matrix ctm = fz_identity;
    fz_try (m_ctx) {
        pdf_page *pg = pdf_load_page(m_ctx, m_doc, page);
        fz_rect mediabox;
        pdf_page_transform(m_ctx, pg, &mediabox, &ctm);
        pdf_drop_page(m_ctx, pg);
    }
    fz_catch (m_ctx) {
        *error = QString::fromUtf8(fz_caught_message(m_ctx));
        return out;
    }
    out = mapRectsViaInverseCtm(viewRects, ctm);
    return out;
}

void PdfCore::doAddHighlight(int page, const QList<QRectF> &rects, const QColor &color)
{
    if (!m_doc || rects.isEmpty())
        return;
    QString error;
    const QList<QRectF> pdfRects = viewRectsToPdfSpace(page, rects, &error);
    if (pdfRects.isEmpty()) {
        emit editFinished(page, false, error);
        return;
    }
    fz_try (m_ctx) {
        pdf_page *pg = pdf_load_page(m_ctx, m_doc, page);
        pdf_annot *annot = pdf_create_annot(m_ctx, pg, PDF_ANNOT_HIGHLIGHT);
        QVector<fz_quad> quads;
        quads.reserve(pdfRects.size());
        for (const QRectF &r : pdfRects) {
            fz_quad q;
            q.ul = fz_make_point(float(r.left()), float(r.top()));
            q.ur = fz_make_point(float(r.right()), float(r.top()));
            q.ll = fz_make_point(float(r.left()), float(r.bottom()));
            q.lr = fz_make_point(float(r.right()), float(r.bottom()));
            quads.append(q);
        }
        pdf_set_annot_quad_points(m_ctx, annot, quads.size(), quads.constData());
        const float c[3] = { float(color.redF()), float(color.greenF()), float(color.blueF()) };
        pdf_set_annot_color(m_ctx, annot, 3, c);
        pdf_update_annot(m_ctx, annot);
        pdf_drop_page(m_ctx, pg);
    }
    fz_catch (m_ctx) {
        emit editFinished(page, false, QString::fromUtf8(fz_caught_message(m_ctx)));
        return;
    }
    emit editFinished(page, true, QString());
}

void PdfCore::doAddText(int page, const QPointF &pos, const QString &text, double size)
{
    if (!m_doc || text.isEmpty())
        return;
    // 点击点 → 视图空间文本框（宽度 260pt，高按行数估算，与原引擎行为一致）
    const int lines = text.split(QLatin1Char('\n')).size();
    const QRectF viewRect(pos.x(), pos.y(), 260.0, qMax(30.0, 16.0 * lines + 14.0));
    QString error;
    const QList<QRectF> pdfRects = viewRectsToPdfSpace(page, {viewRect}, &error);
    if (pdfRects.isEmpty()) {
        emit editFinished(page, false, error);
        return;
    }
    fz_try (m_ctx) {
        pdf_page *pg = pdf_load_page(m_ctx, m_doc, page);
        pdf_annot *annot = pdf_create_annot(m_ctx, pg, PDF_ANNOT_FREE_TEXT);
        pdf_set_annot_rect(m_ctx, annot, toFzRect(pdfRects.first()));
        pdf_set_annot_contents(m_ctx, annot, text.toUtf8().constData());
        const float black[3] = { 0, 0, 0 };
        pdf_set_annot_default_appearance(m_ctx, annot, "Helv", float(size), 3, black);
        pdf_update_annot(m_ctx, annot);
        pdf_drop_page(m_ctx, pg);
    }
    fz_catch (m_ctx) {
        emit editFinished(page, false, QString::fromUtf8(fz_caught_message(m_ctx)));
        return;
    }
    emit editFinished(page, true, QString());
}

void PdfCore::doSaveTo(const QString &path)
{
    if (!m_doc) {
        emit saveFinished(false, QStringLiteral("文档未打开"));
        return;
    }
    fz_try (m_ctx) {
        pdf_write_options opts;
        pdf_init_write_options(m_ctx, &opts);
        pdf_save_document(m_ctx, m_doc, path.toLocal8Bit().constData(), &opts);
    }
    fz_catch (m_ctx) {
        emit saveFinished(false, QString::fromUtf8(fz_caught_message(m_ctx)));
        return;
    }
    emit saveFinished(true, QString());
}

void PdfCore::doCloseDoc()
{
    dropDocument();
}
