#pragma once
#include "references/intelligence.h"
#include <QPainter>
#include <cmath>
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
// Black drawing of the scene itself, with the margins of a regular plate.
inline QImage drawing(const Mesh &m, float yaw) {
    Scene s;
    const float c = std::cos(yaw * M_PI / 180), n = std::sin(yaw * M_PI / 180);
    Mesh turned = m;
    turned.name = "Figure";
    for (auto &p : turned.points)
        p = V(p.x() * c - p.z() * n, p.y(), p.x() * n + p.z() * c);
    s.append(turned);
    for (auto name : plateNames)
        s.refs[name].image = plate(name == "side");
    const auto map = compareViews(s, false, false).images["front"];
    QImage out(map.width() + 80, map.height() + 60, QImage::Format_RGB32);
    out.fill(Qt::white);
    for (int y = 0; y < map.height(); ++y)
        for (int x = 0; x < map.width(); ++x)
            if (map.pixel(x, y) != qRgb(20, 25, 41) && map.pixel(x, y) != qRgb(255, 119, 104))
                out.setPixel(x + 40, y + 30, qRgb(0, 0, 0));
    return out;
}
inline QImage plan(const Mesh &m, bool below) {
    QImage out(900, 420, QImage::Format_RGB32);
    out.fill(Qt::white);
    QPainter p(&out);
    p.setBrush(Qt::black);
    p.setPen(Qt::NoPen);
    for (const auto &f : m.faces) {
        QPolygonF shape;
        for (int i : f)
            shape << QPointF(450 + 440 * m.points[i].x(), 200 + (below ? -440 : 440) * m.points[i].z());
        p.drawPolygon(shape);
    }
    p.end();
    return out;
}
} // namespace deylam
