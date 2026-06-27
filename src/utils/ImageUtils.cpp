#include "ImageUtils.h"
#include <QPainter>
#include <QFont>

ImageUtils::ImageUtils(QObject *parent) : QObject(parent) {}

QPixmap ImageUtils::drawDetections(
    const QPixmap      &source,
    const QList<QRectF> &normalizedBoxes,
    const QList<int>    &classIds,
    const QList<double> &confidences,
    const QStringList   &classNames)
{
    QPixmap result = source.copy();
    QPainter p(&result);
    p.setRenderHint(QPainter::Antialiasing);

    static const QList<QColor> COLORS = {
        QColor("#f38ba8"), QColor("#a6e3a1"), QColor("#89b4fa"),
        QColor("#f9e2af"), QColor("#cba6f7"), QColor("#89dceb")
    };

    int w = source.width();
    int h = source.height();

    for (int i = 0; i < normalizedBoxes.size(); ++i) {
        const QRectF &nb = normalizedBoxes[i];
        int cls = (i < classIds.size()) ? classIds[i] : 0;
        double conf = (i < confidences.size()) ? confidences[i] : 0.0;
        QColor color = COLORS[cls % COLORS.size()];

        int x1 = (int)((nb.x() - nb.width() /2) * w);
        int y1 = (int)((nb.y() - nb.height()/2) * h);
        int bw = (int)(nb.width()  * w);
        int bh = (int)(nb.height() * h);

        p.setPen(QPen(color, 2));
        p.setBrush(QBrush(QColor(color.red(),color.green(),color.blue(),30)));
        p.drawRect(x1, y1, bw, bh);

        QString label = (cls < classNames.size() ? classNames[cls] : "obj")
                        + QString(" %1%").arg((int)(conf*100));
        QRect lr(x1, y1-18, qMax(bw, 60), 18);
        p.fillRect(lr, color);
        p.setPen(Qt::black);
        p.setFont(QFont("Microsoft YaHei", 9, QFont::Bold));
        p.drawText(lr, Qt::AlignCenter, label);
    }
    return result;
}

QPixmap ImageUtils::letterbox(const QPixmap &source, int size)
{
    QPixmap result(size, size);
    result.fill(Qt::black);
    QPainter p(&result);
    QPixmap scaled = source.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    int x = (size - scaled.width())  / 2;
    int y = (size - scaled.height()) / 2;
    p.drawPixmap(x, y, scaled);
    return result;
}
