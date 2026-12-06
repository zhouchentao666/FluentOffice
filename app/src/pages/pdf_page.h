#ifndef FLUENTOFFICE_PDFPAGE_H
#define FLUENTOFFICE_PDFPAGE_H

#include <QHash>
#include <QLabel>
#include <QList>
#include <QPointer>
#include <QWidget>

#include <functional>

class QMenuBar;
class QScrollArea;
class QVBoxLayout;

#include "pdfcore.h"

/**
 * PDF 编辑页（MuPDF 纯 C++ 进程内引擎，参考 SweetPDF 的 core 封装与 PDF4QT 的交互）：
 *   - 打开/连续滚动浏览、缩放（Ctrl+滚轮/菜单/适应宽度）、跳页
 *   - 编辑：页面旋转/删除/插入空白页、框选高亮、点击加文字、搜索高亮
 *   - 工作副本机制：打开即复制到 %TEMP%，所有编辑作用于副本，
 *     保存/另存为时写回
 *   - 渲染：PdfCore 工作线程异步渲染（进程内 MuPDF，单页毫秒级），
 *     带 LRU 位图缓存与在途去重
 *
 * 坐标一律用"视图空间"（点 × zoom，y 向下）；MuPDF 的 PDF 用户空间
 * 换算在 pdfcore.cpp 内部完成。
 */
class PdfPage : public QWidget
{
    Q_OBJECT

public:
    explicit PdfPage(const QString &filePath, QWidget *parent = nullptr);
    ~PdfPage() override;

    QString filePath() const { return m_filePath; }
    bool isModified() const { return m_dirty; }
    /// 标签页标题：文件名（未保存改动加 *）
    QString displayTitle() const;
    /// 保存（工作副本写回原路径；理论上 PDF 总有路径，保底另存为）。返回是否成功
    bool saveOrAsk();
    /// 主题变化：重刷配色
    void refreshTheme();

signals:
    /// 标题或修改状态变化（含 * 前缀逻辑），主窗口更新标签文本
    void tabTitleChanged(const QString &title);
    /// 另存为成功后路径变化
    void filePathChanged(const QString &path);
    /// 菜单"退出"= 关闭本标签
    void closeRequested();

protected:
    void resizeEvent(QResizeEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private slots:
    void onOpened(bool ok, const QString &error, const QVector<PdfCore::PageInfo> &pages);
    void onPageRendered(int page, double zoom, double dpr, const QImage &image);
    void onSearchFinished(bool ok, const QString &error, const QHash<int, QList<QRectF>> &hits);
    void onStructureChanged(bool ok, const QString &error, const QVector<PdfCore::PageInfo> &pages);
    void onEditFinished(int page, bool ok, const QString &error);

private:
    /// 单页视图：位图 + 搜索高亮叠加 + 高亮工具拖框交互
    class PageView : public QLabel
    {
    public:
        PageView(int index, PdfPage *owner);
        int index() const { return m_index; }
        void setZoom(double zoom);
        void setPixmapScaled(const QPixmap &pm);
        void setSearchRects(const QList<QRectF> &rects) { m_searchRects = rects; update(); }
        void clearSearchRects() { m_searchRects.clear(); update(); }

    protected:
        void paintEvent(QPaintEvent *e) override;
        void mousePressEvent(QMouseEvent *e) override;
        void mouseMoveEvent(QMouseEvent *e) override;
        void mouseReleaseEvent(QMouseEvent *e) override;
        void wheelEvent(QWheelEvent *e) override;

    private:
        QPointF toPdfPoint(const QPointF &px) const;   ///< 像素 → 视图点
        QRectF toPdfRect(const QRectF &px) const;

        int m_index;
        double m_zoom = 1.0;
        QList<QRectF> m_searchRects;   ///< 视图点坐标
        QRectF m_dragRectPx;           ///< 高亮拖拽预览（像素）
        bool m_dragging = false;
        QPointF m_dragStartPx;
    };

    friend class PageView;   // 访问 m_tool / placeHighlight / placeTextAnnotation / zoomStep

    enum class Tool { Select, Highlight, Text };

    void buildUi();
    void buildMenus();
    void buildStatusBar();
    void setTool(Tool tool);
    void relayoutPages();
    void requestRender(int page, PageView *view, double zoom);
    void renderVisible();
    void loadDocumentInfo();
    /// 编辑防抖：置 busy 后发出引擎调用（结果经 structureChanged/editFinished 返回）
    void applyStructureEdit(const std::function<void()> &issue);
    void markDirty();
    void updateTitle();
    void updateStatus();
    void scrollToPage(int page);
    int currentVisiblePage() const;
    void currentVisiblePage(int *first, int *last) const;
    /// 手动缩放（关闭适应宽度模式）
    void zoomStep(int dir);
    void setZoom(double zoom);
    /// 适应宽度（进入并保持适应模式：视口变化时自动重算）
    void applyFitWidth();
    void applyZoom(double zoom);
    void runSearch();
    void nextHit();
    void clearSearch();
    void placeHighlight(int page, const QRectF &pdfRect);
    void placeTextAnnotation(int page, const QPointF &pdfPt);
    /// 沿父链向上找所属 PdfPage（PageView 被重父化到 scrollarea viewport）
    static PdfPage *ownerPage(QObject *from);
    /// 打开文件的工作副本路径（%TEMP%\FluentOfficePdf\...）
    static QString makeWorkCopy(const QString &src);

    QMenuBar *m_menuBar = nullptr;
    QScrollArea *m_scroll = nullptr;
    QWidget *m_pagesHost = nullptr;
    QVBoxLayout *m_pagesLayout = nullptr;
    QWidget *m_statusBar = nullptr;
    QLabel *m_pageLabel = nullptr;
    QLabel *m_zoomLabel = nullptr;
    QLabel *m_stateLabel = nullptr;

    QAction *m_actHighlight = nullptr;
    QAction *m_actText = nullptr;

    PdfCore *m_core = nullptr;            ///< MuPDF 引擎（工作线程）
    QString m_filePath;      ///< 原始文件（保存目标）
    QString m_workPath;      ///< 工作副本（渲染与编辑都作用于此）
    bool m_dirty = false;
    bool m_loadFailed = false;
    bool m_fitMode = true;   ///< 适应宽度模式（默认开；手动缩放后关）

    double m_zoom = 1.0;
    Tool m_tool = Tool::Select;
    int m_pageCount = 0;
    QVector<PdfCore::PageInfo> m_geoms;
    QList<QPointer<PageView>> m_views;

    QHash<QString, QPixmap> m_cache;      ///< 位图缓存 key = page_zoom_dpr
    QList<QString> m_cacheOrder;
    struct InFlight { int page; double zoom; double dpr; };   ///< 在途渲染去重
    QList<InFlight> m_inflight;
    bool m_busyEdit = false;              ///< 结构/注释编辑进行中（按钮防抖）

    QList<QPair<int, QRectF>> m_hits;     ///< 搜索结果（视图点坐标）
    int m_hitCursor = -1;
};

#endif // FLUENTOFFICE_PDFPAGE_H
