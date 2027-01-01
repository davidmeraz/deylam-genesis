#include "appearance/strands.h"
#include "appearance/identity.h"

namespace deylam {
// Blonde plates use a warmer, less red pigment than the skin. A painted
// mask takes precedence, including for hair colors outside this palette.
QImage hairMask(const Scene &s, QString side) {
    auto source = s.refs.value("hair_" + side).image;
    require(!source.isNull(), "Falta referencia de cabello");
    auto mask = s.refs.value("mask_hair_" + side).image;
    if (!mask.isNull())
        return mask.convertToFormat(QImage::Format_RGB32);
    require(source.height() <= 8 * source.width(), "Lámina demasiado alta");
    mask = source.scaledToWidth(512, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < mask.height(); y++)
        for (int x = 0; x < mask.width(); x++) {
            auto pixel = mask.pixel(x, y);
            int r = qRed(pixel), g = qGreen(pixel), b = qBlue(pixel);
            bool hair = qAlpha(pixel) > 100 && r > 68 && r > b + 20 &&
                        g - b > (r - g) * (r > 211 ? .78 : .68) && g - b < 1.65 * (r - g) && r > g + 8;
            mask.setPixel(x, y, hair ? qRgb(255, 255, 255) : qRgb(0, 0, 0));
        }
    // Suppress isolated compression noise and small breaks along inked edges.
    auto result = mask.convertToFormat(QImage::Format_RGB32);
    for (int y = 2; y < mask.height() - 2; y++)
        for (int x = 2; x < mask.width() - 2; x++) {
            int neighbors = 0;
            for (int j = -2; j <= 2; j++)
                for (int i = -2; i <= 2; i++)
                    neighbors += qRed(mask.pixel(x + i, y + j)) > 127;
            result.setPixel(x, y, neighbors >= 13 ? qRgb(255, 255, 255) : qRgb(0, 0, 0));
        }
    return result;
}
namespace {
struct Score {
    int both = 0, either = 0;
    void add(bool a, bool b) {
        both += a && b;
        either += a || b;
    }
    QJsonValue value() const {
        return either ? QJsonValue(100. * both / either) : QJsonValue(QJsonValue::Null);
    }
};
struct Projection {
    int w, h;
    std::vector<float> depth;
    std::vector<unsigned char> label;
    void triangle(V a, V b, V c, int id) {
        V u = b - a, v = c - a;
        float det = u.x() * v.y() - u.y() * v.x();
        if (std::abs(det) < 1e-6f)
            return;
        int l = std::max(0, int(std::min({a.x(), b.x(), c.x()})));
        int r = std::min(w - 1, int(std::max({a.x(), b.x(), c.x()})));
        int t = std::max(0, int(std::min({a.y(), b.y(), c.y()})));
        int bottom = std::min(h - 1, int(std::max({a.y(), b.y(), c.y()})));
        for (int y = t; y <= bottom; y++)
            for (int x = l; x <= r; x++) {
                float dx = x + .5f - a.x(), dy = y + .5f - a.y();
                float f = (dx * v.y() - dy * v.x()) / det, g = (u.x() * dy - u.y() * dx) / det;
                if (f < 0 || g < 0 || f + g > 1)
                    continue;
                float z = a.z() + u.z() * f + v.z() * g;
                int i = y * w + x;
                if (z > depth[i]) {
                    depth[i] = z;
                    label[i] = id;
                }
            }
    }
};
} // namespace
J compareHair(const Scene &scene, QMap<QString, QImage> *images) {
    require(!scene.anatomy.hair.locks.empty() && currentMaster(scene), "Se necesita cabello editable");
    auto s = characterPreview(scene);
    J result;
    for (QString side : {"front", "side", "back", "top"}) {
        auto ref = s.refs.value("hair_" + side);
        if (ref.image.isNull())
            continue;
        QImage mask = hairMask(s, side);
        int w = mask.width(), h = mask.height();
        require(ref.height * ref.scale > 1e-5f && h <= 4096 && w <= 4096, "Referencia fuera de rango");
        QImage map = ref.image.scaled(w, h).convertToFormat(QImage::Format_RGB32);
        Projection p{w, h, std::vector<float>(w * h, -1e6f), std::vector<unsigned char>(w * h)};
        auto project = [&](V v) {
            v -= ref.anchor;
            if (side == "side")
                v = {-v.z(), v.y(), v.x()};
            if (side == "back")
                v = {-v.x(), v.y(), -v.z()};
            if (side == "top")
                v = {v.x(), -v.z(), v.y()};
            float k = h / (ref.height * ref.scale);
            return V(w * .5f - ref.x * h + v.x() * k, h * .5f - ref.y * h - v.y() * k, v.z());
        };
        for (auto &m : std::as_const(s.meshes)) {
            bool hair = m.name.startsWith("Hair.");
            if (!m.visible || (!hair && m.name != "Body" && m.name != "Face.Ears"))
                continue;
            auto mat = m.transform.matrix();
            QList<V> points;
            points.reserve(m.points.size());
            for (auto v : m.points)
                points << project(mat.map(v));
            for (auto &face : m.faces)
                for (int k = 2; k < face.size(); k++)
                    p.triangle(points[face[0]], points[face[k - 1]], points[face[k]], hair ? 2 : 1);
        }
        Score visible, fringe, forehead;
        int count = 0;
        float unit = headUnit(s.anatomy), top = s.anatomy.params["height"].toDouble() * .01;
        auto center = project({0, top - 78 * unit, 0});
        float u = unit * h / (ref.height * ref.scale);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                bool a = p.label[y * w + x] == 2, b = qRed(mask.pixel(x, y)) > 127;
                visible.add(a, b);
                count += b;
                if (side == "front" && std::abs(x - center.x()) < 60 * u &&
                    std::abs(y - center.y()) < 41 * u) {
                    fringe.add(a, b);
                    if (std::abs(x - center.x()) < 46 * u)
                        forehead.add(!a, !b);
                }
                if (a != b)
                    map.setPixel(x, y, a ? qRgb(36, 195, 181) : qRgb(251, 105, 91));
            }
        J scores{{"iou", count ? visible.value() : QJsonValue(QJsonValue::Null)},
                 {"maskPixels", count},
                 {"manual", s.refs.contains("mask_hair_" + side)}};
        if (side == "front" && count) {
            scores["fringe"] = fringe.value();
            scores["forehead"] = forehead.value();
        }
        result[side] = scores;
        if (images)
            images->insert(side, map);
    }
    require(!result.isEmpty(), "Carga primero la lámina de cabello");
    return result;
}
} // namespace deylam
