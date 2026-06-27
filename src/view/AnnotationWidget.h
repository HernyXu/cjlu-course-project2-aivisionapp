#pragma once
#include <QWidget>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QComboBox>
#include <QLineEdit>
#include <QSplitter>
#include <QScrollArea>
#include <QStringList>
#include <QPixmap>
#include "../viewmodel/AnnotationViewModel.h"

// 自定义标注画布
class AnnotationCanvas : public QLabel
{
public:
    explicit AnnotationCanvas(QWidget *parent = nullptr);

    void setPixmap(const QPixmap &pixmap);
    void setAnnotations(const QList<QRectF> &rects, const QList<int> &labels, const QStringList &classNames);
    void setCurrentClass(int classId);
    QList<QRectF>   getAnnotations()  const { return m_rects; }
    QList<int>      getLabels()       const { return m_labels; }
    int             getSelectedIndex() const { return m_selectedIndex; }

    void clearAnnotations();
    void deleteSelectedAnnotation();
    void setSelectedClass(int classId);
    void setZoom(double zoom);
    double getZoom() const { return m_zoom; }
    void resetView();
    void rotateClockwise();
    void setPanMode(bool enabled);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    QPointF toImageCoords(const QPointF &widgetPos) const;
    QPointF toWidgetCoords(const QPointF &imagePos) const;
    QRectF  toWidgetRect(const QRectF &imageRect) const;
    int     hitTest(const QPointF &imagePos) const;

    QPixmap     m_originalPixmap;
    QList<QRectF>   m_rects;  // 归一化坐标 (cx, cy, w, h) in [0,1]
    QList<int>      m_labels;

    int     m_currentClass   = 0;
    int     m_selectedIndex  = -1;
    bool    m_drawing        = false;
    bool    m_dragging       = false;
    bool    m_panning        = false;
    bool    m_panMode        = false;
    QPointF m_drawStart;
    QPointF m_drawCurrent;
    QPointF m_dragOffset;
    QPointF m_dragStart;
    QRectF  m_dragOriginalRect;
    QPointF m_panStart;
    QPointF m_panOrigin;

    double  m_zoom    = 1.0;
    QPointF m_offset  = {0, 0};

    QStringList m_classNames;

public:
    // 色板（public以便外部访问）
    static const QList<QColor> CLASS_COLORS;
};

// 标注主界面
class AnnotationWidget : public QWidget
{
public:
    explicit AnnotationWidget(QWidget *parent = nullptr);

private slots:
    void openFolder();
    void prevImage();
    void nextImage();
    void saveAnnotations();
    void loadImageAt(int index);
    void onAnnotationChanged();
    void addClass();
    void deleteClass();
    void onClassListClicked(QListWidgetItem *item);
    void zoomIn();
    void zoomOut();
    void resetZoom();
    void deleteSelectedBox();
    void clearAllBoxes();
    void applyClassToSelectedBox();
    void rotateImage();
    void togglePanMode(bool checked);

private:
    void setupUI();
    void refreshClassList();
    void updateImageInfo();
    void saveCurrentAnnotations();
    void loadAnnotationsForCurrentImage();

    AnnotationCanvas    *m_canvas;
    QScrollArea         *m_scrollArea;

    // 图片列表
    QListWidget         *m_imageList;
    QStringList          m_imagePaths;
    int                  m_currentIndex = -1;

    // 类别管理
    QListWidget         *m_classList;
    QStringList          m_classNames;
    QLineEdit           *m_classInput;
    QPushButton         *m_addClassBtn;
    QPushButton         *m_delClassBtn;

    // 工具按钮
    QPushButton         *m_openFolderBtn;
    QPushButton         *m_prevBtn;
    QPushButton         *m_nextBtn;
    QPushButton         *m_saveBtn;
    QPushButton         *m_zoomInBtn;
    QPushButton         *m_zoomOutBtn;
    QPushButton         *m_resetZoomBtn;
    QPushButton         *m_deleteBoxBtn;
    QPushButton         *m_clearBoxBtn;
    QPushButton         *m_applyClassBtn;
    QPushButton         *m_rotateBtn;
    QPushButton         *m_panBtn;

    // 状态信息
    QLabel              *m_imageInfoLabel;
    QLabel              *m_annotCountLabel;
    QLabel              *m_statusLabel;
    QLabel              *m_zoomLabel;

    AnnotationViewModel *m_viewModel;
};
