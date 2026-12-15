#pragma once
#include "intelligence.h"
#include <QPainter>
namespace deylam {
inline QImage plate(bool side = false, bool alpha = false, int depth = 40) {
    QImage image(210, 440, QImage::Format_ARGB32);
    image.fill(alpha ? Qt::transparent : Qt::white);
    QPainter p(&image);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::black);
    p.drawEllipse(85, 20, 40, 54);
    p.drawRect(101, 20, 8, 4);
    p.drawRect(95, 65, 20, 30);
    for (int i = 0; i < 148; i++) {
        int width = side ? depth : i < 48 ? 86 : i < 110 ? 58 : 76;
        p.drawRect(105 - width / 2, 82 + i, width, 1);
    }
    for (int sideSign : {-1, 1}) {
        p.drawRect(91 + (side ? 0 : sideSign * 20), 210, 28, 210);
        if (!side)
            p.drawRect(96 + sideSign * 50, 92, 18, 145);
    }
    p.drawRect(3, 0, 1, 440);
    p.end();
    return image;
}
inline QImage headSheet() {
    QImage sheet(840, 880, QImage::Format_RGB32);
    sheet.fill(Qt::white);
    QPainter p(&sheet);
    p.drawImage(105, 0, plate());
    p.drawImage(525, 0, plate());
    p.drawImage(105, 440, plate(true));
    p.fillRect(451, 640, 358, 22, Qt::black);
    p.end();
    return sheet;
}
} // namespace deylam
