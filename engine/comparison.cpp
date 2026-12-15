#include "intelligence.h"
#include "motion.h"
#include "anatomy.h"
#include <QPainter>
namespace deylam {
namespace {
constexpr int height = 512;
struct Projected {
    QList<V> points;
    const Mesh *mesh;
};
struct Area {
    int intersection = 0, total = 0;
    double percent() const { return total ? qRound(1000.0 * intersection / total) / 10.0 : 0; }
};
float horizontal(V v, int side) { return side == 0 ? v.x() : side == 1 ? -v.z() : -v.x(); }
} // namespace
QString bodyReferencePrefix(const Scene &s) {
    // Never combine different sets just because one of the views is missing.
    for (QString prefix : {"body_", "head_"})
        if (std::any_of(plateNames.begin(), plateNames.end(),
                        [&](const auto &k) { return s.refs.contains(prefix + k); }) ||
            s.refs.contains(prefix + "top"))
            return prefix;
    return {};
}
Comparison compareBody(const Scene &s, bool motion, Registration *registration) {
    auto study = bodyStudy(s);
    auto prefix = bodyReferencePrefix(s);
    for (auto key : plateNames)
        study.refs[key] = s.refs.value(prefix + key);
    auto result = compareViews(study, false, motion, registration);
    result.report["body"] = true;
    result.report["references"] = prefix.isEmpty() ? "standard" : prefix.chopped(1);
    return result;
}
Comparison compareSelection(const Scene &s, const J &j) {
    for (auto key : {"outfit", "motion", "head", "body"})
        require(!j.contains(key) || j[key].isBool(), "Usa valores booleanos para comparar");
    bool motion = j.value("motion").toBool(true);
    if (j["body"].toBool()) {
        require(!j["head"].toBool() && !j["outfit"].toBool(), "Cuerpo excluye cráneo y vestuario");
        return compareBody(s, motion);
    }
    return j["head"].toBool() ? compareHead(s, motion) : compareViews(s, j["outfit"].toBool(), motion);
}
// Intersection over union of two full silhouettes, registered by height and
// horizontal centre. The reference mask retains gaps between arms and legs.
Comparison compareViews(const Scene &s, bool outfit, bool motion, Registration *registration) {
    require(!s.meshes.isEmpty(), "Abre un personaje antes de comparar");
    bool posed = motion && duration(s.motion) > 0 && motionReady(s);
    Rig rig{};
    Pose pose{};
    if (posed) {
        rig = skeleton(s);
        auto clip = sampleClip(rig, s.motion);
        require(s.motion.frame >= 0 && s.motion.frame < clip.size(), "Fotograma inválido");
        pose = clip.at(s.motion.frame);
    }
    QList<Projected> geometry;
    V lo(1e9, 1e9, 1e9), hi = -lo;
    for (const auto &m : s.meshes) {
        if (!m.visible || (!outfit && m.name.startsWith("Wear.")))
            continue;
        auto mat = m.transform.matrix();
        auto skin = posed ? bindSkin(rig, m) : QList<Skin>{};
        Projected part{{}, &m};
        for (int i = 0; i < m.points.size(); i++) {
            V p = mat.map(m.points.at(i));
            if (posed) {
                const auto &binding = skin.at(i);
                V q;
                for (int j = 0; j < 4; j++)
                    if (binding.weights[j])
                        q += pose.skin[binding.joints[j]].map(p) * (binding.weights[j] / 255.f);
                p = q;
            }
            part.points << p;
            for (int i = 0; i < 3; i++) {
                lo[i] = std::min(lo[i], p[i]);
                hi[i] = std::max(hi[i], p[i]);
            }
        }
        geometry.append(std::move(part));
    }
    require(hi.y() - lo.y() > 1e-6f, "No hay geometría visible con altura");
    float scale = height / (hi.y() - lo.y());
    require(std::max(hi.x() - lo.x(), hi.z() - lo.z()) * scale < 3 * height,
            "Se requiere un personaje vertical");
    Comparison result;
    result.report = {{"posed", posed}, {"outfit", outfit}};
    Registration local;
    auto &frame = registration ? *registration : local;
    frame.low = lo;
    frame.high = hi;
    J views;
    for (int side = 0; side < 3; side++) {
        const auto &name = plateNames.at(side);
        QImage original = s.refs.value(name).image;
        require(!original.isNull(), "Falta la referencia " + name);
        if (std::max(original.width(), original.height()) > 1024)
            original = original.scaled(1024, 1024, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        QImage mask;
        auto ref = silhouette(original, &mask);
        float refScale = float(height) / ref.bounds.height();
        int refWidth = qRound(refScale * ref.bounds.width());
        float width = std::abs(horizontal(hi - lo, side)) * scale;
        int w = std::max(qCeil(width), refWidth) + 16;
        float center = horizontal((lo + hi) * .5f, side);
        QImage model(w, height, QImage::Format_RGB32);
        model.fill(Qt::black);
        QPainter painter(&model);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::white);
        for (const auto &part : std::as_const(geometry)) {
            QList<QPointF> screen;
            screen.reserve(part.points.size());
            for (auto p : part.points)
                screen.append(
                    {.5 * w + (horizontal(p, side) - center) * scale, (hi.y() - p.y()) * scale});
            for (const auto &f : part.mesh->faces) {
                for (int j = 2; j < f.size(); j++) {
                    QPointF tri[]{screen.at(f[0]), screen.at(f[j - 1]), screen.at(f[j])};
                    painter.drawConvexPolygon(tri, 3);
                }
            }
        }
        painter.end();
        auto target = mask.copy(ref.bounds).scaled(refWidth, height);
        auto plate = original.copy(ref.bounds)
                         .scaled(refWidth, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        frame.targets[side] = target;
        Area full;
        std::array<Area, bandEdges.size() - 1> zones{};
        int zone = 0;
        for (int y = 0; y < height; y++) {
            if (y == bandEdges[zone + 1])
                ++zone;
            auto pixels = reinterpret_cast<QRgb *>(model.scanLine(y));
            for (int x = 0; x < w; x++) {
                int xx = x - (w - refWidth) / 2;
                bool reference = xx >= 0 && xx < refWidth && qRed(target.pixel(xx, y)) > 0;
                bool mesh = qRed(pixels[x]) > 0;
                if (mesh || reference) {
                    ++full.total;
                    full.intersection += mesh && reference;
                    ++zones[zone].total;
                    zones[zone].intersection += mesh && reference;
                }
                pixels[x] = mesh && reference ? (plate.pixel(xx, y) | 0xff000000u)
                            : mesh            ? qRgb(44, 213, 193)
                            : reference       ? qRgb(255, 119, 104)
                                              : qRgb(27, 29, 40);
            }
        }
        result.images[name] = model;
        J regions;
        for (int i = 0; i < bandNames.size(); i++)
            regions[bandNames[i]] = zones[i].percent();
        views[name] = J{{"iou", full.percent()}, {"headIoU", zones[0].percent()}, {"regions", regions}};
    }
    // A single orthographic body has one contour when seen from opposite directions.
    // Centre the two masks and reflect the back before measuring disagreement.
    const auto &front = frame.targets[0], &back = frame.targets[2];
    Area agreement;
    int width = std::max(front.width(), back.width());
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            int a = x - (width - front.width()) / 2;
            int b = back.width() - 1 - (x - (width - back.width()) / 2);
            bool f = a >= 0 && a < front.width() && qRed(front.pixel(a, y));
            bool r = b >= 0 && b < back.width() && qRed(back.pixel(b, y));
            agreement.total += f || r;
            agreement.intersection += f && r;
        }
    result.report["referenceIoU"] = agreement.percent();
    result.report["views"] = views;
    return result;
}
} // namespace deylam
