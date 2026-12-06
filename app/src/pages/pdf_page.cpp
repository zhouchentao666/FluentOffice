#include "pdf_page.h"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPointer>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <QtMath>

#include "../app/theme.h"
#include "../components/fluent_dialog.h"
#include "../components/fluent_menu.h"

// ============================ 工具函数 ============================

namespace {

/// 工作副本目录：%TEMP%\FluentOfficePdf
QString pdfTempDir()
{
    const QString dir = QDir::temp().filePath(QStringLiteral("FluentOfficePdf"));
    QDir().mkpath(dir);
    return dir;
}

QString cacheKey(int page, double zoom, double dpr)
{
    return QStringLiteral("%1_%2_%3").arg(page).arg(qRound(zoom * 100.0)).arg(qRound(dpr * 100.0));
}

} // namespace

// ============================ PageView ============================

PdfPage::PageView::PageView(int index, PdfPage *owner)
    : QLabel(owner), m_index(index)
{
    setAlignment(Qt::AlignCenter);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMouseTracking(true);
}

void PdfPage::PageView::setZoom(double zoom)
{
    m_zoom = zoom;
}

void PdfPage::PageView::setPixmapScaled(const QPixmap &pm)
{
    QLabel::setPixmap(pm);
    update();
}

QPointF PdfPage::PageView::toPdfPoint(const QPointF &px) const
{
    return QPointF(px.x() / m_zoom, px.y() / m_zoom);
}

QRectF PdfPage::PageView::toPdfRect(const QRectF &px) const
{
    return QRectF(px.left() / m_zoom, px.top() / m_zoom,
                  px.width() / m_zoom, px.height() / m_zoom);
}

void PdfPage::PageView::paintEvent(QPaintEvent *e)
{
    Q_UNUSED(e)
    QPainter p(this);
    const QPixmap pm = QLabel::pixmap();   // Qt 6.9+ 按值返回
    if (!pm.isNull()) {
        // 位图铺满整个视图：不留空白边，不画任何边框
        p.drawPixmap(QRect(0, 0, width(), height()), pm);
    } else {
        p.fillRect(rect(), QColor(0xf5, 0xf5, 0xf5));
        p.setPen(palette().color(QPalette::PlaceholderText));
        p.drawText(rect(), Qt::AlignCenter, tr("渲染中…"));
    }

    // 搜索结果高亮（视图点 → 像素）
    if (!m_searchRects.isEmpty()) {
        QColor c(255, 210, 0, 90);
        p.setPen(Qt::NoPen);
        for (const QRectF &r : m_searchRects)
            p.fillRect(QRectF(r.left() * m_zoom, r.top() * m_zoom,
                              r.width() * m_zoom, r.height() * m_zoom), c);
    }
    // 高亮工具拖拽预览
    if (m_dragging && !m_dragRectPx.isNull()) {
        QPen pen(QColor(0xe1, 0x9c, 0x0a), 1.5, Qt::DashLine);
        p.setPen(pen);
        p.setBrush(QColor(255, 210, 0, 40));
        p.drawRect(m_dragRectPx);
    }
}

void PdfPage::PageView::mousePressEvent(QMouseEvent *e)
{
    auto *page = PdfPage::ownerPage(this);
    if (!page)
        return;
    if (page->m_tool == Tool::Highlight && e->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragStartPx = e->position();
        m_dragRectPx = QRectF();
        update();
        return;
    }
    if (page->m_tool == Tool::Text && e->button() == Qt::LeftButton) {
        page->placeTextAnnotation(m_index, toPdfPoint(e->position()));
        return;
    }
    QLabel::mousePressEvent(e);
}

void PdfPage::PageView::mouseMoveEvent(QMouseEvent *e)
{
    if (m_dragging) {
        m_dragRectPx = QRectF(m_dragStartPx, e->position()).normalized();
        update();
        return;
    }
    QLabel::mouseMoveEvent(e);
}

void PdfPage::PageView::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_dragging && e->button() == Qt::LeftButton) {
        m_dragging = false;
        const QRectF r = m_dragRectPx;
        m_dragRectPx = QRectF();
        update();
        auto *page = PdfPage::ownerPage(this);
        if (!page)
            return;
        // 太小的框视作误操作
        if (r.width() >= 4 && r.height() >= 4)
            page->placeHighlight(m_index, toPdfRect(r));
        return;
    }
    QLabel::mouseReleaseEvent(e);
}

void PdfPage::PageView::wheelEvent(QWheelEvent *e)
{
    auto *page = PdfPage::ownerPage(this);
    if (page && (e->modifiers() & Qt::ControlModifier)) {
        page->zoomStep(e->angleDelta().y() > 0 ? 1 : -1);
        e->accept();
        return;
    }
    e->ignore();   // 交给 QScrollArea 滚动
}

// ============================ PdfPage ============================

PdfPage *PdfPage::ownerPage(QObject *from)
{
    for (QObject *o = from; o; o = o->parent()) {
        if (auto *page = qobject_cast<PdfPage *>(o))
            return page;
    }
    return nullptr;
}

PdfPage::PdfPage(const QString &filePath, QWidget *parent)
    : QWidget(parent), m_filePath(filePath)
{
    buildUi();
    buildMenus();
    buildStatusBar();
    connect(Theme::instance(), &Theme::themeChanged, this, &PdfPage::refreshTheme);

    m_workPath = makeWorkCopy(m_filePath);
    loadDocumentInfo();
    refreshTheme();
    updateStatus();
}

PdfPage::~PdfPage() = default;

QString PdfPage::displayTitle() const
{
    const QString name = QFileInfo(m_filePath).fileName();
    return m_dirty ? name + QStringLiteral(" *") : name;
}

void PdfPage::updateTitle()
{
    emit tabTitleChanged(displayTitle());
}

void PdfPage::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_menuBar = new QMenuBar(this);
    root->addWidget(m_menuBar);

    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);          // 背景铺满视口，两侧无空白
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setAlignment(Qt::AlignHCenter);
    m_scroll->setFocusPolicy(Qt::StrongFocus);
    root->addWidget(m_scroll, 1);

    m_pagesHost = new QWidget(m_scroll);
    m_pagesLayout = new QVBoxLayout(m_pagesHost);
    m_pagesLayout->setContentsMargins(16, 16, 16, 16);
    m_pagesLayout->setSpacing(12);
    m_pagesLayout->addStretch(1);
    m_scroll->setWidget(m_pagesHost);

    // 滚动即渲染新进入视口的页面 + 刷新页码
    connect(m_scroll->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int) {
        renderVisible();
        updateStatus();
    });

    m_statusBar = new QWidget(this);
    root->addWidget(m_statusBar);

    m_core = new PdfCore(this);
    connect(m_core, &PdfCore::opened, this, &PdfPage::onOpened);
    connect(m_core, &PdfCore::pageRendered, this, &PdfPage::onPageRendered);
    connect(m_core, &PdfCore::searchFinished, this, &PdfPage::onSearchFinished);
    connect(m_core, &PdfCore::structureChanged, this, &PdfPage::onStructureChanged);
    connect(m_core, &PdfCore::editFinished, this, &PdfPage::onEditFinished);
}

void PdfPage::buildMenus()
{
    const auto style = QStringLiteral("QMenuBar { font-size: 13px; }");
    m_menuBar->setStyleSheet(style);

    // ---------------- 文件(F) ----------------
    auto *fileMenu = new FluentMenu(tr("文件(&F)"), this);
    m_menuBar->addMenu(fileMenu);
    fileMenu->addAction(tr("保存(&S)"), QKeySequence::Save, this, [this] { saveOrAsk(); });
    fileMenu->addAction(tr("另存为(&A)…"), QKeySequence::SaveAs, this, [this] {
        // saveOrAsk 内部对无有效路径的分支即另存为；这里强制走另存为
        const QString old = m_filePath;
        m_filePath.clear();
        const bool ok = saveOrAsk();
        if (!ok)
            m_filePath = old;
    });
    fileMenu->addSeparator();
    fileMenu->addAction(tr("关闭标签(&C)"), this, [this] { emit closeRequested(); });

    // ---------------- 视图(V) ----------------
    auto *viewMenu = new FluentMenu(tr("视图(&V)"), this);
    m_menuBar->addMenu(viewMenu);
    viewMenu->addAction(tr("放大(&I)"), QKeySequence::ZoomIn, this, [this] { zoomStep(1); });
    viewMenu->addAction(tr("缩小(&O)"), QKeySequence::ZoomOut, this, [this] { zoomStep(-1); });
    viewMenu->addAction(tr("适应宽度(&W)"), QKeySequence(tr("Ctrl+2")), this, [this] {
        applyFitWidth();   // 重新进入适应宽度模式（随窗口变化保持）
    });
    viewMenu->addAction(tr("实际大小(&1)"), QKeySequence(tr("Ctrl+1")), this, [this] { setZoom(1.0); });
    viewMenu->addSeparator();
    viewMenu->addAction(tr("跳到页(&G)…"), QKeySequence(tr("Ctrl+G")), this, [this] {
        bool ok = false;
        const int p = QInputDialog::getInt(this, tr("跳到页"), tr("页码 (1-%1)：").arg(m_pageCount),
                                           currentVisiblePage() + 1, 1, qMax(1, m_pageCount), 1, &ok);
        if (ok)
            scrollToPage(p - 1);
    });

    // ---------------- 编辑(M) ----------------
    auto *editMenu = new FluentMenu(tr("编辑(&E)"), this);
    m_menuBar->addMenu(editMenu);
    editMenu->addAction(tr("查找(&F)…"), QKeySequence::Find, this, [this] { runSearch(); });
    editMenu->addSeparator();
    editMenu->addAction(tr("旋转当前页（顺时针）(&R)"), QKeySequence(tr("Ctrl+R")), this, [this] {
        applyStructureEdit([this] { m_core->rotatePage(currentVisiblePage(), 90); });
    });
    editMenu->addAction(tr("旋转当前页（逆时针）"), QKeySequence(tr("Ctrl+Shift+R")), this, [this] {
        applyStructureEdit([this] { m_core->rotatePage(currentVisiblePage(), -90); });
    });
    editMenu->addSeparator();
    editMenu->addAction(tr("删除当前页(&D)"), this, [this] {
        if (m_pageCount <= 1) {
            FluentMessageBox::information(this, tr("删除页面"), tr("至少需要保留一页。"), tr("确定"), QString());
            return;
        }
        applyStructureEdit([this] { m_core->deletePage(currentVisiblePage()); });
    });
    editMenu->addAction(tr("在当前页后插入空白页(&N)"), this, [this] {
        applyStructureEdit([this] {
            if (currentVisiblePage() < m_geoms.size()) {
                const auto g = m_geoms.at(currentVisiblePage());
                m_core->insertBlankPage(currentVisiblePage() + 1, g.w, g.h);
            }
        });
    });
    editMenu->addSeparator();
    m_actHighlight = editMenu->addAction(tr("高亮工具(&H)"), QKeySequence(tr("Ctrl+Shift+H")));
    m_actHighlight->setCheckable(true);
    connect(m_actHighlight, &QAction::triggered, this, [this] {
        setTool(m_actHighlight->isChecked() ? Tool::Highlight : Tool::Select);
    });
    m_actText = editMenu->addAction(tr("文字工具(&T)"), QKeySequence(tr("Ctrl+Shift+T")));
    m_actText->setCheckable(true);
    connect(m_actText, &QAction::triggered, this, [this] {
        setTool(m_actText->isChecked() ? Tool::Text : Tool::Select);
    });

    // ---------------- 帮助(H) ----------------
    auto *helpMenu = new FluentMenu(tr("帮助(&H)"), this);
    m_menuBar->addMenu(helpMenu);
    helpMenu->addAction(tr("PDF 编辑速查(&G)"), this, [this] {
        FluentMessageBox::information(this, tr("PDF 编辑速查"),
                                      tr("浏览：滚轮翻页，Ctrl+滚轮缩放，Ctrl+G 跳页\n"
                                         "编辑：Ctrl+R 旋转页，删除/插入空白页在编辑菜单\n"
                                         "高亮：Ctrl+Shift+H 开启后在页面上拖框\n"
                                         "文字：Ctrl+Shift+T 开启后点击位置输入文字\n"
                                         "搜索：Ctrl+F 高亮全部结果，Ctrl+PgDn 下一个\n"
                                         "保存：Ctrl+S 写回原文件；所有编辑先作用于临时副本"),
                                      tr("确定"), QString());
    });
}

void PdfPage::buildStatusBar()
{
    auto *lay = new QHBoxLayout(m_statusBar);
    lay->setContentsMargins(10, 3, 10, 3);
    lay->setSpacing(14);
    m_pageLabel = new QLabel(m_statusBar);
    m_zoomLabel = new QLabel(m_statusBar);
    m_stateLabel = new QLabel(m_statusBar);
    m_stateLabel->setObjectName(QStringLiteral("pdfState"));
    lay->addWidget(m_pageLabel);
    lay->addWidget(m_zoomLabel);
    lay->addWidget(m_stateLabel, 1);
}

void PdfPage::refreshTheme()
{
    const bool dark = Theme::instance()->isDark();
    m_statusBar->setStyleSheet(dark ? QStringLiteral(
        "#pdfState { color: rgba(255,255,255,150); } QLabel { color: rgba(255,255,255,200); background: #272727; }"
        " QWidget { background: #272727; }")
                                    : QStringLiteral(
        "#pdfState { color: rgba(0,0,0,120); } QLabel { color: rgba(0,0,0,180); background: #f3f3f3; }"
        " QWidget { background: #f3f3f3; }"));
    m_pagesHost->setStyleSheet(dark ? QStringLiteral("background: #1f1f1f;")
                                    : QStringLiteral("background: #8a8a8a;"));
}

QString PdfPage::makeWorkCopy(const QString &src)
{
    QFile f(src);
    if (!f.exists())
        return QString();
    const QString base = QFileInfo(src).completeBaseName();
    QString dst;
    for (int i = 0; i < 50; ++i) {
        dst = pdfTempDir() + QStringLiteral("/%1_%2.pdf").arg(base).arg(QRandomGenerator::global()->bounded(100000));
        if (!QFile::exists(dst))
            break;
    }
    if (!f.copy(dst))
        return QString();
    return dst;
}

void PdfPage::loadDocumentInfo()
{
    if (m_workPath.isEmpty()) {
        m_loadFailed = true;
        m_stateLabel->setText(tr("无法打开文件（复制失败或文件不存在）"));
        return;
    }
    m_stateLabel->setText(tr("打开中…"));
    m_core->open(m_workPath);   // 异步：结果经 onOpened 返回
}

void PdfPage::relayoutPages()
{
    // 完全重建布局（含 stretch，避免堆积）
    while (QLayoutItem *it = m_pagesLayout->takeAt(0)) {
        if (it->widget())
            it->widget()->deleteLater();
        delete it;
    }
    m_views.clear();
    for (int i = 0; i < m_pageCount; ++i) {
        auto *view = new PageView(i, this);
        view->setZoom(m_zoom);
        view->setFixedSize(qCeil(m_geoms[i].w * m_zoom), qCeil(m_geoms[i].h * m_zoom));
        m_pagesLayout->addWidget(view, 0, Qt::AlignHCenter);   // 页面水平居中
        m_views.append(view);
    }
    m_pagesLayout->addStretch(1);
}

void PdfPage::setZoom(double zoom)
{
    m_fitMode = false;   // 手动缩放：退出适应宽度模式
    applyZoom(zoom);
}

void PdfPage::applyZoom(double zoom)
{
    zoom = qBound(0.25, zoom, 6.0);
    if (qFuzzyCompare(zoom, m_zoom))
        return;
    m_zoom = zoom;
    m_inflight.clear();
    m_cache.clear();
    m_cacheOrder.clear();
    for (PageView *v : m_views) {
        v->setZoom(m_zoom);
        v->setPixmapScaled(QPixmap());
        v->setFixedSize(qCeil(m_geoms[v->index()].w * m_zoom),
                        qCeil(m_geoms[v->index()].h * m_zoom));
    }
    renderVisible();
    updateStatus();
}

void PdfPage::applyFitWidth()
{
    if (m_geoms.isEmpty())
        return;
    double maxW = 0;
    for (const auto &g : m_geoms)
        maxW = qMax(maxW, g.w);
    const double target = double(m_scroll->viewport()->width() - 32);
    if (maxW <= 0 || target <= 0)
        return;
    m_fitMode = true;
    applyZoom(qBound(0.25, target / maxW, 6.0));
}

void PdfPage::zoomStep(int dir)
{
    setZoom(dir > 0 ? m_zoom * 1.25 : m_zoom / 1.25);
}

void PdfPage::requestRender(int page, PageView *view, double zoom)
{
    Q_UNUSED(view)
    const double dpr = devicePixelRatioF();
    if (m_cache.contains(cacheKey(page, zoom, dpr))) {
        m_views[page]->setPixmapScaled(m_cache.value(cacheKey(page, zoom, dpr)));
        return;
    }
    // 在途去重：同页同缩放同 dpr 的请求不重复提交
    for (const InFlight &r : m_inflight)
        if (r.page == page && qFuzzyCompare(r.zoom, zoom) && qFuzzyCompare(r.dpr, dpr))
            return;
    m_inflight.append({page, zoom, dpr});
    m_core->renderPage(page, zoom, dpr);
    updateStatus();
}

void PdfPage::onPageRendered(int page, double zoom, double dpr, const QImage &image)
{
    for (int i = 0; i < m_inflight.size(); ++i) {
        if (m_inflight[i].page == page && qFuzzyCompare(m_inflight[i].zoom, zoom)
            && qFuzzyCompare(m_inflight[i].dpr, dpr)) {
            m_inflight.removeAt(i);
            break;
        }
    }
    // 结果过期（缩放/dpr 已变）则直接丢弃，等 renderVisible 重新排队
    if (!qFuzzyCompare(zoom, m_zoom) || !qFuzzyCompare(dpr, devicePixelRatioF())) {
        if (m_inflight.isEmpty())
            updateStatus();
        return;
    }
    if (page < 0 || page >= m_views.size() || !m_views[page]) {
        if (m_inflight.isEmpty())
            updateStatus();
        return;
    }
    if (!image.isNull()) {
        QPixmap pm = QPixmap::fromImage(std::move(image));
        pm.setDevicePixelRatio(dpr);
        m_cache.insert(cacheKey(page, zoom, dpr), pm);
        m_cacheOrder.append(cacheKey(page, zoom, dpr));
        while (m_cacheOrder.size() > 12) {
            const QString old = m_cacheOrder.takeFirst();
            m_cache.remove(old);
        }
        m_views[page]->setPixmapScaled(pm);
    }
    if (m_inflight.isEmpty())
        updateStatus();
}

void PdfPage::renderVisible()
{
    if (m_geoms.isEmpty())
        return;
    int first = 0, last = 0;
    currentVisiblePage(&first, &last);
    for (int i = qMax(0, first - 1); i <= qMin(m_pageCount - 1, last + 1); ++i)
        requestRender(i, m_views[i], m_zoom);
}

int PdfPage::currentVisiblePage() const
{
    int first = 0, last = 0;
    currentVisiblePage(&first, &last);
    return first;
}

void PdfPage::currentVisiblePage(int *first, int *last) const
{
    if (m_geoms.isEmpty()) {
        *first = *last = 0;
        return;
    }
    const int y = m_scroll->verticalScrollBar()->value();
    const int vh = m_scroll->viewport()->height();
    const int gap = m_pagesLayout->spacing();
    int acc = m_pagesLayout->contentsMargins().top();
    int f = 0, l = 0;
    for (int i = 0; i < m_geoms.size(); ++i) {
        const int h = qCeil(m_geoms[i].h * m_zoom);
        if (acc + h >= y)
            f = i;
        if (acc <= y + vh)
            l = i;
        acc += h + gap;
        if (acc > y + vh)
            break;
    }
    *first = f;
    *last = qMax(f, l);
}

void PdfPage::scrollToPage(int page)
{
    if (page < 0 || page >= m_geoms.size())
        return;
    const int gap = m_pagesLayout->spacing();
    int acc = m_pagesLayout->contentsMargins().top();
    for (int i = 0; i < page; ++i)
        acc += qCeil(m_geoms[i].h * m_zoom) + gap;
    m_scroll->verticalScrollBar()->setValue(acc);
    renderVisible();
    updateStatus();
}

void PdfPage::updateStatus()
{
    m_pageLabel->setText(tr("第 %1 / %2 页").arg(currentVisiblePage() + 1).arg(qMax(1, m_pageCount)));
    m_zoomLabel->setText(QString::number(int(m_zoom * 100)) + QStringLiteral("%"));
    if (m_loadFailed)
        return;   // m_stateLabel 已带错误信息
    const QString tool = m_tool == Tool::Highlight ? tr("｜高亮工具")
                         : m_tool == Tool::Text    ? tr("｜文字工具")
                                                   : QString();
    QString state;
    if (m_busyEdit)
        state = tr("处理中…");
    else if (!m_inflight.isEmpty())
        state = tr("渲染中…");
    else
        state = tr("就绪");
    m_stateLabel->setText(state + tool);
}

void PdfPage::setTool(Tool tool)
{
    m_tool = tool;
    if (tool != Tool::Highlight && m_actHighlight)
        m_actHighlight->setChecked(false);
    if (tool != Tool::Text && m_actText)
        m_actText->setChecked(false);
    for (PageView *v : m_views)
        v->setCursor(tool == Tool::Select ? Qt::ArrowCursor : Qt::CrossCursor);
    updateStatus();
}

void PdfPage::placeHighlight(int page, const QRectF &pdfRect)
{
    applyStructureEdit([this, page, pdfRect] {
        m_core->addHighlight(page, {pdfRect}, QColor(255, 217, 0));
    });
}

void PdfPage::placeTextAnnotation(int page, const QPointF &pdfPt)
{
    const QString text = QInputDialog::getMultiLineText(this, tr("插入文字"),
                                                        tr("文字内容："));
    if (text.isEmpty())
        return;
    applyStructureEdit([this, page, pdfPt, text] {
        m_core->addText(page, pdfPt, text, 12);
    });
}

void PdfPage::applyStructureEdit(const std::function<void()> &issue)
{
    if (m_workPath.isEmpty() || m_busyEdit)
        return;
    m_busyEdit = true;
    updateStatus();
    issue();
}

void PdfPage::onOpened(bool ok, const QString &error, const QVector<PdfCore::PageInfo> &pages)
{
    if (!ok) {
        m_loadFailed = true;
        m_stateLabel->setText(tr("PDF 打开失败：%1").arg(error));
        return;
    }
    m_loadFailed = false;
    m_geoms = pages;
    m_pageCount = m_geoms.size();
    relayoutPages();
    QTimer::singleShot(0, this, [this] {
        if (m_fitMode)
            applyFitWidth();   // 布局稳定后重算适应宽度（防初次视口过小）
        renderVisible();
    });
    updateStatus();
}

void PdfPage::onStructureChanged(bool ok, const QString &error, const QVector<PdfCore::PageInfo> &pages)
{
    m_busyEdit = false;
    if (!ok) {
        updateStatus();
        FluentMessageBox::warning(this, tr("编辑失败"), error, tr("确定"), QString());
        return;
    }
    markDirty();
    m_geoms = pages;
    m_pageCount = m_geoms.size();
    m_cache.clear();
    m_cacheOrder.clear();
    m_inflight.clear();
    const int keepPage = qMin(currentVisiblePage(), m_pageCount - 1);
    relayoutPages();
    scrollToPage(keepPage);
    updateStatus();
}

void PdfPage::onEditFinished(int page, bool ok, const QString &error)
{
    m_busyEdit = false;
    if (!ok) {
        updateStatus();
        FluentMessageBox::warning(this, tr("编辑失败"), error, tr("确定"), QString());
        return;
    }
    markDirty();
    // 只失效该页缓存并重渲染
    const QString prefix = QStringLiteral("%1_").arg(page);
    m_cacheOrder.removeIf([&prefix](const QString &k) { return k.startsWith(prefix); });
    const auto keys = m_cache.keys();
    for (const QString &k : keys)
        if (k.startsWith(prefix))
            m_cache.remove(k);
    if (page >= 0 && page < m_views.size() && m_views[page]) {
        m_views[page]->setPixmapScaled(QPixmap());
        requestRender(page, m_views[page], m_zoom);
    }
    updateStatus();
}

void PdfPage::onSearchFinished(bool ok, const QString &error, const QHash<int, QList<QRectF>> &hits)
{
    if (!ok) {
        m_stateLabel->setText(tr("搜索失败：%1").arg(error));
        return;
    }
    // 清旧高亮
    for (PageView *v : m_views)
        v->clearSearchRects();
    m_hits.clear();
    m_hitCursor = -1;
    for (auto it = hits.constBegin(); it != hits.constEnd(); ++it) {
        const int page = it.key();
        if (page < 0 || page >= m_views.size() || !m_views[page])
            continue;
        m_views[page]->setSearchRects(it.value());
        for (const QRectF &r : it.value())
            m_hits.append({page, r});
    }
    if (m_hits.isEmpty()) {
        m_stateLabel->setText(tr("未找到"));
        return;
    }
    m_stateLabel->setText(tr("共 %1 个结果").arg(m_hits.size()));
    nextHit();
}

void PdfPage::markDirty()
{
    if (!m_dirty) {
        m_dirty = true;
        updateTitle();
    }
}

bool PdfPage::saveOrAsk()
{
    if (m_filePath.isEmpty()) {
        const QString path = QFileDialog::getSaveFileName(
            this, tr("另存为 PDF"), m_filePath,
            tr("PDF 文档 (*.pdf);;所有文件 (*)"));
        if (path.isEmpty())
            return false;
        m_filePath = path;
        emit filePathChanged(m_filePath);
    }
    if (QFile::exists(m_filePath) && !QFile::remove(m_filePath)) {
        FluentMessageBox::warning(this, tr("保存失败"), tr("文件被占用或只读：%1").arg(m_filePath),
                                  tr("确定"), QString());
        return false;
    }
    if (!QFile::copy(m_workPath, m_filePath)) {
        FluentMessageBox::warning(this, tr("保存失败"), tr("写入失败：%1").arg(m_filePath),
                                  tr("确定"), QString());
        return false;
    }
    m_dirty = false;
    updateTitle();
    updateStatus();
    return true;
}

void PdfPage::runSearch()
{
    const QString query = QInputDialog::getText(this, tr("查找"), tr("关键词："));
    if (query.isEmpty())
        return;
    m_stateLabel->setText(tr("搜索中…"));
    m_core->search(query);   // 异步：结果经 onSearchFinished 返回
}

void PdfPage::nextHit()
{
    if (m_hits.isEmpty())
        return;
    m_hitCursor = (m_hitCursor + 1) % m_hits.size();
    const auto &hit = m_hits[m_hitCursor];
    scrollToPage(hit.first);
    // 垂直滚动到命中行
    int acc = m_pagesLayout->contentsMargins().top();
    for (int i = 0; i < hit.first; ++i)
        acc += qCeil(m_geoms[i].h * m_zoom) + m_pagesLayout->spacing();
    const int target = acc + int(hit.second.center().y() * m_zoom)
                       - m_scroll->viewport()->height() / 2;
    m_scroll->verticalScrollBar()->setValue(target);
    m_stateLabel->setText(tr("第 %1/%2 个结果").arg(m_hitCursor + 1).arg(m_hits.size()));
}

void PdfPage::clearSearch()
{
    for (PageView *v : m_views)
        v->clearSearchRects();
    m_hits.clear();
    m_hitCursor = -1;
}

void PdfPage::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    if (m_fitMode)
        applyFitWidth();   // 适应宽度模式：视口变化持续重算（含首次显示）
    else
        renderVisible();   // 固定缩放：视口变化补渲染
}

void PdfPage::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape) {
        setTool(Tool::Select);
        clearSearch();
        return;
    }
    if (e->matches(QKeySequence::FindNext)) {
        nextHit();
        return;
    }
    QWidget::keyPressEvent(e);
}
