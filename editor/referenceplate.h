#pragma once
#include <QPainter>
#include <QWidget>

namespace deylam {
class ReferencePlate : public QWidget {
  public:
    QImage image;
    QString notice;
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#1b1c25"));
        if (image.isNull()) {
            p.drawText(rect().adjusted(16, 0, -16, 0), Qt::AlignCenter | Qt::TextWordWrap, notice);
            return;
        }
        QRect target({}, image.size().scaled(size() - QSize(12, 12), Qt::KeepAspectRatio));
        target.moveCenter(rect().center());
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(target, image);
    }
};
} // namespace deylam
