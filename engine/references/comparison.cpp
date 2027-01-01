#include "wardrobe/wardrobe.h"
#include "references/intelligence.h"
#include "anatomy/handcomparison.h"
#include "anatomy/feet.h"
#include "anatomy/torso.h"
#include "anatomy/reach.h"
#include "animation/motion.h"
#include "anatomy/anatomy.h"
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <optional>
namespace deylam {
namespace {
constexpr int height = 512;
// Arm span in pixels of the views from above and below.
constexpr int planWidth = 768;
struct Projected {
    QList<V> points;
    const Mesh *mesh;
};
struct Area {
    int intersection = 0, total = 0;
    double percent() const { return total ? qRound(1000.0 * intersection / total) / 10.0 : 0; }
};
// The picture grows along right and up. Their cross product points at the viewer.
struct Axes {
    V right, up{0, 1, 0};
    bool plan = false, quarter = false;
};
// yaw turns the camera towards the left side of the character, in degrees.
Axes viewAxes(const QString &view, double yaw) {
    if (view == "top")
        return {{1, 0, 0}, {0, 0, -1}, true};
    if (view == "bottom")
        return {{1, 0, 0}, {0, 0, 1}, true};
    if (view == "side")
        return {{0, 0, -1}};
    if (view == "back")
        return {{-1, 0, 0}};
    if (view == "sideRight")
        return {{0, 0, 1}};
    if (view == "front")
        return {{1, 0, 0}};
    const double angle = qDegreesToRadians(yaw);
    return {{float(std::cos(angle)), 0, float(-std::sin(angle))}, {0, 1, 0}, false, true};
}
struct Range {
    float low = 1e9f, high = -1e9f;
    float length() const { return high - low; }
};
Range extent(const QList<Projected> &geometry, V axis) {
    Range r;
    for (const auto &part : geometry)
        for (V p : part.points) {
            float n = V::dotProduct(p, axis);
            r.low = std::min(r.low, n);
            r.high = std::max(r.high, n);
        }
    return r;
}
QImage raster(const QList<Projected> &geometry, int w, int h, auto project) {
    QImage model(w, h, QImage::Format_RGB32);
    model.fill(Qt::black);
    QPainter painter(&model);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::white);
    for (const auto &part : std::as_const(geometry)) {
        QList<QPointF> screen;
        screen.reserve(part.points.size());
        for (auto p : part.points)
            screen.append(project(p));
        for (const auto &f : part.mesh->faces) {
            for (int j = 2; j < f.size(); j++) {
                QPointF tri[]{screen.at(f[0]), screen.at(f[j - 1]), screen.at(f[j])};
                painter.drawConvexPolygon(tri, 3);
            }
        }
    }
    painter.end();
    return model;
}
// Clay render with smooth normals and a depth buffer, lit from the upper left
// of the viewer. Pixels outside the model stay transparent.
QImage shade(const QList<Projected> &geometry, int w, int h, const Axes &view, auto project) {
    QImage model(w, h, QImage::Format_ARGB32);
    model.fill(Qt::transparent);
    std::vector<float> depth(size_t(w) * h, -1e9f);
    auto *pixels = reinterpret_cast<QRgb *>(model.bits());
    const V toward = V::crossProduct(view.right, view.up);
    const V key = (.7f * toward + .55f * view.up - .45f * view.right).normalized();
    const V fill = (.8f * toward + .6f * view.right).normalized();
    struct Vertex {
        QPointF at;
        double depth = 0, light = 0;
    };
    for (const auto &part : geometry) {
        QList<V> normals(part.points.size());
        for (const auto &f : part.mesh->faces)
            for (int j = 2; j < f.size(); ++j) {
                V n = V::crossProduct(part.points[f[j - 1]] - part.points[f[0]],
                                      part.points[f[j]] - part.points[f[0]]);
                for (int i : {f[0], f[j - 1], f[j]})
                    normals[i] += n;
            }
        QList<Vertex> vertices(part.points.size());
        for (int i = 0; i < vertices.size(); ++i) {
            V n = normals[i].normalized();
            vertices[i] = {project(part.points[i]), V::dotProduct(part.points[i], toward),
                           .28 + .58 * std::max(0.f, V::dotProduct(n, key)) +
                               .14 * std::max(0.f, V::dotProduct(n, fill))};
        }
        for (const auto &f : part.mesh->faces)
            for (int j = 2; j < f.size(); ++j) {
                const Vertex &a = vertices[f[0]], &b = vertices[f[j - 1]], &c = vertices[f[j]];
                const QPointF u = b.at - a.at, v = c.at - a.at;
                const double area = u.x() * v.y() - u.y() * v.x();
                if (std::abs(area) < 1e-12)
                    continue;
                auto [left, right] = std::minmax({a.at.x(), b.at.x(), c.at.x()});
                auto [top, bottom] = std::minmax({a.at.y(), b.at.y(), c.at.y()});
                const int x1 = std::min(w - 1, int(std::floor(right - .5)));
                const int y1 = std::min(h - 1, int(std::floor(bottom - .5)));
                for (int y = std::max(0, int(std::ceil(top - .5))); y <= y1; ++y)
                    for (int x = std::max(0, int(std::ceil(left - .5))); x <= x1; ++x) {
                        const QPointF p = QPointF(x + .5, y + .5) - a.at;
                        const double s = (p.x() * v.y() - p.y() * v.x()) / area;
                        const double r = (u.x() * p.y() - u.y() * p.x()) / area;
                        if (s < 0 || r < 0 || s + r > 1)
                            continue;
                        const float z = a.depth + s * (b.depth - a.depth) + r * (c.depth - a.depth);
                        if (z <= depth[size_t(y) * w + x])
                            continue;
                        depth[size_t(y) * w + x] = z;
                        const double light = a.light + s * (b.light - a.light) + r * (c.light - a.light);
                        pixels[y * w + x] =
                            qRgb(int(214 * light), int(209 * light), int(222 * light));
                    }
            }
    }
    return model;
}
constexpr QRgb background = qRgb(20, 25, 41), modelColor = qRgb(44, 213, 193),
               drawingColor = qRgb(255, 119, 104), sharedColor = qRgb(240, 240, 248);
QRgb overlay(bool mesh, bool reference, const QImage &plate, int x, int y) {
    return mesh && reference ? (plate.pixel(x, y) | 0xff000000u)
           : mesh            ? modelColor
           : reference       ? drawingColor
                             : background;
}
// A long foot or a lock of hair should not shift the whole arm line.
// Median column centres follow the arms in a T pose and ignore isolated tips.
int depthAnchor(const QImage &mask) {
    QList<int> centres;
    for (int x = 0; x < mask.width(); ++x) {
        int first = 0, last = mask.height() - 1;
        while (first <= last && !qRed(mask.pixel(x, first)))
            ++first;
        while (last >= first && !qRed(mask.pixel(x, last)))
            --last;
        if (first <= last)
            centres << (first + last) / 2;
    }
    if (centres.empty())
        return mask.height() / 2;
    auto middle = centres.begin() + centres.size() / 2;
    std::nth_element(centres.begin(), middle, centres.end());
    return *middle;
}
// The figure of a drawing without its margins. area locates it in the
// original image, from 0 to 1.
struct Plate {
    QImage drawing, mask;
    QRectF area;
};
Plate cutPlate(QImage image, bool plan) {
    Plate p;
    if (plan) {
        p.mask = overheadMask(image, &p.drawing, &p.area);
        return p;
    }
    if (std::max(image.width(), image.height()) > 1024)
        image = image.scaled(1024, 1024, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    auto box = silhouette(image, &p.mask).bounds;
    p.drawing = image.copy(box);
    p.mask = p.mask.copy(box);
    p.area = QRectF(double(box.x()) / image.width(), double(box.y()) / image.height(),
                    double(box.width()) / image.width(), double(box.height()) / image.height());
    return p;
}
// Model and drawing on one canvas. The scores and the close-ups share it.
struct Registered : Closeup {
    QImage mask;     // The drawing without the margins of the canvas
    double unit = 0; // Scene units per pixel
};
Registered join(QSize canvas, const QImage &model, QPoint modelAt, const QImage &drawing,
                const QImage &mask, QPoint plateAt) {
    Registered r;
    r.mask = mask;
    for (auto *image : {&r.model, &r.drawing}) {
        *image = QImage(canvas, QImage::Format_ARGB32);
        image->fill(Qt::transparent);
    }
    for (int y = 0; y < model.height(); ++y) {
        const auto *from = reinterpret_cast<const QRgb *>(model.constScanLine(y));
        auto *to = reinterpret_cast<QRgb *>(r.model.scanLine(y + modelAt.y())) + modelAt.x();
        for (int x = 0; x < model.width(); ++x)
            if (qRed(from[x]))
                to[x] = from[x] | 0xff000000u;
    }
    for (int y = 0; y < mask.height(); ++y) {
        const auto *filled = mask.constScanLine(y);
        const auto *from = reinterpret_cast<const QRgb *>(drawing.constScanLine(y));
        auto *to = reinterpret_cast<QRgb *>(r.drawing.scanLine(y + plateAt.y())) + plateAt.x();
        for (int x = 0; x < mask.width(); ++x)
            if (filled[x] >= 128)
                to[x] = from[x] | 0xff000000u;
    }
    return r;
}
// Scores keep the hard mask. A close-up enlarges it without steps.
QImage scaledMask(const Plate &plate, QSize size, bool smooth) {
    return plate.mask
        .scaled(size, Qt::IgnoreAspectRatio, smooth ? Qt::SmoothTransformation : Qt::FastTransformation)
        .convertToFormat(QImage::Format_Grayscale8);
}
QImage scaledDrawing(const Plate &plate, QSize size) {
    return plate.drawing.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
        .convertToFormat(QImage::Format_ARGB32);
}
// Median centre of the rows. It follows the head, the trunk and the legs, and
// ignores how far each arm reaches in a three-quarter drawing.
int bodyAxis(const QImage &mask) {
    QList<int> centres;
    for (int y = 0; y < mask.height(); ++y) {
        int first = 0, last = mask.width() - 1;
        while (first <= last && !qRed(mask.pixel(first, y)))
            ++first;
        while (last >= first && !qRed(mask.pixel(last, y)))
            --last;
        if (first <= last)
            centres << (first + last) / 2;
    }
    auto middle = centres.begin() + centres.size() / 2;
    std::nth_element(centres.begin(), middle, centres.end());
    return *middle;
}
// The vertical views share the floor, the height and the horizontal centre.
Registered registerFigure(const QList<Projected> &geometry, const Axes &view, const Plate &plate, int size,
                          bool smooth, auto paint) {
    const auto x = extent(geometry, view.right), y = extent(geometry, view.up);
    const float scale = size / y.length();
    const float zoom = float(size) / plate.mask.height();
    const QSize figure(qRound(zoom * plate.mask.width()), size);
    int w = std::max(qCeil(x.length() * scale), figure.width()) + 16;
    const float centre = (x.low + x.high) * .5f;
    const auto model = paint(w, size, [&](V p) {
        return QPointF(.5 * w + (V::dotProduct(p, view.right) - centre) * scale,
                       (y.high - V::dotProduct(p, view.up)) * scale);
    });
    const auto mask = scaledMask(plate, figure, smooth);
    int modelAt = 0, plateAt = (w - figure.width()) / 2;
    if (view.quarter) {
        plateAt = bodyAxis(model) - bodyAxis(mask);
        modelAt = std::max(0, 8 - plateAt);
        plateAt += modelAt;
        w = std::max(w + modelAt, plateAt + figure.width() + 8);
    }
    auto r = join({w, size}, model, {modelAt, 0}, scaledDrawing(plate, figure), mask, {plateAt, 0});
    r.unit = 1 / scale;
    return r;
}
// Register a view from above or below by arm span, preserving depth in both
// images. As in the top viewport, the character faces down the image (+Z).
Registered registerPlan(const QList<Projected> &geometry, const Axes &view, const Plate &plate, int width,
                        bool smooth, auto paint) {
    const auto x = extent(geometry, view.right), y = extent(geometry, view.up);
    const float span = x.length(), depth = y.length();
    require(span >= 1e-6f && depth <= 3 * span, "Se necesita una figura con envergadura visible");
    const float scale = width / span;
    const QSize figure(width,
                       std::max(1, qRound(double(width) * plate.mask.height() / plate.mask.width())));
    const auto model = paint(width, std::max(1, qCeil(depth * scale)), [&](V p) {
        return QPointF((V::dotProduct(p, view.right) - x.low) * scale,
                       (y.high - V::dotProduct(p, view.up)) * scale);
    });
    const auto mask = scaledMask(plate, figure, smooth);
    const int a = depthAnchor(model), b = depthAnchor(mask);
    const int anchor = std::max(a, b) + 8;
    auto r = join({width, anchor + std::max(model.height() - a, figure.height() - b) + 8}, model,
                  {0, anchor - a}, scaledDrawing(plate, figure), mask, {0, anchor - b});
    r.unit = 1 / scale;
    return r;
}
// Paint the difference map and measure it. Height bands only exist in the
// vertical views. The mean error is the mismatched area along the contour of
// the drawing, so a slim arm and a wide torso are measured with the same ruler.
J score(const Registered &r, bool bands, QImage &map) {
    const int w = r.model.width(), h = r.model.height();
    map = QImage(w, h, QImage::Format_RGB32);
    struct Zone {
        Area area;
        int contour = 0;
    };
    Zone full;
    std::array<Zone, bandEdges.size() - 1> zones{};
    int zone = 0;
    auto line = [](const QImage &image, int y) {
        return image.valid(0, y) ? reinterpret_cast<const QRgb *>(image.constScanLine(y)) : nullptr;
    };
    for (int y = 0; y < h; ++y) {
        if (bands && y == bandEdges[zone + 1])
            ++zone;
        const auto *model = line(r.model, y), *drawing = line(r.drawing, y);
        const auto *above = line(r.drawing, y - 1), *below = line(r.drawing, y + 1);
        auto *pixels = reinterpret_cast<QRgb *>(map.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const bool mesh = qAlpha(model[x]), drawn = qAlpha(drawing[x]);
            pixels[x] = overlay(mesh, drawn, r.drawing, x, y);
            if (!mesh && !drawn)
                continue;
            const bool edge = drawn && !(x && x + 1 < w && above && below && qAlpha(drawing[x - 1]) &&
                                         qAlpha(drawing[x + 1]) && qAlpha(above[x]) && qAlpha(below[x]));
            for (auto *part : {&full, &zones[zone]}) {
                ++part->area.total;
                part->area.intersection += mesh && drawn;
                part->contour += edge;
            }
        }
    }
    auto error = [&](const Zone &part) {
        const int wrong = part.area.total - part.area.intersection;
        return part.contour ? qRound(10000. * r.unit * wrong / part.contour) / 10. : 0;
    };
    J result{{"iou", full.area.percent()}, {"meanErrorMm", error(full)}};
    if (!bands)
        return result;
    J regions, errors;
    for (int i = 0; i < bandNames.size(); ++i) {
        regions[bandNames[i]] = zones[i].area.percent();
        errors[bandNames[i]] = error(zones[i]);
    }
    result["headIoU"] = zones[0].area.percent();
    result["regions"] = regions;
    result["zoneErrorsMm"] = errors;
    return result;
}
// A single orthographic body has one contour when seen from opposite directions.
// Centre the two masks and reflect the second before measuring disagreement.
double mirroredAgreement(const QImage &front, const QImage &back) {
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
    return agreement.percent();
}
// Turn of a three-quarter drawing, from the arm span it shows next to the front.
double quarterYaw(const QImage &quarter, const QImage &front) {
    const double ratio =
        double(quarter.width()) * front.height() / (double(quarter.height()) * front.width());
    return qRadiansToDegrees(std::acos(std::clamp(ratio, .26, .96)));
}
} // namespace
static Comparison compareUpperBody(const Scene &study, int test, const std::array<Reference, 4> &refs,
                                   bool headNeck, const Mesh *ears = nullptr) {
    require(motionReady(study) && study.meshes.size() == 1, "Abre Torso con un cuerpo nativo");
    require(test >= 0 && test <= 4, "Prueba de hombros desconocida");
    auto frames = headNeck ? headNeckFrames(study.anatomy) : torsoFrames(study.anatomy);
    const auto &mesh = study.meshes.first();
    const auto mat = mesh.transform.matrix();
    auto points = mesh.points;
    for (auto &p : points)
        p = mat.map(p);
    if (test) {
        auto rig = skeleton(study);
        auto pose = armTestPose(rig, test);
        auto weights = bindSkin(rig, mesh);
        for (int i = 0; i < points.size(); ++i) {
            points[i] = SkinPoint{points[i], weights[i]}.position(pose);
        }
    }
    Comparison result;
    J views;
    Mesh profile;
    if (!headNeck && (!refs[2].image.isNull() || !refs[3].image.isNull())) {
        const auto subset = torsoProfileSubset(study);
        for (const auto &face : mesh.faces)
            if (std::none_of(face.begin(), face.end(), [&](int j) { return subset[j] < 0; }))
                profile.faces << face;
        for (auto &edges : torsoRims(mesh, subset)) {
            if (edges.empty())
                continue;
            V center;
            for (auto [a, b] : edges) {
                center += points[a] + points[b];
                profile.faces << Face{a, b, int(points.size())};
            }
            points << center / (2 * edges.size());
        }
    }
    // A separate portrait mesh shares the projection of the neutral sculpt cage.
    QList<Projected> geometry{{points, &mesh}};
    if (headNeck && ears && ears->visible) {
        auto world = ears->points;
        const auto transform = ears->transform.matrix();
        for (auto &point : world)
            point = transform.map(point);
        geometry.append({world, ears});
    }
    for (int i = 0; i < 4; ++i) {
        const auto &r = refs[i];
        if (r.image.isNull())
            continue;
        require(r.scale > 0, "Escala del torso inválida");
        auto plate = r.image.scaledToHeight(640, Qt::SmoothTransformation);
        const auto &frame = frames[i];
        // Invert the viewport's reference transform, including per-view offsets.
        const double ratio = plate.height() / (frame.span * r.scale);
        geometry.first().mesh = !headNeck && i >= 2 ? &profile : &mesh;
        auto model = raster(geometry, plate.width(), plate.height(), [&](V p) {
            V local = frame.orientation.conjugated().rotatedVector(p - frame.center);
            return QPointF(plate.width() * .5 + local.x() * ratio - r.x * plate.height(),
                           plate.height() * (.5 - r.y) - local.y() * ratio);
        });
        QImage map(plate.size(), QImage::Format_RGB32);
        // Anchor the measurement windows to the camera, not to the changing
        // silhouette. A frontal chin overlaps the neck, so score it in profile only.
        QRect jaw, chin;
        if (headNeck && i != 1) {
            const auto &a = study.anatomy;
            double unit = a.params["height"].toDouble() * .01 / a.params["heads"].toDouble() / 225;
            double origin = bodyLandmark(a, {0, 1800, 0}).y() - 225 * unit;
            double px = plate.width() * .5 - r.x * plate.height();
            double py = plate.height() * (.5 - r.y) - (origin - frame.center.y()) * ratio;
            auto window = [&](double left, double right, double low, double high) {
                double step = unit * ratio;
                return QRectF(px + (i == 2 ? -right : left) * step, py - high * step,
                              (right - left) * step, (high - low) * step)
                    .toAlignedRect();
            };
            jaw = i == 0 ? window(-70, 70, 6, 48) : window(25, 130, -18, 47);
            if (i >= 2)
                chin = window(73, 119, -14, 23);
        }
        Area jawArea, chinArea;
        Area area;
        // The head crop includes the ears. Stop before the shoulder line so
        // the wide torso cannot dominate the head and neck measurement.
        const int from = headNeck ? 0 : qRound(.34 * plate.height());
        const int to = qRound((headNeck ? .84 : .82) * plate.height());
        for (int y = 0; y < plate.height(); ++y) {
            auto line = reinterpret_cast<QRgb *>(map.scanLine(y));
            for (int x = 0; x < plate.width(); ++x) {
                bool drawn = qAlpha(plate.pixel(x, y)) > 100;
                if (y < from || y >= to) {
                    line[x] =
                        drawn ? QColor::fromRgba(plate.pixel(x, y)).darker(240).rgb() : qRgb(20, 25, 41);
                    continue;
                }
                bool filled = qRed(model.pixel(x, y)) != 0;
                area.total += filled || drawn;
                area.intersection += filled && drawn;
                if (jaw.contains(x, y)) {
                    jawArea.total += filled || drawn;
                    jawArea.intersection += filled && drawn;
                }
                if (chin.contains(x, y)) {
                    chinArea.total += filled || drawn;
                    chinArea.intersection += filled && drawn;
                }
                line[x] = overlay(filled, drawn, plate, x, y);
            }
        }
        J score{{"iou", area.percent()}};
        auto addWindow = [&](QString key, const QRect &rect, Area local) {
            if (local.total && plate.rect().contains(rect) && rect.bottom() < to) {
                score[key + "IoU"] = local.percent();
                score[key + "Rect"] = A{rect.x(), rect.y(), rect.width(), rect.height()};
            }
        };
        addWindow("jaw", jaw, jawArea);
        addWindow("chin", chin, chinArea);
        views[torsoViews[i]] = score;
        result.images[torsoViews[i]] = map;
    }
    require(!views.empty(), "Abre una lámina del torso");
    result.report = {{"views", views}, {"pose", armTests[test]}, {"level", study.anatomy.detailLevel}};
    return result;
}

Comparison compareTorso(const Scene &study, int test, const std::array<Reference, 4> &refs) {
    return compareUpperBody(study, test, refs, false);
}

Comparison compareHeadNeck(const Scene &study, const std::array<Reference, 4> &refs, const Mesh *ears) {
    auto result = compareUpperBody(study, 0, refs, true, ears);
    result.report["ears"] = ears && ears->visible;
    return result;
}

Comparison compareReach(const Scene &study, const Reach &reach, bool details) {
    require(motionReady(study) && study.meshes.size() == 1, "Abre la zona con un cuerpo nativo");
    const auto rig = skeleton(study);
    const int test = drawnArms(study);
    const auto pose = test ? armTestPose(rig, test) : Pose{};
    const auto frames = reachFrames(rig, reach, pose);
    const auto drawings = reachDrawings(study, reach, details);
    const auto &mesh = study.meshes.first();
    const auto mat = mesh.transform.matrix();
    const auto skin = test ? bindSkin(rig, mesh) : QList<Skin>{};
    auto points = mesh.points;
    for (int i = 0; i < points.size(); ++i) {
        points[i] = mat.map(points[i]);
        if (test)
            points[i] = SkinPoint{points[i], skin[i]}.position(pose);
    }
    const QList<Projected> geometry{{points, &mesh}};
    const auto &parts = reach.parts();
    Comparison result;
    J views;
    for (int i = 0; i < 4; ++i) {
        if (drawings[i].image.isNull())
            continue;
        const auto &frame = frames[i];
        const int w = reach.legs ? 640 : 960;
        const double zoom = w / frame.size.width();
        const auto plate = reachCrop(drawings[i], frame, w);
        const int h = plate.height();
        auto cut = drawings[i];
        const auto &view = reach.views()[i];
        const bool detail = details && study.refs.contains(reach.name() + '_' + view);
        figureMask(drawings[i].image, cut.image, detail);
        cut.image = cut.image.convertToFormat(QImage::Format_RGB32);
        const auto drawn = reachCrop(cut, frame, w);
        const auto model = raster(geometry, w, h, [&](V p) {
            const V local = frame.orientation.conjugated().rotatedVector(p - frame.center) * zoom;
            return QPointF(.5 * w + local.x(), .5 * h - local.y());
        });
        const ReachBands bands(rig, pose, reach, frame);
        struct Part {
            Area area;
            int contour = 0;
            double error(double unit) const {
                return contour ? qRound(1e4 * unit * (area.total - area.intersection) / contour) / 10. : 0;
            }
        };
        Part full;
        std::array<Part, 5> sections{};
        QImage map(w, h, QImage::Format_RGB32);
        auto ink = [&](int x, int y) { return drawn.valid(x, y) && qRed(drawn.pixel(x, y)) >= 128; };
        for (int y = 0; y < h; ++y) {
            auto *line = reinterpret_cast<QRgb *>(map.scanLine(y));
            for (int x = 0; x < w; ++x) {
                const bool pen = ink(x, y), filled = qRed(model.pixel(x, y));
                const int k = bands.at({(x + .5 - .5 * w) / zoom, (.5 * h - y - .5) / zoom});
                if (k < 0) {
                    line[x] = pen ? QColor(plate.pixel(x, y)).darker(240).rgb() : background;
                    continue;
                }
                line[x] = overlay(filled, pen, plate, x, y);
                const bool edge = pen && !(ink(x - 1, y) && ink(x + 1, y) && ink(x, y - 1) && ink(x, y + 1));
                for (auto *part : {&full, &sections[k]}) {
                    part->area.total += filled || pen;
                    part->area.intersection += filled && pen;
                    part->contour += edge;
                }
            }
        }
        J errors;
        for (int k = 0; k < parts.size(); ++k)
            errors[parts[k]] = sections[k].error(1 / zoom);
        views[view] = J{{"iou", full.area.percent()},
                        {"meanErrorMm", full.error(1 / zoom)},
                        {"zoneErrorsMm", errors},
                        {"pixelMm", qRound(1e4 * drawings[i].height * drawings[i].scale /
                                           drawings[i].image.height()) / 10.},
                        {"source", detail ? "detail" : "body"}};
        result.images[view] = map;
    }
    require(!views.empty(), "Carga los dibujos de cuerpo completo para comparar esta zona");
    result.report = {{"views", views}, {"pose", armTests[test]}, {"level", study.anatomy.detailLevel}};
    if (!reach.legs)
        result.report["side"] = reach.left ? "left" : "right";
    return result;
}

static Comparison compareLimb(bool foot, const Scene &study, bool left, int test,
                              const std::array<Reference, 4> &refs) {
    require(motionReady(study) && study.meshes.size() == 1, "Abre una extremidad de un cuerpo nativo");
    require(foot ? test >= 0 && test < legTests.size() : handTests.contains(armTests.value(test)),
            "Prueba desconocida");
    for (const auto &r : refs)
        require(!r.image.isNull() && r.scale > 0, "Carga una lámina con las cuatro vistas");
    const auto &mesh = study.meshes.first();
    auto rig = skeleton(study);
    const auto pose = test ? (foot ? legTestPose(rig, test) : armTestPose(rig, test)) : Pose{};
    auto skin = test ? bindSkin(rig, mesh) : QList<Skin>{};
    auto mat = mesh.transform.matrix();
    auto mask = foot ? footMask(mesh, study.anatomy.detailLevel, "feet", left, false)
                     : handMask(mesh, study.anatomy.detailLevel, "hands", left, false);
    auto wrist = foot ? mask : handMask(mesh, study.anatomy.detailLevel, "wrists", left, false);
    // Compact the active limb once. No other limbs can enter the side profiles.
    Mesh part;
    QList<int> indices(mesh.points.size(), -1);
    for (int i = 0; i < indices.size(); ++i) {
        if (!mask[i] && !wrist[i])
            continue;
        V point = mat.map(mesh.points[i]);
        if (test) {
            point = SkinPoint{point, skin[i]}.position(pose);
        }
        indices[i] = part.points.size();
        part.points << point;
    }
    require(!part.points.empty(), "Extremidad sin geometría");
    for (const auto &face : mesh.faces) {
        if (indices[face.first()] < 0)
            continue;
        Face f;
        for (int i : face)
            if (indices[i] >= 0)
                f << indices[i];
        if (f.size() == face.size())
            part.faces << f;
    }
    const QList<Projected> geometry{{part.points, &part}};
    const int bone = foot ? (left ? FootL : FootR) : (left ? HandL : HandR);
    const auto &motion = pose.skin[bone];
    Comparison result;
    J views;
    for (int i = 0; i < 4; ++i) {
        auto frame = foot ? footFrame(rig, left, i, pose) : handFrame(rig, left, i);
        auto origin = foot ? frame.center : motion.map(frame.center);
        auto inverse = frame.orientation.conjugated();
        auto project = [&](V p) {
            V local = inverse.rotatedVector(p - origin) * (768.f / frame.span);
            return QPointF(local.x(), -local.y());
        };
        const auto &ref = refs[i];
        double h = 768. * ref.scale, w = h * ref.image.width() / ref.image.height();
        QRectF target(ref.x * h - w / 2, ref.y * h - h / 2, w, h);
        // Include overhangs in both directions, even when the model extends
        // beyond the cropped drawing. Stop both silhouettes at the wrist.
        double x0 = target.left(), x1 = target.right(), y0 = target.top(), y1 = target.bottom();
        for (V point : std::as_const(part.points)) {
            auto p = project(point);
            x0 = std::min(x0, p.x());
            x1 = std::max(x1, p.x());
            y0 = std::min(y0, p.y());
            y1 = std::max(y1, p.y());
        }
        double bottom = foot ? y1 : project(motion.map(rig[bone])).y();
        require(x1 - x0 < 4096 && bottom - y0 < 4096 && bottom > y0, "Revisa la escala de la lámina");
        const QPointF offset(8 - std::floor(x0), 8 - std::floor(y0));
        int width = qCeil(x1 + offset.x()) + 8, rows = qCeil(bottom + offset.y());
        auto model = raster(geometry, width, rows, [&](V p) { return project(p) + offset; });
        QImage plate(width, rows, QImage::Format_ARGB32);
        plate.fill(Qt::transparent);
        {
            QPainter painter(&plate);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            painter.drawImage(target.translated(offset), ref.image);
        }
        QImage combined(width, rows, QImage::Format_RGB32);
        Area area;
        int modelOnly = 0, referenceOnly = 0;
        // A side drawing can continue above the atlas cut. Start at the
        // first rendered row of the isolated ankle, keeping the original
        // projection and counting all gaps below that line.
        const bool profile = foot && i >= 2;
        bool aboveAnkle = profile;
        int excluded = 0;
        QRect bounds;
        for (int y = 0; y < rows; ++y) {
            auto line = reinterpret_cast<QRgb *>(combined.scanLine(y));
            const auto *drawing = reinterpret_cast<const QRgb *>(plate.constScanLine(y));
            const auto *shape = reinterpret_cast<const QRgb *>(model.constScanLine(y));
            if (aboveAnkle && std::any_of(shape, shape + width, [](QRgb px) { return qRed(px) != 0; }))
                aboveAnkle = false;
            int first = width, last = -1;
            for (int x = 0; x < width; ++x) {
                bool a = qRed(shape[x]), b = qAlpha(drawing[x]) >= 128;
                if (aboveAnkle && b) {
                    ++excluded;
                    b = false;
                }
                if (a || b) {
                    first = std::min(x, first);
                    last = x;
                    ++area.total;
                    area.intersection += a && b;
                    modelOnly += a && !b;
                    referenceOnly += b && !a;
                }
                line[x] = overlay(a, b, plate, x, y);
            }
            if (last >= first)
                bounds |= QRect(first, y, last - first + 1, 1);
        }
        const auto &name = (foot ? footViews : handViews)[i];
        if (!area.intersection && !referenceOnly) {
            views[name] = J{{"warning", foot ? "La vista del pie está vacía"
                                             : "La referencia queda vacía por encima de la muñeca"}};
            continue;
        }
        J scores{{"iou", area.percent()},
                 {"modelOnly", modelOnly},
                 {"referenceOnly", referenceOnly},
                 {"intersection", area.intersection},
                 {"union", area.total}};
        if (profile) {
            scores["excludedAboveAnkle"] = excluded;
            auto full = area;
            full.total += excluded;
            scores["fullIou"] = full.percent();
        }
        views[name] = scores;
        result.images[name] = combined.copy(bounds.adjusted(-6, -6, 6, 0).intersected(combined.rect()));
    }
    result.report = {{"side", left ? "left" : "right"},
                     {"pose", (foot ? legTests : armTests).at(test)},
                     {"level", study.anatomy.detailLevel},
                     {"views", views}};
    return result;
}
Comparison compareHand(const Scene &study, bool left, int test, const std::array<Reference, 4> &refs) {
    return compareLimb(false, study, left, test, refs);
}
Comparison compareFoot(const Scene &study, bool left, int test, const std::array<Reference, 4> &refs) {
    return compareLimb(true, study, left, test, refs);
}
QString bodyReferencePrefix(const Scene &s) {
    // Never combine different sets just because one of the views is missing.
    for (QString prefix : {"body_", "head_"})
        if (std::any_of(plateNames.begin(), plateNames.end(),
                        [&](const auto &k) { return s.refs.contains(prefix + k); }) ||
            s.refs.contains(prefix + "top"))
            return prefix;
    return {};
}
static Comparison compareFigure(const Scene &, bool outfit, bool motion, Registration *, bool tpose,
                                const Mesh *extra);
Comparison compareBody(const Scene &s, bool motion, Registration *registration, bool tpose) {
    auto study = bodyStudy(s);
    auto prefix = bodyReferencePrefix(s);
    for (const auto &key : bodyViews)
        if (plateNames.contains(key) || s.refs.contains(prefix + key))
            study.refs[key] = s.refs.value(prefix + key);
        else
            study.refs.remove(key);
    // The drawings include the ears, a separate piece outside the neutral body.
    const Mesh *ears = nullptr;
    for (const auto &m : s.meshes)
        if (m.name == "Face.Ears" && m.visible)
            ears = &m;
    auto result = compareFigure(study, false, motion, registration, tpose, ears);
    result.report["body"] = true;
    result.report["references"] = prefix.isEmpty() ? "standard" : prefix.chopped(1);
    return result;
}
Comparison compareSelection(const Scene &s, const J &j) {
    for (auto key : {"outfit", "motion", "head", "body", "tpose"})
        require(!j.contains(key) || j[key].isBool(), "Usa valores booleanos para comparar");
    bool motion = j.value("motion").toBool(true), tpose = j["tpose"].toBool();
    if (j["body"].toBool()) {
        require(!j["head"].toBool() && !j["outfit"].toBool(), "Cuerpo excluye cráneo y vestuario");
        return compareBody(s, motion, nullptr, tpose);
    }
    return j["head"].toBool() ? compareHead(s, motion, nullptr, tpose)
                              : compareViews(s, j["outfit"].toBool(), motion, nullptr, tpose);
}
Comparison compareViews(const Scene &s, bool outfit, bool motion, Registration *registration, bool tpose) {
    return compareFigure(s, outfit, motion, registration, tpose, nullptr);
}
// Intersection over union of two full silhouettes, registered by height and
// horizontal centre. The reference mask retains gaps between arms and legs.
static Comparison compareFigure(const Scene &s, bool outfit, bool motion, Registration *registration,
                                bool tpose, const Mesh *extra) {
    require(!s.meshes.isEmpty(), "Abre un personaje antes de comparar");
    require(!tpose || motionReady(s), "La pose en T requiere un cuerpo nativo sin ediciones pendientes");
    bool posed = !tpose && motion && duration(s.motion) > 0 && motionReady(s);
    Rig rig{};
    Pose pose{};
    if (posed || tpose)
        rig = skeleton(s);
    if (tpose)
        pose = levelArms(rig);
    if (posed) {
        auto clip = sampleClip(rig, s.motion);
        require(s.motion.frame >= 0 && s.motion.frame < clip.size(), "Fotograma inválido");
        pose = clip.at(s.motion.frame);
    }
    Comparison result;
    V lo(1e9, 1e9, 1e9), hi = -lo;
    std::optional<WardrobeBinding> fit;
    if (outfit && (posed || tpose))
        fit.emplace(s, s.meshes.first(), &rig);
    auto place = [&](const Mesh &m) {
        auto mat = m.transform.matrix();
        QList<Skin> skin;
        if (posed || tpose)
            skin = fit ? fit->skin(rig, m) : bindSkin(rig, m);
        Mesh part;
        part.faces = m.faces;
        part.points.reserve(m.points.size());
        for (int i = 0; i < m.points.size(); i++) {
            V p = mat.map(m.points.at(i));
            if (posed || tpose) {
                p = SkinPoint{p, skin.at(i)}.position(pose);
            }
            part.points << p;
            for (int i = 0; i < 3; i++) {
                lo[i] = std::min(lo[i], p[i]);
                hi[i] = std::max(hi[i], p[i]);
            }
        }
        result.figure.append(std::move(part));
    };
    for (const auto &m : s.meshes)
        if (m.visible && (outfit || !m.name.startsWith("Wear.")))
            place(m);
    if (extra)
        place(*extra);
    QList<Projected> geometry;
    for (const auto &m : std::as_const(result.figure))
        geometry.append({m.points, &m});
    require(hi.y() - lo.y() > 1e-6f, "No hay geometría visible con altura");
    float scale = height / (hi.y() - lo.y());
    require(std::max(hi.x() - lo.x(), hi.z() - lo.z()) * scale < 3 * height,
            "Se requiere un personaje vertical");
    result.report = {{"posed", posed}, {"outfit", outfit}};
    if (tpose)
        result.report["tpose"] = true;
    Registration local;
    auto &frame = registration ? *registration : local;
    frame.low = lo;
    frame.high = hi;
    J views;
    // Returns the mask of the drawing at the height of the score.
    auto compare = [&](const QString &name, const QImage &front = {}) {
        const auto image = s.refs.value(name).image;
        const bool plan = name == "top" || name == "bottom";
        const auto plate = cutPlate(image, plan);
        double yaw = 0;
        if (!front.isNull())
            yaw = name == "quarterBack" ? 180 - quarterYaw(plate.mask, front) : quarterYaw(plate.mask, front);
        const auto axes = viewAxes(name, yaw);
        // The four original views keep the rasterizer behind their scores. The
        // depth buffer covers the same pixel centres several times faster.
        const bool original = bodyViews.indexOf(name) < 4;
        auto paint = [&](int w, int h, auto project) {
            return original ? raster(geometry, w, h, project) : shade(geometry, w, h, axes, project);
        };
        const auto r = plan ? registerPlan(geometry, axes, plate, planWidth, false, paint)
                            : registerFigure(geometry, axes, plate, height, false, paint);
        QImage map;
        auto values = score(r, !plan, map);
        // What one pixel of the drawing covers. A smaller error is noise.
        const double pixels =
            plan ? plate.area.width() * image.width() : plate.area.height() * image.height();
        values["pixelMm"] = qRound(10000 * r.unit * (plan ? planWidth : height) / pixels) / 10.;
        if (yaw)
            values["yaw"] = qRound(yaw * 10) / 10.;
        views[name] = values;
        result.images[name] = map;
        result.drawings[name] = image;
        return r.mask;
    };
    for (int side = 0; side < 3; side++) {
        const auto &name = plateNames.at(side);
        require(!s.refs.value(name).image.isNull(), "Falta la referencia " + name);
        frame.targets[side] = compare(name);
    }
    result.report["referenceIoU"] = mirroredAgreement(frame.targets[0], frame.targets[2]);
    // Level arms span nearly the height of the figure. The relaxed pose of the
    // native body stays below four fifths.
    if (frame.targets[0].width() > .87 * height)
        result.report["referenceTpose"] = true;
    // The other drawings are optional. A faulty one is reported on its own.
    for (const auto &name : bodyViews) {
        if (plateNames.contains(name) || !s.refs.contains(name))
            continue;
        try {
            const auto mask = compare(name, name.startsWith("quarter") ? frame.targets[0] : QImage());
            if (name == "sideRight")
                result.report["profileIoU"] = mirroredAgreement(frame.targets[1], mask);
        } catch (const std::runtime_error &e) {
            if (name == "top")
                result.report["topWarning"] = QString::fromUtf8(e.what());
            else
                views[name] = J{{"warning", QString::fromUtf8(e.what())}};
        }
    }
    result.report["views"] = views;
    return result;
}
Closeup closeup(const Comparison &data, const QString &view, int size) {
    require(data.images.contains(view) && data.drawings.contains(view), "Esa vista no tiene comparación");
    const auto &original = data.drawings[view];
    const auto axes = viewAxes(view, data.report["views"].toObject()[view].toObject()["yaw"].toDouble());
    auto plate = cutPlate(original, axes.plan);
    const auto &a = plate.area;
    plate.drawing = original.copy(QRectF(a.x() * original.width(), a.y() * original.height(),
                                         a.width() * original.width(), a.height() * original.height())
                                      .toRect());
    if (size <= 0)
        size = std::clamp(axes.plan ? plate.drawing.width() : plate.drawing.height(), 1200, 2048);
    QList<Projected> geometry;
    for (const auto &m : data.figure)
        geometry.append({m.points, &m});
    auto paint = [&](int w, int h, auto project) { return shade(geometry, w, h, axes, project); };
    return axes.plan ? registerPlan(geometry, axes, plate, size, true, paint)
                     : registerFigure(geometry, axes, plate, size, true, paint);
}
QImage differencePicture(const Closeup &detail) {
    const int w = detail.model.width(), h = detail.model.height();
    QImage picture(w, h, QImage::Format_RGB32);
    for (int y = 0; y < h; ++y) {
        const auto *model = reinterpret_cast<const QRgb *>(detail.model.constScanLine(y));
        const auto *drawing = reinterpret_cast<const QRgb *>(detail.drawing.constScanLine(y));
        auto *pixels = reinterpret_cast<QRgb *>(picture.scanLine(y));
        for (int x = 0; x < w; ++x)
            pixels[x] = overlay(qAlpha(model[x]), qAlpha(drawing[x]), detail.drawing, x, y);
    }
    return picture;
}
QImage blendPicture(const Closeup &detail, double model) {
    const int w = detail.model.width(), h = detail.model.height();
    const int weight = qRound(256 * std::clamp(model, 0., 1.));
    // Thick enough to remain visible when the picture is reduced to the window.
    const int stroke = std::max(1, qRound(std::max(w, h) / 500.));
    QImage picture(w, h, QImage::Format_RGB32);
    auto filled = [&](const QImage &image, int x, int y) {
        return x >= 0 && x < w && y >= 0 && y < h &&
               qAlpha(reinterpret_cast<const QRgb *>(image.constScanLine(y))[x]);
    };
    auto outline = [&](const QImage &image, int x, int y) {
        return filled(image, x, y) && !(filled(image, x - stroke, y) && filled(image, x + stroke, y) &&
                                        filled(image, x, y - stroke) && filled(image, x, y + stroke));
    };
    for (int y = 0; y < h; ++y) {
        const auto *a = reinterpret_cast<const QRgb *>(detail.drawing.constScanLine(y));
        const auto *b = reinterpret_cast<const QRgb *>(detail.model.constScanLine(y));
        auto *pixels = reinterpret_cast<QRgb *>(picture.scanLine(y));
        for (int x = 0; x < w; ++x) {
            const bool drawn = outline(detail.drawing, x, y), modelled = outline(detail.model, x, y);
            if (drawn || modelled) {
                pixels[x] = drawn && modelled ? sharedColor : drawn ? drawingColor : modelColor;
                continue;
            }
            const QRgb from = qAlpha(a[x]) ? a[x] : background, to = qAlpha(b[x]) ? b[x] : background;
            auto mix = [&](int p, int q) { return (p * (256 - weight) + q * weight) / 256; };
            pixels[x] =
                qRgb(mix(qRed(from), qRed(to)), mix(qGreen(from), qGreen(to)), mix(qBlue(from), qBlue(to)));
        }
    }
    return picture;
}
} // namespace deylam
