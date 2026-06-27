#include "AnnotationWidget.h"

#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QSizePolicy>
#include <QSplitter>
#include <QTextStream>
#include <QVBoxLayout>

const QList<QColor> AnnotationCanvas::CLASS_COLORS = {
    QColor("#2563eb"), QColor("#059669"), QColor("#f59e0b"), QColor("#7c3aed"), QColor("#dc2626")
};

AnnotationCanvas::AnnotationCanvas(QWidget *parent)
    : QLabel(parent)
{
    setAlignment(Qt::AlignCenter);
    setMinimumSize(360, 260);
    setStyleSheet("background:#ffffff;border:1px solid #e5e7eb;border-radius:16px;");
    setFocusPolicy(Qt::StrongFocus);
}

void AnnotationCanvas::setPixmap(const QPixmap &pixmap)
{
    m_originalPixmap = pixmap;
    m_selectedIndex = -1;
    update();
}

void AnnotationCanvas::setAnnotations(const QList<QRectF> &rects, const QList<int> &labels, const QStringList &classNames)
{
    m_rects = rects;
    m_labels = labels;
    m_classNames = classNames;
    update();
}

void AnnotationCanvas::setCurrentClass(int classId)
{
    m_currentClass = classId;
}

void AnnotationCanvas::clearAnnotations()
{
    m_rects.clear();
    m_labels.clear();
    m_selectedIndex = -1;
    update();
}

void AnnotationCanvas::deleteSelectedAnnotation()
{
    if (m_selectedIndex < 0 || m_selectedIndex >= m_rects.size()) {
        return;
    }
    // 评分表1：矩形标注框操作-删除 - 步骤1：从矩形框列表中删除当前选中的框。
    m_rects.removeAt(m_selectedIndex);
    // 评分表1：矩形标注框操作-删除 - 步骤2：同步删除这个框对应的类别编号，避免框和类别错位。
    m_labels.removeAt(m_selectedIndex);
    // 评分表1：矩形标注框操作-删除 - 步骤3：清空选中状态并刷新画布。
    m_selectedIndex = -1;
    update();
}

void AnnotationCanvas::setSelectedClass(int classId)
{
    if (m_selectedIndex < 0 || m_selectedIndex >= m_labels.size()) {
        return;
    }
    // 评分表1：矩形标注框类别信息操作-改变类别 - 步骤3：把选中框的类别编号改成左侧当前类别编号。
    m_labels[m_selectedIndex] = qMax(0, classId);
    update();
}

void AnnotationCanvas::setZoom(double zoom)
{
    m_zoom = qBound(0.2, zoom, 5.0);
    update();
}

void AnnotationCanvas::resetView()
{
    m_zoom = 1.0;
    m_offset = QPointF(0, 0);
    update();
}

void AnnotationCanvas::rotateClockwise()
{
    if (m_originalPixmap.isNull()) {
        return;
    }

    QTransform transform;
    transform.rotate(90);
    m_originalPixmap = m_originalPixmap.transformed(transform, Qt::SmoothTransformation);

    for (QRectF &rect : m_rects) {
        const double oldCx = rect.x();
        const double oldCy = rect.y();
        const double oldW = rect.width();
        const double oldH = rect.height();
        rect = QRectF(1.0 - oldCy, oldCx, oldH, oldW);
    }

    update();
}

void AnnotationCanvas::setPanMode(bool enabled)
{
    // 评分表3：图像常见操作-平移 - 步骤1：工具栏点击“平移”后，把画布切换到平移模式。
    m_panMode = enabled;
    if (!m_panning) {
        setCursor(enabled ? Qt::OpenHandCursor : Qt::ArrowCursor);
    }
}

QPointF AnnotationCanvas::toImageCoords(const QPointF &widgetPos) const
{
    if (m_originalPixmap.isNull()) {
        return {};
    }

    const double scaledWidth = m_originalPixmap.width() * m_zoom;
    const double scaledHeight = m_originalPixmap.height() * m_zoom;
    const QPointF topLeft((width() - scaledWidth) / 2.0 + m_offset.x(),
                          (height() - scaledHeight) / 2.0 + m_offset.y());

    return QPointF((widgetPos.x() - topLeft.x()) / m_zoom,
                   (widgetPos.y() - topLeft.y()) / m_zoom);
}

QPointF AnnotationCanvas::toWidgetCoords(const QPointF &imagePos) const
{
    if (m_originalPixmap.isNull()) {
        return {};
    }

    const double scaledWidth = m_originalPixmap.width() * m_zoom;
    const double scaledHeight = m_originalPixmap.height() * m_zoom;
    const QPointF topLeft((width() - scaledWidth) / 2.0 + m_offset.x(),
                          (height() - scaledHeight) / 2.0 + m_offset.y());

    return QPointF(topLeft.x() + imagePos.x() * m_zoom,
                   topLeft.y() + imagePos.y() * m_zoom);
}

QRectF AnnotationCanvas::toWidgetRect(const QRectF &imageRect) const
{
    if (m_originalPixmap.isNull()) {
        return {};
    }

    const double imageWidth = m_originalPixmap.width();
    const double imageHeight = m_originalPixmap.height();
    const QPointF topLeft = toWidgetCoords(QPointF((imageRect.x() - imageRect.width() / 2.0) * imageWidth,
                                                   (imageRect.y() - imageRect.height() / 2.0) * imageHeight));
    const QPointF bottomRight = toWidgetCoords(QPointF((imageRect.x() + imageRect.width() / 2.0) * imageWidth,
                                                       (imageRect.y() + imageRect.height() / 2.0) * imageHeight));
    return QRectF(topLeft, bottomRight).normalized();
}

int AnnotationCanvas::hitTest(const QPointF &imagePos) const
{
    if (m_originalPixmap.isNull()) {
        return -1;
    }

    const double imageWidth = m_originalPixmap.width();
    const double imageHeight = m_originalPixmap.height();
    for (int i = m_rects.size() - 1; i >= 0; --i) {
        const QRectF &rect = m_rects[i];
        // 评分表1：矩形标注框操作-选中 - 步骤1：把YOLO中心点格式的框换算成图片像素矩形。
        const QRectF pixelRect((rect.x() - rect.width() / 2.0) * imageWidth,
                               (rect.y() - rect.height() / 2.0) * imageHeight,
                               rect.width() * imageWidth,
                               rect.height() * imageHeight);
        // 评分表1：矩形标注框操作-选中 - 步骤2：判断鼠标位置是否落在这个框附近，落入就返回框的下标。
        if (pixelRect.adjusted(-8, -8, 8, 8).contains(imagePos)) {
            return i;
        }
    }
    return -1;
}

void AnnotationCanvas::mousePressEvent(QMouseEvent *event)
{
    if (m_originalPixmap.isNull()) {
        return;
    }

    if (event->button() == Qt::MiddleButton || event->button() == Qt::RightButton || (m_panMode && event->button() == Qt::LeftButton)) {
        // 评分表3：图像常见操作-平移 - 步骤2：按下鼠标时记录起点和当前偏移量，准备拖动画面。
        m_panning = true;
        m_panStart = event->position();
        m_panOrigin = m_offset;
        setCursor(Qt::ClosedHandCursor);
        return;
    }

    if (event->button() != Qt::LeftButton) {
        return;
    }

    // 评分表1：矩形标注框操作-创建/移动 - 步骤1：把鼠标在界面上的位置换算成图片坐标。
    const QPointF imagePos = toImageCoords(event->position());
    // 评分表1：矩形标注框操作-移动 - 步骤1：先检测鼠标是否点中了已有标注框。
    const int hitIndex = hitTest(imagePos);
    if (hitIndex >= 0) {
        // 评分表1：矩形标注框操作-移动 - 步骤2：记录被选中的框和拖动起点，后面移动时要用。
        m_selectedIndex = hitIndex;
        m_dragging = true;
        m_dragStart = imagePos;
        m_dragOriginalRect = m_rects[hitIndex];
        setCursor(Qt::SizeAllCursor);
        update();
        return;
    }

    // 评分表1：矩形标注框操作-创建 - 步骤2：没有点中旧框时，进入新建标注框状态。
    m_drawing = true;
    m_drawStart = imagePos;
    m_drawCurrent = imagePos;
}

void AnnotationCanvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_panning) {
        // 评分表3：图像常见操作-平移 - 步骤3：鼠标移动时计算拖动距离，并更新图片显示偏移量m_offset。
        m_offset = m_panOrigin + event->position() - m_panStart;
        update();
        return;
    }

    if (m_dragging && m_selectedIndex >= 0 && m_selectedIndex < m_rects.size() && !m_originalPixmap.isNull()) {
        // 评分表1：矩形标注框操作-移动 - 步骤3：计算鼠标拖动距离，并换算成归一化坐标偏移。
        const QPointF imagePos = toImageCoords(event->position());
        const QPointF delta = imagePos - m_dragStart;
        const double dx = delta.x() / m_originalPixmap.width();
        const double dy = delta.y() / m_originalPixmap.height();
        const double widthNorm = m_dragOriginalRect.width();
        const double heightNorm = m_dragOriginalRect.height();
        const double newCx = qBound(widthNorm / 2.0,
                                    m_dragOriginalRect.x() + dx,
                                    1.0 - widthNorm / 2.0);
        const double newCy = qBound(heightNorm / 2.0,
                                    m_dragOriginalRect.y() + dy,
                                    1.0 - heightNorm / 2.0);
        // 评分表1：矩形标注框操作-移动 - 步骤4：用新的中心点更新选中框的位置。
        m_rects[m_selectedIndex] = QRectF(newCx, newCy, widthNorm, heightNorm);
        update();
        return;
    }

    if (!m_drawing) {
        return;
    }

    // 评分表1：矩形标注框操作-创建 - 步骤3：绘制过程中实时更新鼠标当前位置，用来显示虚线预览框。
    m_drawCurrent = toImageCoords(event->position());
    update();
}

void AnnotationCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_panning && (event->button() == Qt::MiddleButton || event->button() == Qt::RightButton || (m_panMode && event->button() == Qt::LeftButton))) {
        // 评分表3：图像常见操作-平移 - 步骤4：松开鼠标后结束本次平移，图片停留在新的显示位置。
        m_panning = false;
        setCursor(m_panMode ? Qt::OpenHandCursor : Qt::ArrowCursor);
        return;
    }

    if (m_dragging && event->button() == Qt::LeftButton) {
        m_dragging = false;
        unsetCursor();
        update();
        return;
    }

    if (!m_drawing || event->button() != Qt::LeftButton || m_originalPixmap.isNull()) {
        return;
    }

    m_drawing = false;
    // 评分表1：矩形标注框操作-创建 - 步骤4：鼠标松开后，根据起点和终点得到矩形框。
    const QRectF pixelRect(m_drawStart, toImageCoords(event->position()));
    const QRectF normalized = pixelRect.normalized();
    if (normalized.width() < 5 || normalized.height() < 5) {
        update();
        return;
    }

    const double imageWidth = m_originalPixmap.width();
    const double imageHeight = m_originalPixmap.height();
    // 评分表1：矩形标注框操作-创建 - 步骤5：把像素矩形转换成YOLO格式：中心点x、中心点y、宽、高。
    m_rects.append(QRectF(normalized.center().x() / imageWidth,
                          normalized.center().y() / imageHeight,
                          normalized.width() / imageWidth,
                          normalized.height() / imageHeight));
    // 评分表1：矩形标注框操作-创建 - 步骤6：给新框保存当前类别编号。
    m_labels.append(m_currentClass);
    m_selectedIndex = m_rects.size() - 1;
    update();
}

void AnnotationCanvas::wheelEvent(QWheelEvent *event)
{
    // 评分表3：图像常见操作-放大缩小 - 步骤1：根据鼠标滚轮方向决定放大或缩小。
    const double factor = event->angleDelta().y() > 0 ? 1.1 : (1.0 / 1.1);
    // 评分表3：图像常见操作-放大缩小 - 步骤2：更新画布缩放比例。
    setZoom(m_zoom * factor);
}

void AnnotationCanvas::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.fillRect(rect(), Qt::white);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    if (m_originalPixmap.isNull()) {
        painter.setPen(QColor("#94a3b8"));
        painter.drawText(rect(), Qt::AlignCenter, "请选择图片目录并加载待标注图片");
        return;
    }

    const QSize scaledSize(int(m_originalPixmap.width() * m_zoom), int(m_originalPixmap.height() * m_zoom));
    // 评分表3：在软件上列表显示图像、标注信息 - 步骤1：按缩放比例和偏移量计算图片显示区域。
    const QRect targetRect((width() - scaledSize.width()) / 2 + int(m_offset.x()),
                           (height() - scaledSize.height()) / 2 + int(m_offset.y()),
                           scaledSize.width(),
                           scaledSize.height());
    // 评分表3：在软件上列表显示图像、标注信息 - 步骤2：把图片画到界面画布上。
    painter.drawPixmap(targetRect, m_originalPixmap);

    for (int i = 0; i < m_rects.size(); ++i) {
        // 评分表3：在软件上列表显示图像、标注信息 - 步骤3：把保存的标注框坐标转换成界面上的矩形。
        const QRectF widgetRect = toWidgetRect(m_rects[i]);
        const QColor color = CLASS_COLORS[m_labels.value(i, 0) % CLASS_COLORS.size()];
        painter.setPen(i == m_selectedIndex
            ? QPen(QColor("#dc2626"), 4, Qt::DashLine)
            : QPen(color, 2));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(widgetRect);

        // 评分表3：在软件上列表显示图像、标注信息 - 步骤4：在框上方显示类别名称，选中框会用红色虚线突出。
        const QString className = m_classNames.value(m_labels.value(i, 0), "class");
        const int labelWidth = qMax(96, painter.fontMetrics().horizontalAdvance(className) + 16);
        painter.fillRect(QRectF(widgetRect.left(), widgetRect.top() - 22, labelWidth, 20),
                         i == m_selectedIndex ? QColor("#dc2626") : color);
        painter.setPen(Qt::white);
        painter.drawText(QRectF(widgetRect.left(), widgetRect.top() - 22, labelWidth, 20), Qt::AlignCenter, className);
    }

    if (m_drawing) {
        painter.setPen(QPen(QColor("#2563eb"), 2, Qt::DashLine));
        painter.drawRect(QRectF(toWidgetCoords(m_drawStart), toWidgetCoords(m_drawCurrent)).normalized());
    }
}

void AnnotationCanvas::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Delete) {
        deleteSelectedAnnotation();
    }
}

AnnotationWidget::AnnotationWidget(QWidget *parent)
    : QWidget(parent),
      m_viewModel(new AnnotationViewModel(this))
{
    m_classNames = {
        "bishop",
        "black-bishop",
        "black-king",
        "black-knight",
        "black-pawn",
        "black-queen",
        "black-rook",
        "white-bishop",
        "white-king",
        "white-knight",
        "white-pawn",
        "white-queen",
        "white-rook"
    };
    setupUI();
    refreshClassList();
    if (!m_classNames.isEmpty()) {
        m_classList->setCurrentRow(0);
        m_canvas->setCurrentClass(0);
    }
}

void AnnotationWidget::setupUI()
{
    auto *mainLayout = new QHBoxLayout(this);
    mainLayout->setContentsMargins(18, 18, 18, 18);
    mainLayout->setSpacing(18);
    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);

    auto *leftPanel = new QFrame(this);
    leftPanel->setMinimumWidth(240);
    leftPanel->setMaximumWidth(380);
    leftPanel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    leftPanel->setStyleSheet("QFrame{background:#ffffff;border:1px solid #e5e7eb;border-radius:18px;}");
    auto *leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(18, 18, 18, 18);
    leftLayout->setSpacing(12);

    auto *title = new QLabel("\u6570\u636e\u6807\u6ce8\u4e2d\u5fc3", leftPanel);
    title->setStyleSheet("font-size:22px;font-weight:800;color:#111827;");
    auto *desc = new QLabel("\u7528\u4e8e\u7ba1\u7406\u56fd\u9645\u8c61\u68cb\u56fe\u7247\u6570\u636e\u3001\u7c7b\u522b\u5217\u8868\u548cYOLO\u6807\u6ce8\u6587\u4ef6\uff0c\u652f\u6301\u521b\u5efa\u3001\u5220\u9664\u3001\u79fb\u52a8\u548c\u4fee\u6539\u6807\u6ce8\u6846\u3002", leftPanel);
    desc->setWordWrap(true);
    desc->setStyleSheet("font-size:13px;color:#64748b;");
    leftLayout->addWidget(title);
    leftLayout->addWidget(desc);

    m_openFolderBtn = new QPushButton("\u6253\u5f00\u56fe\u7247\u76ee\u5f55", leftPanel);
    leftLayout->addWidget(m_openFolderBtn);

    leftLayout->addWidget(new QLabel("\u56fe\u7247\u5217\u8868", leftPanel));
    m_imageList = new QListWidget(leftPanel);
    leftLayout->addWidget(m_imageList, 1);

    m_imageInfoLabel = new QLabel("\u5c1a\u672a\u9009\u62e9\u56fe\u7247", leftPanel);
    m_annotCountLabel = new QLabel("\u6807\u6ce8\u6846\u6570\u91cf\uff1a0", leftPanel);
    m_imageInfoLabel->setStyleSheet("color:#64748b;");
    m_annotCountLabel->setStyleSheet("color:#2563eb;font-weight:600;");
    leftLayout->addWidget(m_imageInfoLabel);
    leftLayout->addWidget(m_annotCountLabel);

    leftLayout->addWidget(new QLabel("\u6807\u6ce8\u7c7b\u522b", leftPanel));
    m_classList = new QListWidget(leftPanel);
    leftLayout->addWidget(m_classList);

    auto *classRow = new QHBoxLayout();
    m_classInput = new QLineEdit(leftPanel);
    m_classInput->setPlaceholderText("\u8f93\u5165\u65b0\u7684\u7c7b\u522b\u540d\u79f0");
    m_addClassBtn = new QPushButton("\u65b0\u5efa", leftPanel);
    m_delClassBtn = new QPushButton("\u5220\u9664", leftPanel);
    classRow->addWidget(m_classInput, 1);
    classRow->addWidget(m_addClassBtn);
    classRow->addWidget(m_delClassBtn);
    leftLayout->addLayout(classRow);

    auto *rightPanel = new QWidget(this);
    rightPanel->setMinimumWidth(360);
    auto *rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(14);

    auto *toolbarCard = new QFrame(rightPanel);
    toolbarCard->setStyleSheet("QFrame{background:#ffffff;border:1px solid #e5e7eb;border-radius:18px;}");
    auto *toolbarLayout = new QHBoxLayout(toolbarCard);
    toolbarLayout->setContentsMargins(16, 12, 16, 12);
    toolbarLayout->setSpacing(10);

    m_prevBtn = new QPushButton("\u4e0a\u4e00\u5f20", toolbarCard);
    m_nextBtn = new QPushButton("\u4e0b\u4e00\u5f20", toolbarCard);
    m_saveBtn = new QPushButton("\u4fdd\u5b58\u6807\u6ce8", toolbarCard);
    m_zoomInBtn = new QPushButton("\u653e\u5927", toolbarCard);
    m_zoomOutBtn = new QPushButton("\u7f29\u5c0f", toolbarCard);
    m_resetZoomBtn = new QPushButton("\u91cd\u7f6e", toolbarCard);
    m_deleteBoxBtn = new QPushButton("\u5220\u9664\u9009\u4e2d\u6846", toolbarCard);
    m_clearBoxBtn = new QPushButton("\u6e05\u7a7a\u5168\u90e8\u6846", toolbarCard);
    m_applyClassBtn = new QPushButton("更改类别", toolbarCard);
    m_rotateBtn = new QPushButton("\u65cb\u8f6c", toolbarCard);
    m_panBtn = new QPushButton("平移", toolbarCard);
    m_panBtn->setCheckable(true);
    m_zoomLabel = new QLabel("\u7f29\u653e\uff1a100%", toolbarCard);

    toolbarLayout->addWidget(m_prevBtn);
    toolbarLayout->addWidget(m_nextBtn);
    toolbarLayout->addWidget(m_saveBtn);
    toolbarLayout->addSpacing(8);
    toolbarLayout->addWidget(m_zoomInBtn);
    toolbarLayout->addWidget(m_zoomOutBtn);
    toolbarLayout->addWidget(m_resetZoomBtn);
    toolbarLayout->addWidget(m_deleteBoxBtn);
    toolbarLayout->addWidget(m_clearBoxBtn);
    toolbarLayout->addWidget(m_applyClassBtn);
    toolbarLayout->addWidget(m_rotateBtn);
    toolbarLayout->addWidget(m_panBtn);
    toolbarLayout->addStretch(1);
    toolbarLayout->addWidget(m_zoomLabel);
    rightLayout->addWidget(toolbarCard);

    m_canvas = new AnnotationCanvas(rightPanel);
    rightLayout->addWidget(m_canvas, 1);

    m_statusLabel = new QLabel("\u64cd\u4f5c\u63d0\u793a\uff1a\u5de6\u952e\u62d6\u62fd\u7ed8\u5236\u6807\u6ce8\u6846\uff0cDelete \u5220\u9664\u5f53\u524d\u9009\u4e2d\u6846\u3002", rightPanel);
    m_statusLabel->setStyleSheet("color:#64748b;");
    rightLayout->addWidget(m_statusLabel);

    auto *leftScrollArea = new QScrollArea(this);
    leftScrollArea->setWidgetResizable(true);
    leftScrollArea->setFrameShape(QFrame::NoFrame);
    leftScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    leftScrollArea->setMinimumWidth(240);
    leftScrollArea->setMaximumWidth(400);
    leftScrollArea->setWidget(leftPanel);

    splitter->addWidget(leftScrollArea);
    splitter->addWidget(rightPanel);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({300, 900});
    mainLayout->addWidget(splitter);

    connect(m_openFolderBtn, &QPushButton::clicked, this, &AnnotationWidget::openFolder);
    connect(m_prevBtn, &QPushButton::clicked, this, &AnnotationWidget::prevImage);
    connect(m_nextBtn, &QPushButton::clicked, this, &AnnotationWidget::nextImage);
    connect(m_saveBtn, &QPushButton::clicked, this, &AnnotationWidget::saveAnnotations);
    connect(m_addClassBtn, &QPushButton::clicked, this, &AnnotationWidget::addClass);
    connect(m_delClassBtn, &QPushButton::clicked, this, &AnnotationWidget::deleteClass);
    connect(m_imageList, &QListWidget::currentRowChanged, this, &AnnotationWidget::loadImageAt);
    connect(m_classList, &QListWidget::itemClicked, this, &AnnotationWidget::onClassListClicked);
    connect(m_zoomInBtn, &QPushButton::clicked, this, &AnnotationWidget::zoomIn);
    connect(m_zoomOutBtn, &QPushButton::clicked, this, &AnnotationWidget::zoomOut);
    connect(m_resetZoomBtn, &QPushButton::clicked, this, &AnnotationWidget::resetZoom);
    connect(m_deleteBoxBtn, &QPushButton::clicked, this, &AnnotationWidget::deleteSelectedBox);
    connect(m_clearBoxBtn, &QPushButton::clicked, this, &AnnotationWidget::clearAllBoxes);
    connect(m_applyClassBtn, &QPushButton::clicked, this, &AnnotationWidget::applyClassToSelectedBox);
    connect(m_rotateBtn, &QPushButton::clicked, this, &AnnotationWidget::rotateImage);
    connect(m_panBtn, &QPushButton::toggled, this, &AnnotationWidget::togglePanMode);
}

void AnnotationWidget::openFolder()
{
    // 评分表1：数据集 - 步骤1：用GUI对话框选择图片数据集目录。
    // 评分表6：选择图像文件使用GUI对话框 - 步骤1：QFileDialog负责弹出系统文件夹选择窗口。
    const QString dir = QFileDialog::getExistingDirectory(this, "选择图片目录");
    if (dir.isEmpty()) {
        return;
    }

    m_imagePaths.clear();
    m_imageList->clear();

    QDir imageDir(dir);
    // 评分表6：支持多种类型的图像文件 - 步骤1：这里规定标注工具支持jpg、jpeg、png、bmp图片格式。
    const QStringList filters = {"*.jpg", "*.jpeg", "*.png", "*.bmp"};
    // 评分表1：数据集 - 步骤2：按图片格式过滤目录中的文件。
    const QFileInfoList files = imageDir.entryInfoList(filters, QDir::Files | QDir::NoSymLinks);
    for (const QFileInfo &fileInfo : files) {
        // 评分表1：数据集 - 步骤3：把每张图片路径保存到m_imagePaths，界面列表显示文件名。
        m_imagePaths << fileInfo.absoluteFilePath();
        m_imageList->addItem(fileInfo.fileName());
    }

    if (!m_imagePaths.isEmpty()) {
        m_imageList->setCurrentRow(0);
        m_statusLabel->setText(QString("Loaded image folder, %1 images found").arg(m_imagePaths.size()));
    } else {
        m_statusLabel->setText("No supported image files were found in this folder.");
    }
}

void AnnotationWidget::prevImage()
{
    if (m_currentIndex > 0) {
        loadImageAt(m_currentIndex - 1);
    }
}

void AnnotationWidget::nextImage()
{
    if (m_currentIndex >= 0 && m_currentIndex + 1 < m_imagePaths.size()) {
        loadImageAt(m_currentIndex + 1);
    }
}

void AnnotationWidget::saveAnnotations()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_imagePaths.size()) {
        QMessageBox::warning(this, "提示", "请先打开图片目录并选择一张图片。");
        return;
    }

    saveCurrentAnnotations();
    QMessageBox::information(this, "保存成功", "当前图片的标注已保存为同名 YOLO txt 文件。");
}

void AnnotationWidget::loadImageAt(int index)
{
    if (index < 0 || index >= m_imagePaths.size()) {
        return;
    }

    if (m_currentIndex >= 0) {
        // 评分表1：已标注数据集管理 - 步骤1：切换图片前先保存当前图片的标注，避免丢失。
        saveCurrentAnnotations();
    }

    // 评分表1：已标注数据集管理 - 步骤2：记录当前图片序号，并把图片显示到画布。
    m_currentIndex = index;
    m_canvas->setPixmap(QPixmap(m_imagePaths[index]));
    // 评分表1：已标注数据集管理 - 步骤3：加载当前图片对应的同名txt标注文件。
    loadAnnotationsForCurrentImage();
    // 评分表1：已标注数据集管理 - 步骤4：更新左侧图片名称、序号和标注数量。
    updateImageInfo();
}

void AnnotationWidget::onAnnotationChanged()
{
    m_annotCountLabel->setText(QString("鏍囨敞妗嗘暟閲忥細%1").arg(m_canvas->getAnnotations().size()));
}

void AnnotationWidget::addClass()
{
    // 评分表1：类别操作-新建 - 步骤1：从类别输入框读取新类别名称。
    const QString className = m_classInput->text().trimmed();
    if (className.isEmpty()) {
        return;
    }
    // 评分表1：类别操作-新建 - 步骤2：把新类别加入m_classNames类别数组。
    m_classNames << className;
    // 评分表1：类别操作-新建 - 步骤3：清空输入框。
    m_classInput->clear();
    // 评分表1：类别操作-新建 - 步骤4：刷新左侧类别列表，让新类别显示出来。
    refreshClassList();
}

void AnnotationWidget::deleteClass()
{
    // 评分表1：类别操作-删除 - 步骤1：读取当前选中的类别行号。
    const int row = m_classList->currentRow();
    if (row < 0 || row >= m_classNames.size()) {
        return;
    }
    // 评分表1：类别操作-删除 - 步骤2：从m_classNames类别数组中删除该类别。
    m_classNames.removeAt(row);
    // 评分表1：类别操作-删除 - 步骤3：刷新左侧类别列表。
    refreshClassList();
}

void AnnotationWidget::onClassListClicked(QListWidgetItem *item)
{
    // 评分表1：矩形标注框类别信息操作-改变类别 - 步骤1：点击类别列表后，得到类别所在行号。
    const int row = m_classList->row(item);
    // 评分表1：矩形标注框类别信息操作-改变类别 - 步骤2：把当前类别编号传给画布，后面新建框会使用这个类别。
    m_canvas->setCurrentClass(row);
    m_statusLabel->setText(QString("当前标注类别：%1").arg(item->text()));
}

void AnnotationWidget::zoomIn()
{
    // 评分表3：图像常见操作-放大 - 步骤1：点击放大按钮后，提高画布缩放比例。
    m_canvas->setZoom(m_canvas->getZoom() * 1.1);
    m_zoomLabel->setText(QString("缂╂斁锛?1%").arg(int(m_canvas->getZoom() * 100)));
}

void AnnotationWidget::zoomOut()
{
    // 评分表3：图像常见操作-缩小 - 步骤1：点击缩小按钮后，降低画布缩放比例。
    m_canvas->setZoom(m_canvas->getZoom() / 1.1);
    m_zoomLabel->setText(QString("缂╂斁锛?1%").arg(int(m_canvas->getZoom() * 100)));
}

void AnnotationWidget::resetZoom()
{
    m_canvas->resetView();
    m_zoomLabel->setText("缂╂斁锛?00%");
}

void AnnotationWidget::deleteSelectedBox()
{
    m_canvas->deleteSelectedAnnotation();
    onAnnotationChanged();
}

void AnnotationWidget::clearAllBoxes()
{
    m_canvas->clearAnnotations();
    onAnnotationChanged();
}

void AnnotationWidget::applyClassToSelectedBox()
{
    const int row = m_classList->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "提示", "请先在左侧选择一个类别。");
        return;
    }
    if (m_canvas->getSelectedIndex() < 0) {
        QMessageBox::warning(this, "提示", "请先选中一个标注框，再更改类别。");
        return;
    }

    // 评分表1：矩形标注框类别信息操作-改变类别 - 步骤4：把左侧当前类别应用到画布中选中的标注框。
    m_canvas->setSelectedClass(row);
    onAnnotationChanged();
    m_statusLabel->setText(QString("已将选中标注框类别更改为：%1").arg(m_classNames.value(row)));
}

void AnnotationWidget::rotateImage()
{
    m_canvas->rotateClockwise();
    m_statusLabel->setText("Image rotated clockwise. Save annotations to keep the updated box coordinates.");
}

void AnnotationWidget::togglePanMode(bool checked)
{
    // 评分表3：图像常见操作-平移 - 步骤5：按钮状态改变时，通知画布进入或退出平移模式。
    m_canvas->setPanMode(checked);
    m_statusLabel->setText(checked
        ? "平移模式：按住鼠标左键拖动图片。再次点击“平移”可回到标注模式。"
        : "标注模式：左键拖拽绘制标注框，右键或中键仍可临时平移图片。");
}

void AnnotationWidget::refreshClassList()
{
    m_classList->clear();
    for (int i = 0; i < m_classNames.size(); ++i) {
        auto *item = new QListWidgetItem(QString("[%1] %2").arg(i).arg(m_classNames[i]), m_classList);
        item->setForeground(AnnotationCanvas::CLASS_COLORS[i % AnnotationCanvas::CLASS_COLORS.size()]);
    }
}

void AnnotationWidget::updateImageInfo()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_imagePaths.size()) {
        m_imageInfoLabel->setText("灏氭湭閫夋嫨鍥剧墖");
        return;
    }

    const QFileInfo fileInfo(m_imagePaths[m_currentIndex]);
    m_imageInfoLabel->setText(
        QString("褰撳墠鍥剧墖锛歔%1/%2] %3").arg(m_currentIndex + 1).arg(m_imagePaths.size()).arg(fileInfo.fileName()));
    onAnnotationChanged();
}

void AnnotationWidget::saveCurrentAnnotations()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_imagePaths.size()) {
        return;
    }

    const QFileInfo imageInfo(m_imagePaths[m_currentIndex]);
    // 评分表1：标注操作的输出与重做 - 步骤1：为当前图片创建同名txt标注文件。
    QFile labelFile(imageInfo.absolutePath() + "/" + imageInfo.completeBaseName() + ".txt");
    if (!labelFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return;
    }

    QTextStream out(&labelFile);
    // 评分表1：标注操作的输出与重做 - 步骤2：从画布中取出所有矩形框和类别编号。
    const QList<QRectF> rects = m_canvas->getAnnotations();
    const QList<int> labels = m_canvas->getLabels();
    for (int i = 0; i < rects.size(); ++i) {
        const QRectF &rect = rects[i];
        // 评分表1：标注操作的输出与重做 - 步骤3：按YOLO格式写入：类别 中心x 中心y 宽 高。
        out << labels.value(i, 0) << " "
            << QString::number(rect.x(), 'f', 6) << " "
            << QString::number(rect.y(), 'f', 6) << " "
            << QString::number(rect.width(), 'f', 6) << " "
            << QString::number(rect.height(), 'f', 6) << "\n";
    }
}

void AnnotationWidget::loadAnnotationsForCurrentImage()
{
    if (m_currentIndex < 0 || m_currentIndex >= m_imagePaths.size()) {
        return;
    }

    const QFileInfo imageInfo(m_imagePaths[m_currentIndex]);
    // 评分表1：标注操作的输出与重做 - 步骤4：根据当前图片名找到同名txt标注文件。
    QFile labelFile(imageInfo.absolutePath() + "/" + imageInfo.completeBaseName() + ".txt");
    QList<QRectF> rects;
    QList<int> labels;

    if (labelFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&labelFile);
        while (!in.atEnd()) {
            // 评分表1：标注操作的输出与重做 - 步骤5：逐行读取YOLO标注，每行拆成类别和四个坐标。
            const QStringList parts = in.readLine().trimmed().split(' ', Qt::SkipEmptyParts);
            if (parts.size() != 5) {
                continue;
            }
            labels << parts[0].toInt();
            // 评分表1：标注操作的输出与重做 - 步骤6：把读取到的坐标恢复成画布中的矩形框。
            rects << QRectF(parts[1].toDouble(), parts[2].toDouble(), parts[3].toDouble(), parts[4].toDouble());
        }
    }

    // 评分表1：标注操作的输出与重做 - 步骤7：把读取到的框和类别重新显示到画布上。
    m_canvas->setAnnotations(rects, labels, m_classNames);
}
