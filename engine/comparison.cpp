#include "intelligence.h"
#include "handcomparison.h"
#include "feet.h"
#include "torso.h"
#include "motion.h"
#include "anatomy.h"
#include <QPainter>
#include <algorithm>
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
QRgb overlay(bool mesh, bool reference, const QImage &plate, int x, int y) {
    return mesh && reference ? (plate.pixel(x, y) | 0xff000000u)
           : mesh            ? qRgb(44, 213, 193)
           : reference       ? qRgb(255, 119, 104)
                             : qRgb(27, 29, 40);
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
// Register the plan view by arm span, preserving depth in both images.
// As in the top viewport, the character faces down the image (+Z).
void compareTop(Comparison &result, const QImage &image, const QList<Projected> &geometry, V lo, V hi) {
    QImage plate, target;
    try {
        target = overheadMask(image, &plate);
    } catch (const std::runtime_error &e) {
        result.report["topWarning"] = QString::fromUtf8(e.what());
        return;
    }
    float span = hi.x() - lo.x(), depth = hi.z() - lo.z();
    if (span < 1e-6f || depth > 3 * span) {
        result.report["topWarning"] = "Se necesita una figura con envergadura visible";
        return;
    }
    constexpr int width = 768;
    float scale = width / span;
    int refHeight = std::max(1, qRound(double(width) * target.height() / target.width()));
    auto model = raster(geometry, width, std::max(1, qCeil(depth * scale)), [&](V p) {
        return QPointF((p.x() - lo.x()) * scale, (p.z() - lo.z()) * scale);
    });
    target = target.scaled(width, refHeight);
    plate = plate.scaled(width, refHeight, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    int a = depthAnchor(model), b = depthAnchor(target);
    int anchor = std::max(a, b) + 8;
    int h = anchor + std::max(model.height() - a, refHeight - b) + 8;
    QImage combined(width, h, QImage::Format_RGB32);
    Area area;
    for (int y = 0; y < h; y++) {
        auto pixels = reinterpret_cast<QRgb *>(combined.scanLine(y));
        int row = y - anchor + b, modelRow = y - anchor + a;
        for (int x = 0; x < width; x++) {
            bool reference = row >= 0 && row < refHeight && qRed(target.pixel(x, row));
            bool mesh = modelRow >= 0 && modelRow < model.height() && qRed(model.pixel(x, modelRow));
            area.total += mesh || reference;
            area.intersection += mesh && reference;
            pixels[x] = overlay(mesh, reference, plate, x, row);
        }
    }
    result.images["top"] = combined;
    auto views = result.report["views"].toObject();
    views["top"] = J{{"iou", area.percent()}};
    result.report["views"] = views;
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
            V p;
            for (int k = 0; k < 4; ++k)
                p += pose.skin[weights[i].joints[k]].map(points[i]) * (weights[i].weights[k] / 255.f);
            points[i] = p;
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
                        drawn ? QColor::fromRgba(plate.pixel(x, y)).darker(240).rgb() : qRgb(27, 29, 40);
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
            V deformed;
            for (int j = 0; j < 4; ++j)
                deformed += pose.skin[skin[i].joints[j]].map(point) * (skin[i].weights[j] / 255.f);
            point = deformed;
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
Comparison compareBody(const Scene &s, bool motion, Registration *registration) {
    auto study = bodyStudy(s);
    auto prefix = bodyReferencePrefix(s);
    for (auto key : plateNames)
        study.refs[key] = s.refs.value(prefix + key);
    if (s.refs.contains(prefix + "top"))
        study.refs["top"] = s.refs.value(prefix + "top");
    else
        study.refs.remove("top");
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
        auto model = raster(geometry, w, height, [&](V p) {
            return QPointF(.5 * w + (horizontal(p, side) - center) * scale, (hi.y() - p.y()) * scale);
        });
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
                pixels[x] = overlay(mesh, reference, plate, xx, y);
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
    if (s.refs.contains("top"))
        compareTop(result, s.refs.value("top").image, geometry, lo, hi);
    return result;
}
} // namespace deylam
