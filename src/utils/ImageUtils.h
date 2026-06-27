#pragma once
#include <QObject>
#include <QPixmap>

class ImageUtils : public QObject
{
public:
    explicit ImageUtils(QObject *parent = nullptr);

    // 在图片上绘制检测框（用于显示推理结果）
    static QPixmap drawDetections(
        const QPixmap &source,
        const QList<QRectF> &normalizedBoxes,
        const QList<int>    &classIds,
        const QList<double> &confidences,
        const QStringList   &classNames
    );

    // 将图片缩放到指定尺寸（保持宽高比，填充黑边）
    static QPixmap letterbox(const QPixmap &source, int size);
};
