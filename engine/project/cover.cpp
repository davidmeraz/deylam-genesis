#include "project/cover.h"
#include "anatomy/anatomy.h"
#include "appearance/celestial.h"
#include "animation/cliptime.h"
#include "appearance/identity.h"
#include "animation/motion.h"
#include "wardrobe/wardrobe.h"
#include <atomic>
#include <thread>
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
// What the pictures of a scene share, so that a clip only moves the points.
class Figure {
    struct Layer {
        QList<V> points, normals; // Scene space, without a pose
        QList<Skin> weights;
        QList<V> tints;
        QList<Face> faces;
        V color;
        float opacity = 1;
    };
    QList<Layer> layers;

  public:
    explicit Figure(const Scene &source, const Rig *rig = nullptr);
    // Ends of the posed figure once it is turned.
    void bounds(const QQuaternion &rotation, const Pose &, V &low, V &high) const;
    QImage draw(QSize, const CoverFrame &, const QQuaternion &rotation, bool plain, const Pose *pose = nullptr) const;
};
Figure::Figure(const Scene &source, const Rig *rig) {
    const bool body = nativeBody(source) && source.anatomy.detailLevel && motionReady(source);
    const Scene detailed = body ? characterPreview(source) : Scene{};
    const Scene &s = body ? detailed : source;
    // The skin under the clothes is not drawn, as in the viewport.
    std::optional<WardrobeBinding> clothes;
    if (!s.anatomy.outfit.isEmpty() && motionReady(source))
        clothes.emplace(source, s.meshes.first(), rig);
    for (const auto &mesh : s.meshes) {
        if (!mesh.visible || mesh.points.isEmpty())
            continue;
        const auto finish = surface(s, mesh);
        Layer layer;
        layer.color = V(finish.color.redF(), finish.color.greenF(), finish.color.blueF());
        layer.opacity = exportOpacity(finish.role);
        layer.tints = eyeColors(s.anatomy, mesh, layer.color);
        const bool shaded = mesh.normals.size() == mesh.points.size();
        const auto matrix = mesh.transform.matrix();
        const auto upright = matrix.inverted().transposed();
        layer.points.reserve(mesh.points.size());
        for (const auto &point : mesh.points)
            layer.points << matrix.map(point);
        if (shaded) {
            layer.normals.reserve(mesh.points.size());
            for (const auto &normal : mesh.normals)
                layer.normals << upright.mapVector(normal);
        }
        if (rig)
            layer.weights = clothes ? clothes->skin(*rig, mesh) : bindSkin(*rig, mesh);
        const bool skin = clothes && &mesh == &s.meshes.first();
        layer.faces.reserve(mesh.faces.size());
        for (int i = 0; i < mesh.faces.size(); ++i)
            if (!skin || !clothes->hides(i))
                layer.faces << mesh.faces[i];
        layers << layer;
    }
}
void Figure::bounds(const QQuaternion &rotation, const Pose &pose, V &low, V &high) const {
    for (const auto &layer : layers)
        for (int i = 0; i < layer.points.size(); i += 7) {
            const V p = rotation.rotatedVector(SkinPoint{layer.points[i], layer.weights.at(i)}.position(pose));
            for (int k = 0; k < 3; ++k) {
                low[k] = std::min(low[k], p[k]);
                high[k] = std::max(high[k], p[k]);
            }
        }
}
QImage Figure::draw(QSize size, const CoverFrame &frame, const QQuaternion &rotation, bool plain, const Pose *pose) const {
    require(!size.isEmpty() && std::max(size.width(), size.height()) <= 2048 && frame.height > 0, "Tamaño de portada no válido");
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
    for (const auto &layer : layers) {
        const float opacity = layer.opacity;
        const auto &tints = layer.tints;
        const V plain = layer.color;
        const bool tinted = tints.size() == layer.points.size(), shaded = !layer.normals.empty();
        points.resize(layer.points.size());
        normals.resize(layer.points.size());
        for (int i = 0; i < layer.points.size(); ++i) {
            V at = layer.points[i], normal = shaded ? layer.normals[i] : V(0, 0, 1);
            if (pose) {
                const auto moved = pose->transform(layer.weights.at(i));
                at = moved.map(at);
                normal = moved.mapVector(normal);
            }
            const V p = rotation.rotatedVector(at) - frame.center;
            points[i] = V(wide / 2.f + p.x() * scale, side / 2.f - p.y() * scale, p.z());
            normals[i] = shaded ? rotation.rotatedVector(normal).normalized() : V(0, 0, 1);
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
        for (const auto &face : layer.faces)
            for (int k = 2; k < int(face.size()); ++k)
                triangle(face[0], face[k - 1], face[k]);
    }
    return image.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}
QImage draw(const Scene &source, QSize size, const CoverFrame &frame, const QQuaternion &rotation, bool plain) {
    return Figure(source).draw(size, frame, rotation, plain);
}
} // namespace
QList<QImage> clipImages(const Scene &source, const Motion &clip, int count, QSize size, const std::function<bool()> &stop) {
    require(count > 0 && count <= 60 && !size.isEmpty(), "Vista previa no válida");
    require(motionReady(source) && duration(clip) > 0, "La vista previa necesita un cuerpo y un clip");
    Scene s = source;
    s.anatomy.detailLevel = 0;
    s.motion = clip;
    const auto stopped = [&] { return stop && stop(); };
    const auto rig = skeleton(s);
    const auto poses = sampleClip(rig, s.motion);
    if (stopped())
        return {};
    const Figure figure(s, &rig);
    // A loop does not repeat its first pose. A take shows its last one.
    QList<const Pose *> steps;
    const int end = int(poses.size()) - 1;
    for (int i = 0; i < count; ++i)
        steps << &poses.at(openTake(clip) ? (count > 1 ? end * i / (count - 1) : 0) : int(poses.size()) * i / count);
    const auto rotation = QQuaternion::fromAxisAndAngle(1, 0, 0, 7) * QQuaternion::fromAxisAndAngle(0, 1, 0, 38);
    V low(1e9f, 1e9f, 1e9f), high = -low;
    for (const auto *pose : std::as_const(steps)) {
        if (stopped())
            return {};
        figure.bounds(rotation, *pose, low, high);
    }
    require(low.x() <= high.x(), "El personaje no tiene piezas visibles");
    const float aspect = float(size.width()) / size.height();
    const CoverFrame frame{(low + high) / 2, std::max({(high.x() - low.x()) / aspect, high.y() - low.y(), .001f}) * 1.1f};
    // A few threads, so that the editor keeps most of the processor.
    std::vector<QImage> images(count);
    std::atomic<int> next = 0;
    const auto work = [&] {
        for (int i = next++; i < count && !stopped(); i = next++)
            images[i] = figure.draw(size, frame, rotation, false, steps.at(i));
    };
    {
        std::vector<std::jthread> helpers;
        for (unsigned i = 1; i < std::clamp(std::thread::hardware_concurrency() / 4, 1u, 4u); ++i)
            helpers.emplace_back(work);
        work();
    }
    if (stopped())
        return {};
    return {images.begin(), images.end()};
}
QImage coverImage(const Scene &s, QSize size) {
    return coverImage(s, size, coverFrame(s, float(size.width()) / size.height()));
}
} // namespace deylam
