#pragma once
#include "references/cutout.h"
#include <QMouseEvent>
#include <QPainter>
#include <QWidget>
#include <functional>

namespace deylam {
class ReferencePlate : public QWidget {
  public:
    QImage image;
    QString notice;
    // Average color around the clicked pixel.
    std::function<void(QColor)> picked;
    QRect target() const {
        QRect area({}, image.size().scaled(size() - QSize(12, 12), Qt::KeepAspectRatio));
        area.moveCenter(rect().center());
        return area;
    }
    void mousePressEvent(QMouseEvent *event) override {
        const auto area = image.isNull() ? QRect() : target();
        if (!picked || event->button() != Qt::LeftButton || !area.contains(event->pos()))
            return QWidget::mousePressEvent(event);
        const auto at = event->pos() - area.topLeft();
        const QPoint center(at.x() * image.width() / area.width(), at.y() * image.height() / area.height());
        int sum[3]{}, count = 0;
        for (int y = center.y() - 2; y <= center.y() + 2; ++y)
            for (int x = center.x() - 2; x <= center.x() + 2; ++x)
                if (image.valid(x, y)) {
                    const auto c = image.pixelColor(x, y);
                    sum[0] += c.red(), sum[1] += c.green(), sum[2] += c.blue(), ++count;
                }
        picked(QColor(sum[0] / count, sum[1] / count, sum[2] / count));
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), palette().base());
        if (image.isNull()) {
            p.drawText(rect().adjusted(16, 0, -16, 0), Qt::AlignCenter | Qt::TextWordWrap, notice);
            return;
        }
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(target(), withoutPaper(image));
    }
};
} // namespace deylam
