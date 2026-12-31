#include "cover.h"
#include "anatomy.h"
#include "celestial.h"
#include "identity.h"
#include "wardrobe.h"
namespace deylam {
namespace {
// Objects are turned to show three of their sides.
QQuaternion turn(const Scene &s) {
    return s.anatomy.profile.isEmpty() ? QQuaternion::fromAxisAndAngle(1, 0, 0, 16) * QQuaternion::fromAxisAndAngle(0, 1, 0, -32) : QQuaternion();
}
QImage draw(const Scene &source, QSize size, const CoverFrame &frame, const QQuaternion &rotation, bool plain);
} // namespace
CoverFrame coverFrame(const Scene &s, float aspect) {
    const auto rotation = turn(s);
    V low(1e9f, 1e9f, 1e9f), high = -low;
    for (const auto &mesh : s.meshes) {
        if (!mesh.visible)
            continue;
        const auto matrix = mesh.transform.matrix();
        for (const auto &point : mesh.points) {
            const V p = rotation.rotatedVector(matrix.map(point));
            for (int k = 0; k < 3; ++k) {
                low[k] = std::min(low[k], p[k]);
                high[k] = std::max(high[k], p[k]);
            }
        }
    }
    if (low.x() > high.x())
        return {};
    return {(low + high) / 2, std::max({(high.x() - low.x()) / aspect, high.y() - low.y(), .001f}) * 1.1f};
}
QImage coverImage(const Scene &s, QSize size, const CoverFrame &frame) {
    return draw(s, size, frame, turn(s), false);
}
QImage sideImage(const Scene &s, const QString &view, int size, const CoverFrame &frame) {
    const float angle = view == "side" ? -90 : view == "sideRight" ? 90 : view == "back" ? 180 : 0;
    // From above, the nose points down.
    const auto rotation = view == "top" ? QQuaternion::fromAxisAndAngle(1, 0, 0, 90) : QQuaternion::fromAxisAndAngle(0, 1, 0, angle);
    return draw(s, {size, size}, {rotation.rotatedVector(frame.center), frame.height}, rotation, true);
}
namespace {
QImage draw(const Scene &source, QSize size, const CoverFrame &frame, const QQuaternion &rotation, bool plain) {
    require(!size.isEmpty() && std::max(size.width(), size.height()) <= 2048 && frame.height > 0, "Tamaño de portada no válido");
    const bool body = nativeBody(source) && source.anatomy.detailLevel && motionReady(source);
    const Scene detailed = body ? characterPreview(source) : Scene{};
    const Scene &s = body ? detailed : source;
    // Twice the size, and reduced at the end, to soften the edges.
    const int wide = size.width() * 2, side = size.height() * 2;
    const float scale = side / frame.height;
    QImage image(wide, side, QImage::Format_RGB32);
    image.fill(QColor(204, 204, 204));
    for (int y = 0; y < side && !plain; ++y) {
        const float t = float(y) / side;
        auto *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < wide; ++x) {
            const float dx = (x - wide / 2.f) / side, dy = t - .42f;
            const float glow = std::max(0.f, 1 - std::sqrt(dx * dx + dy * dy) * 1.5f);
            line[x] = qRgb(24 + int(34 * glow), 26 + int(36 * glow), 32 + int(44 * glow));
        }
    }
    std::vector<float> depth(size_t(wide) * side, -1e9f);
    const V key = V(-.45f, .62f, .75f).normalized(), fill = V(.8f, .1f, .5f).normalized();
    std::vector<V> points, normals;
    // The skin under the clothes is not drawn, as in the viewport.
    std::optional<WardrobeBinding> clothes;
    if (!s.anatomy.outfit.isEmpty() && motionReady(source))
        clothes.emplace(source, s.meshes.first());
    for (const auto &mesh : s.meshes) {
        if (!mesh.visible || mesh.points.isEmpty())
            continue;
        const auto finish = surface(s, mesh);
        const float opacity = exportOpacity(finish.role);
        const auto tints = eyeColors(s.anatomy, mesh, V(finish.color.redF(), finish.color.greenF(), finish.color.blueF()));
        const V plain(finish.color.redF(), finish.color.greenF(), finish.color.blueF());
        const bool tinted = tints.size() == mesh.points.size(), shaded = mesh.normals.size() == mesh.points.size();
        const auto matrix = mesh.transform.matrix();
        const auto upright = matrix.inverted().transposed();
        points.resize(mesh.points.size());
        normals.resize(mesh.points.size());
        for (int i = 0; i < mesh.points.size(); ++i) {
            const V p = rotation.rotatedVector(matrix.map(mesh.points[i])) - frame.center;
            points[i] = V(wide / 2.f + p.x() * scale, side / 2.f - p.y() * scale, p.z());
            normals[i] = shaded ? rotation.rotatedVector(upright.mapVector(mesh.normals[i])).normalized() : V(0, 0, 1);
        }
        const auto triangle = [&](int a, int b, int c) {
            const V &p = points[a], &q = points[b], &r = points[c];
            const float area = (q.x() - p.x()) * (r.y() - p.y()) - (r.x() - p.x()) * (q.y() - p.y());
            if (std::abs(area) < 1e-6f)
                return;
            const int left = std::max(0, int(std::floor(std::min({p.x(), q.x(), r.x()})))),
                      right = std::min(wide - 1, int(std::ceil(std::max({p.x(), q.x(), r.x()})))),
                      top = std::max(0, int(std::floor(std::min({p.y(), q.y(), r.y()})))),
                      bottom = std::min(side - 1, int(std::ceil(std::max({p.y(), q.y(), r.y()}))));
            for (int y = top; y <= bottom; ++y)
                for (int x = left; x <= right; ++x) {
                    const float px = x + .5f, py = y + .5f;
                    const float u = ((q.x() - px) * (r.y() - py) - (r.x() - px) * (q.y() - py)) / area,
                                v = ((r.x() - px) * (p.y() - py) - (p.x() - px) * (r.y() - py)) / area, w = 1 - u - v;
                    if (u < 0 || v < 0 || w < 0)
                        continue;
                    const float z = u * p.z() + v * q.z() + w * r.z();
                    auto &near = depth[size_t(y) * wide + x];
                    if (z <= near)
                        continue;
                    if (opacity > .5f)
                        near = z;
                    V n = (u * normals[a] + v * normals[b] + w * normals[c]).normalized();
                    if (n.z() < 0)
                        n = -n;
                    const float light = .40f + .56f * std::max(0.f, V::dotProduct(n, key)) + .14f * std::max(0.f, V::dotProduct(n, fill));
                    const V tint = tinted ? u * tints[a] + v * tints[b] + w * tints[c] : plain;
                    auto *line = reinterpret_cast<QRgb *>(image.scanLine(y));
                    const auto mix = [&](float value, int under) {
                        return std::clamp(int(under + (value * light * 255 - under) * opacity), 0, 255);
                    };
                    line[x] = qRgb(mix(tint.x(), qRed(line[x])), mix(tint.y(), qGreen(line[x])), mix(tint.z(), qBlue(line[x])));
                }
        };
        const bool skin = clothes && &mesh == &s.meshes.first();
        for (int i = 0; i < mesh.faces.size(); ++i) {
            const auto &face = mesh.faces[i];
            for (int k = 2; k < int(face.size()) && !(skin && clothes->hides(i)); ++k)
                triangle(face[0], face[k - 1], face[k]);
        }
    }
    return image.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}
} // namespace
QImage coverImage(const Scene &s, QSize size) {
    return coverImage(s, size, coverFrame(s, float(size.width()) / size.height()));
}
} // namespace deylam
