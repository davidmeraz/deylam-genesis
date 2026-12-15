#include "intelligence.h"
#include "identity.h"
#include "motion.h"
#include "polish.h"
#include "atelier.h"
#include <map>
#include <algorithm>

namespace deylam {
namespace {
// Work in the comparison raster's coordinates. X is bilateral distance from
// the midline, Y runs down from the crown and Z points towards the camera.
constexpr int rows = bandEdges.back();
struct Span {
    float low = 1e5, high = -1e5;
    bool valid() const { return high > low; }
    void add(float n) {
        low = std::min(low, n);
        high = std::max(high, n);
    }
    float width() const { return high - low; }
    float mid() const { return (low + high) * .5f; }
};
using Sections = std::array<Span, rows>;
struct Profile {
    Sections width, depth, armHeight, armDepth, crown;
};
float fade(float x, float start, float end) {
    float t = std::clamp((x - start) / (end - start), 0.f, 1.f);
    return t * t * (3 - 2 * t);
}
// Average both sides of a drawing. Use the central run for the torso when
// a detached forearm is also present on the same scan line.
Span halfRow(const QImage &image, int y, int side) {
    Span span;
    for (int i = 0; i < (image.width() + 1) / 2; i++) {
        int x = side > 0 ? image.width() / 2 + i : (image.width() - 1) / 2 - i;
        if (!qRed(image.pixel(x, y))) {
            if (span.valid() && y < 250)
                break;
            continue;
        }
        float p = std::abs(x + .5f - .5f * image.width());
        span.add(std::max(0.f, p - .5f));
        span.add(p + .5f);
    }
    return span;
}
Span average(Span a, Span b) {
    if (!a.valid() || !b.valid())
        return {};
    return {(a.low + b.low) / 2, (a.high + b.high) / 2};
}
Span bilateral(const QImage &image, int y) {
    return average(halfRow(image, y, -1), halfRow(image, y, 1));
}
Span column(const QImage &image, int x) {
    Span s;
    if (x >= 0 && x < image.width())
        for (int y = 0; y < image.height(); y++)
            if (qRed(image.pixel(x, y))) {
                s.add(y);
                s.add(y + 1);
            }
    return s;
}
Span bothColumns(const QImage &image, float x) {
    return average(column(image, int(image.width() * .5f - x)),
                   column(image, int(image.width() * .5f + x)));
}
Profile target(const Registration &frame, const QImage &top) {
    Profile p;
    const auto &[front, side, back] = frame.targets;
    for (int i = 0; i < rows; i++) {
        auto a = bilateral(front, i), b = bilateral(back, i);
        // Ignore incompatible landmarks, e.g. the feet starting at different heights.
        if (a.valid() && b.valid() && std::abs(a.high - b.high) < 12 && std::abs(a.low - b.low) < 10)
            p.width[i] = average(a, b);
        for (int x = 0; x < side.width(); x++)
            if (qRed(side.pixel(x, i))) {
                p.depth[i].add(.5f * side.width() - x - 1);
                p.depth[i].add(.5f * side.width() - x);
            }
        if (i < 40 || i >= std::min(front.width(), back.width()) / 2)
            continue;
        auto f = bothColumns(front, i + .5f), r = bothColumns(back, i + .5f);
        if (f.valid() && r.valid() && std::abs(f.low - r.low) < 6)
            p.crown[i] = average(f, r);
        if (f.valid() && r.valid() && std::abs(f.mid() - r.mid()) < 7 && f.width() < 50 &&
            r.width() < 50)
            p.armHeight[i] = average(f, r);
        if (!top.isNull()) {
            float unit = float(front.width() + back.width()) / (2 * top.width());
            auto span = bothColumns(top, (i + .5f) / unit);
            if (span.valid())
                p.armDepth[i] = {span.low * unit, span.high * unit};
        }
    }
    return p;
}
struct Surface {
    QList<V> points;
    QList<QMatrix4x4> inverse;
    Profile sections;
    float scale;
    Surface(const Scene &s, const Registration &frame, bool posed) {
        const auto &body = s.meshes.first();
        QList<Skin> weights;
        Pose pose;
        if (posed) {
            auto rig = skeleton(s);
            weights = bindSkin(rig, body);
            pose = sampleClip(rig, s.motion).at(s.motion.frame);
        }
        scale = rows / (frame.high.y() - frame.low.y());
        float centre = (frame.high.z() + frame.low.z()) * .5f;
        for (int i = 0; i < body.points.size(); ++i) {
            QMatrix4x4 mat;
            if (posed) {
                mat.fill(0);
                for (int k = 0; k < 4; k++) {
                    float weight = weights[i].weights[k] / 255.f;
                    if (weight)
                        mat += pose.skin[weights[i].joints[k]] * weight;
                }
            }
            bool ok;
            inverse << mat.inverted(&ok);
            require(ok, "La pose comprime una articulación. Usa una pose neutra.");
            auto v = mat.map(body.points[i]);
            points << V(v.x(), frame.high.y() - v.y(), v.z() - centre) * scale;
        }
        // Sample edges, not just the control rings. Sparse rings otherwise leave
        // holes in the residual field at knees and wrists.
        auto scan = [](float a, float b, auto sample) {
            if (a == b)
                return;
            for (int i = std::max(0, int(std::ceil(std::min(a, b) - .5f)));
                 i < rows && i + .5f <= std::max(a, b); i++)
                sample(i, (i + .5f - a) / (b - a));
        };
        for (auto &face : body.faces)
            for (int j = 0; j < face.size(); j++) {
                V a = points[face[j]], b = points[face[(j + 1) % face.size()]];
                a.setX(std::abs(a.x()));
                b.setX(std::abs(b.x()));
                scan(a.y(), b.y(), [&](int y, float t) {
                    auto v = a + t * (b - a);
                    if (y < 250 && v.x() > 61)
                        return;
                    sections.width[y].add(v.x());
                    sections.depth[y].add(v.z());
                });
                scan(a.x(), b.x(), [&](int x, float t) {
                    auto v = a + t * (b - a);
                    if (v.y() < 62 || v.y() > 144)
                        return;
                    sections.armHeight[x].add(v.y());
                    sections.armDepth[x].add(v.z());
                });
            }
    }
};
// Each residual is smoothed along the limb and interpolated across the
// section. Clamp both displacement and compression to avoid folding thin parts.
float shift(const Sections &src, const Sections &dst, float at, float value,
            bool thicknessOnly = false) {
    float sum = 0, weights = 0;
    for (int j = std::max(0, int(at) - 4); j <= std::min(rows - 1, int(at) + 4); j++) {
        auto a = src[j], b = dst[j];
        if (!a.valid() || !b.valid() || a.width() < 2 || b.width() < 2)
            continue;
        if (!thicknessOnly && std::abs(a.mid() - b.mid()) > 12)
            continue;
        float k = std::clamp(b.width() / a.width() - 1, -.16f, .16f);
        float d = (thicknessOnly ? 0 : b.mid() - a.mid()) +
                  k * std::clamp(value - a.mid(), -.5f * a.width(), .5f * a.width());
        float w = std::max(0.f, 4.5f - std::abs(j + .5f - at));
        sum += w * std::clamp(d, -2.8f, 2.8f);
        weights += w;
    }
    return sum / std::max(weights, 7.f);
}
using Neighbors = QList<QList<int>>;
Neighbors adjacent(const Mesh &m) {
    Neighbors links(m.points.size());
    for (auto &face : m.faces)
        for (int i = 0; i < face.size(); i++) {
            auto a = face[i], b = face[(i + 1) % face.size()];
            if (!links[a].contains(b)) {
                links[a] << b;
                links[b] << a;
            }
        }
    return links;
}
// Near the collar, columns extend through the torso or a leg. Only
// the upper contour is a dependable landmark for the shoulder cap.
float crownShift(const Sections &src, const Sections &dst, float x, float y) {
    float sum = 0, weight = 0;
    for (int i = std::max(0, int(x) - 5); i <= std::min(rows - 1, int(x) + 5); ++i) {
        if (!src[i].valid() || !dst[i].valid())
            continue;
        float d = dst[i].low - src[i].low;
        if (std::abs(d) > 9)
            continue;
        float w = std::max(0.f, 5.5f - std::abs(i + .5f - x));
        sum += w * std::clamp(d, -2.8f, 2.8f) * fade(y - src[i].low, 29, 0);
        weight += w;
    }
    return sum / std::max(weight, 10.f);
}
QList<V> residual(const Scene &s, const Surface &mesh, const Profile &goal, const Neighbors &links,
                  QString region) {
    const auto &points = mesh.points;
    const auto &src = mesh.sections;
    QList<V> delta(points.size());
    QList<float> mask(points.size());
    QList<float> shoulders;
    if (region == "shoulders")
        shoulders = bodyMask(s.meshes.first(), 0, region);
    float height = s.anatomy.params["height"].toDouble() * .01;
    float chin = height * (1 - 1 / s.anatomy.params["heads"].toDouble());
    for (int i = 0; i < points.size(); i++) {
        auto v = points[i];
        float x = std::abs(v.x()), y = v.y(), z = v.z();
        // Do not stretch a lowered hand sideways to match a slice through the pelvis.
        if (x > 63 && y >= 149)
            continue;
        float arm = fade(x, 42, 63) * fade(y, 149, 124) * fade(y, 61, 77);
        float legs = fade(y, 236, 272);
        float w = !shoulders.empty()  ? shoulders[i]
                  : region == "arms"  ? arm
                  : region == "legs"  ? legs
                  : region == "torso" ? (1 - arm) * (1 - legs)
                                      : 1;
        float protect =
            fade(s.meshes.first().points[i].y(), chin - .015f * height, chin - .033f * height);
        mask[i] = w * protect;
        if (mask[i] <= 0)
            continue;
        float thick = shift(src.armDepth, goal.armDepth, x, z, true);
        V d;
        if (!shoulders.empty()) {
            float lift = crownShift(src.armHeight, goal.crown, x, y);
            d = V(0, -lift, arm * thick);
        } else {
            // An extended arm has its own vertical sections. Do not transfer the
            // chest's depth to the forearm or a bent elbow to the rib cage.
            float dx = shift(src.width, goal.width, y, x) * fade(x, 0, 10);
            float dz = shift(src.depth, goal.depth, y, z);
            float dy = shift(src.armHeight, goal.armHeight, x, y);
            d = V((v.x() < 0 ? -dx : dx) * (1 - arm), -arm * dy, std::lerp(dz, thick, arm));
        }
        delta[i] = mesh.inverse[i].mapVector(d / mesh.scale);
    }
    // Smooth displacements, never coordinates: preserve the existing sculpt.
    for (int n = 0; n < 4; n++) {
        auto next = delta;
        for (int i = 0; i < points.size(); i++) {
            if (!mask[i] || links[i].empty())
                continue;
            V mean;
            for (int j : links[i])
                mean += delta[j];
            next[i] = .42f * delta[i] + .58f * mean / links[i].size();
        }
        delta = next;
    }
    for (int i = 0; i < delta.size(); i++)
        delta[i] *= mask[i];
    return delta;
}
// Invert the local proportion map before changing the editable rest cage.
// An expression update or a project reload must reproduce the correction.
void deform(Scene &next, const QList<V> &delta, float amount) {
    auto &a = next.anatomy;
    auto &rest = a.rest[0];
    float unit = 1800.f / a.height;
    for (int i = 0; i < rest.size(); i++) {
        if (delta[i].lengthSquared() < 1e-14f)
            continue;
        V p = rest[i], dest = bodyLandmark(a, (p - a.origin) * unit) + amount * delta[i];
        for (int j = 0; j < 7; j++)
            p += .85f * (dest - bodyLandmark(a, (p - a.origin) * unit));
        rest[i] = p;
    }
    evaluateBody(next, a.params);
}
bool safe(const Mesh &start, const Mesh &end, float maxStep) {
    if (start.faces != end.faces || start.points.size() != end.points.size())
        return false;
    for (int i = 0; i < start.points.size(); i++)
        if (!((start.points[i] - end.points[i]).length() <= maxStep))
            return false;
    for (auto &face : start.faces)
        for (int i = 2; i < face.size(); i++) {
            auto normal = [&](const Mesh &m) {
                V p = m.points[face[0]];
                return V::crossProduct(m.points[face[i - 1]] - p, m.points[face[i]] - p);
            };
            auto a = normal(start), b = normal(end);
            if (a == b)
                continue;
            if (V::dotProduct(a, b) < .25f * a.lengthSquared() ||
                b.lengthSquared() > 5 * a.lengthSquared())
                return false;
        }
    return true;
}
// Transfer nearby body displacements to existing garment vertices, including
// custom pieces outside the wardrobe presets. Do not rebuild the outfit.
void followBody(const Scene &start, Scene &next) {
    auto &a = next.anatomy;
    if (a.outfit.empty())
        return;
    const auto &base = start.meshes.first().points, &points = next.meshes.first().points;
    float cell = a.height * .035f;
    using Key = std::array<int, 3>;
    auto key = [&](V p) -> Key {
        return {int(std::floor(p.x() / cell)), int(std::floor(p.y() / cell)),
                int(std::floor(p.z() / cell))};
    };
    std::map<Key, QList<int>> grid;
    for (int i = 0; i < base.size(); i++)
        grid[key(base[i])].append(i);
    for (int i = wardrobeStart(next); i < wardrobeEnd(next); i++) {
        auto &m = next.meshes[i];
        auto matrix = m.transform.matrix(), inv = matrix.inverted();
        for (auto &p : m.points) {
            auto pos = matrix.map(p);
            auto [x, y, z] = key(pos);
            V sum;
            float total = 0;
            for (int u = x - 1; u <= x + 1; u++)
                for (int v = y - 1; v <= y + 1; v++)
                    for (int w = z - 1; w <= z + 1; w++) {
                        auto hit = grid.find({u, v, w});
                        if (hit == grid.end())
                            continue;
                        for (int j : hit->second) {
                            float r = (base[j] - pos).lengthSquared() / (cell * cell);
                            if (r >= 1)
                                continue;
                            float weight = (1 - r) / (r + .001f);
                            weight *= weight;
                            sum += weight * (points[j] - base[j]);
                            total += weight;
                        }
                    }
            if (total > 0)
                p += inv.mapVector(sum / (total + 1));
        }
        m.update();
        a.rest[i] = a.evaluated[i] = m.points;
    }
}
bool improves(const J &before, const J &after) {
    double gain = 0;
    for (auto &key : plateNames) {
        auto score = [&](const J &r) { return r["views"].toObject()[key].toObject()["iou"].toDouble(); };
        double diff = score(after) - score(before);
        if (diff < 0)
            return false;
        gain += diff;
    }
    return gain > .05;
}
} // namespace
void applyBodyStroke(Scene &s, const Mesh &before, const Mesh &after) {
    if (s.anatomy.detailLevel) {
        auto &a = s.anatomy;
        auto &layer = a.detail.at(a.detailLevel - 1);
        const float height = a.params["height"].toDouble() * .01;
        require(nativeBody(s) && currentMaster(s) && before.points.size() == before.faces.size() + 2 &&
                    (layer.empty() || layer.size() == before.points.size()) &&
                    safe(before, after, height),
                "El trazo pliega la capa de detalle");
        if (layer.empty())
            layer.resize(before.points.size());
        for (int i = 0; i < layer.size(); ++i)
            layer[i] += (after.points[i] - before.points[i]) / height;
        return;
    }
    require(nativeBody(s) && currentMaster(s) && s.meshes.first().transform.matrix().isIdentity() &&
                before.points.size() == s.meshes.first().points.size() &&
                before.faces == s.meshes.first().faces && safe(before, after, s.anatomy.height),
            "Trazo inválido o pliegue excesivo. Reduce la intensidad");
    QList<V> delta;
    delta.reserve(before.points.size());
    for (int i = 0; i < before.points.size(); ++i)
        delta << after.points[i] - before.points[i];
    Scene next = s;
    deform(next, delta, 1);
    require(safe(s.meshes.first(), next.meshes.first(), s.anatomy.height),
            "El trazo invierte la superficie del personaje. Reduce la intensidad");
    followBody(s, next);
    require(currentMaster(next), "Se perdió el vínculo anatómico");
    s = std::move(next);
}
J refineSilhouette(Scene &s, const J &j) {
    require(nativeBody(s) && currentMaster(s) && s.meshes.first().visible &&
                s.meshes.first().transform.matrix().isIdentity(),
            "Se necesita un cuerpo nativo visible sin ediciones pendientes");
    int iterations = j.value("iterations").toInt(3), strength = j.value("strength").toInt(75);
    QString region = j.value("region").toString("all");
    require((!j.contains("iterations") || j["iterations"].toInt(-1) == iterations) && iterations >= 1 &&
                iterations <= 6,
            "Usa de 1 a 6 iteraciones");
    require((!j.contains("strength") || j["strength"].toInt(-1) == strength) && strength >= 1 &&
                strength <= 100,
            "Intensidad fuera de 1 a 100");
    require((!j.contains("region") || j["region"].isString()) &&
                QStringList{"all", "arms", "torso", "legs", "head", "shoulders"}.contains(region),
            "Zona de ajuste desconocida");
    for (auto key : {"preview", "motion", "top", "body"})
        require(!j.contains(key) || j[key].isBool(), "Se esperaba un booleano");
    bool preview = j["preview"].toBool(), motion = j.value("motion").toBool(true);
    bool body = j["body"].toBool();
    require(!body || !s.anatomy.detailLevel, "Vuelve al nivel Base para afinar la silueta");
    require(!body || region != "head", "Cuerpo y cráneo son ajustes distintos");
    auto measure = [&](const Scene &candidate, Registration &frame) {
        return body ? compareBody(candidate, motion, &frame)
                    : compareViews(candidate, false, motion, &frame);
    };
    if (region == "head")
        return fitHead(s, motion, preview, iterations, strength);
    Registration frame;
    Scene best = s;
    auto initial = measure(s, frame).report;
    auto report = initial;
    const bool posed = initial["posed"].toBool();
    QImage top;
    const auto overhead = (body ? bodyReferencePrefix(s) : QString{}) + "top";
    if (j.value("top").toBool(s.refs.contains(overhead)) &&
        (region == "all" || region == "arms" || region == "shoulders")) {
        require(s.refs.contains(overhead), "Falta la vista superior");
        top = overheadMask(s.refs[overhead].image);
    }
    auto goal = target(frame, top);
    auto links = adjacent(s.meshes.first());
    if (!top.isNull()) {
        auto surface = Surface(best, frame, posed);
        require(surface.sections.armDepth[150].valid() && goal.armHeight[150].valid() &&
                    goal.armDepth[150].valid(),
                "Alinea el cuerpo y los dibujos en pose T o desactiva la vista superior");
    }
    A progress;
    float gain = strength * .01f;
    for (int pass = 0; pass < iterations; pass++) {
        Surface surface(best, frame, posed);
        auto delta = residual(best, surface, goal, links, region);
        bool accepted = false;
        for (int attempt = 0; attempt < 3; attempt++) {
            Scene next = best;
            deform(next, delta, gain);
            if (safe(s.meshes.first(), next.meshes.first(), s.anatomy.height * .018f)) {
                Registration trial;
                auto scores = measure(next, trial).report;
                if (improves(report, scores)) {
                    best = next;
                    report = scores;
                    frame = trial;
                    accepted = true;
                    progress << scores["views"];
                    break;
                }
            }
            gain *= .5f;
        }
        if (!accepted)
            break;
    }
    if (!progress.empty() && !preview) {
        followBody(s, best);
        require(currentMaster(best), "El ajuste perdió el vínculo con la base");
        s = best;
    }
    return {{"before", initial},
            {"after", report},
            {"steps", progress},
            {"region", region},
            {"top", !top.isNull()},
            {"preview", preview},
            {"applied", !preview && !progress.empty()}};
}
} // namespace deylam
