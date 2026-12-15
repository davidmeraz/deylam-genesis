#include "polish.h"
#include "anatomy.h"
#include "intelligence.h"
#include "master.h"
#include "topology.h"
#include <numbers>
namespace deylam {
namespace {
// Use material coordinates from a fixed master rather than world-space boxes.
// The mask follows both profiles, prior brushwork and changes of proportion.
const Mesh &atlas(int level) {
    static const Mesh base = bodyMaster(false, true);
    if (!level)
        return base;
    auto split = [](Mesh m) {
        subdivideSurface(m);
        return m;
    };
    static const Mesh first = split(base);
    if (level == 1)
        return first;
    static const Mesh second = split(first);
    return second;
}
float ease(float a, float b, float x) {
    float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3 - 2 * t);
}
float band(float x, float a, float b, float fade) { return ease(a, a + fade, x) * ease(b, b - fade, x); }
struct Landmark {
    float x, y, z, arm, along, radial;
    explicit Landmark(V p)
        : x(std::abs(p.x()) * 1000), y(p.y() * 1000), z(p.z() * 1000), arm(ease(172, 234, x)),
          along((x - 190) * .755f + (1450 - y) * .656f), radial((x - 190) * .656f + (y - 1450) * .755f) {
    }
    float weight(int region) const {
        float trunk = 1 - arm, front = ease(-12, 58, z);
        switch (region) {
        case 0:
            return 1;
        case 1:
            return trunk * band(y, 1496, 1580, 26) * ease(129, 68, x);
        case 2:
            return band(y, 1320, 1550, 48) * ease(22, 80, x) * ease(350, 240, x);
        case 3:
            return trunk * front * band(y, 1265, 1524, 60);
        case 4:
            return trunk * ease(10, -54, z) * band(y, 1020, 1540, 85);
        case 5:
            return trunk * front * band(y, 974, 1345, 70);
        case 6:
            return trunk * band(y, 834, 1110, 80);
        case 7:
            return arm * band(along, 48, 585, 67);
        case 8:
            return trunk * band(y, 96, 923, 82);
        case 9:
            return arm * ease(524, 599, along);
        case 10:
            return ease(155, 82, y);
        case 11:
            return ease(1564, 1600, y);
        case 12: // Deltoid cap, tapering towards its insertion on the arm.
            return band(x, 114, 341, 62) * band(along, -98, 163, 63) * ease(-53, 8, radial);
        case 13: // Medial upper arm and both walls of the axillary fold.
            return band(x, 123, 269, 47) * band(y, 1278, 1463, 53) * ease(-7, -48, radial);
        case 14:
            return front * band(x, 0, 205, 41) * band(y - .105f * x, 1439, 1533, 30);
        case 15:
            return ease(26, -37, z) * ease(193, 102, x) * band(y + .31f * x, 1432, 1588, 47);
        case 16: // Throat and medial clavicles, below the jaw and clear of the nape.
            return ease(1438, 1490, y) * ease(1569, 1543, y) * ease(131, 55, x) * ease(-52, 2, z);
        case 17: // Posterior pelvis, including the fold into the upper thigh.
            return trunk * ease(-16, -73, z) * band(y, 805, 1095, 70);
        case 18:
            return trunk * band(y, 465, 935, 85) * ease(0, 34, x);
        case 19:
            return trunk * band(y, 370, 563, 53);
        case 20:
            return trunk * band(y, 99, 453, 68);
        }
        return 0;
    }
    // Fill the trough along the forward axis. Following the normals here
    // would pull the two opposing slopes apart. Keep a small sternal notch
    // between the paired inner ends of the clavicles.
    V neckBaseOffset() const {
        auto bell = [](float t) { return std::exp(-t * t); };
        float throat = bell((y - 1523) / 24) * bell(x / 95);
        float collar = bell((y - 1496 - .13f * x) / 18) * bell((x - 60) / 47);
        float notch = bell((y - 1495) / 18) * bell(x / 24);
        float front = ease(4, 42, z);
        return V(0, -1.5f * notch, 6.5f * throat + 2.2f * collar - 1.6f * notch) * front;
    }
    // Paired lobes and shallow separations in millimetres. Normal displacement
    // keeps the modeling controls independent of the chosen front/back view.
    float form(int region) const {
        auto bell = [](float t) { return std::exp(-t * t); };
        auto lobe = [&](float cx, float cy, float w, float h) {
            return bell((x - cx) / w) * bell((y - cy) / h);
        };
        float f = ease(5, 67, z), b = ease(-3, -64, z);
        // Local relief independent of the broader whole-body control.
        switch (region) {
        case 1:
            return (4.2f * lobe(18 + .53f * (y - 1504), 1541, 13, 43) - 2.4f * lobe(0, 1507, 19, 21)) *
                   ease(-5, 32, z);
        case 6: // Iliac crest and the oblique transition to each thigh.
            return 5.5f * lobe(136, 1028, 40, 50) - 3.2f * lobe(76, 909 + .58f * x, 74, 25) * f +
                   3.5f * lobe(92, 911, 59, 39) * f - 2.5f * lobe(0, 1008, 52, 75) * b;
        case 12:
            return 8 * bell((along - 29) / 85) * ease(-51, 19, radial) -
                   3 * bell((along - 121) / 28) * ease(-42, 20, radial);
        case 13:
            return 6 * lobe(167 + .45f * (y - 1368), 1374, 29, 59) * f +
                   5 * lobe(165 + .32f * (y - 1350), 1363, 31, 61) * b -
                   6 * lobe(204, 1368, 40, 47) * bell(z / 39);
        case 14: {
            float ridge = 1485 + .12f * x + 7 * std::sin(x * .033f);
            return 6 * lobe(96, ridge, 105, 16) - 2.8f * lobe(102, ridge - 23, 78, 18) -
                   2 * lobe(65, ridge + 21, 52, 18);
        }
        case 15:
            return 6 * lobe(70, 1544 - .36f * x, 87, 36) - 2.5f * lobe(0, 1513, 16, 72);
        case 17: {
            // Preserve the sacrum between the two masses and taper the
            // infragluteal crease before it reaches the outer hip.
            float fold = 865 + .003f * (x - 68) * (x - 68);
            return 10 * lobe(79, 941, 62, 89) - 14 * lobe(0, 951, 22, 82) - 5 * lobe(83, fold, 65, 24) -
                   3 * lobe(0, 1040, 54, 58);
        }
        case 18: // Quadriceps, inner teardrop and paired hamstrings.
            return f * (6 * lobe(107, 705, 50, 145) + 4 * lobe(75, 550, 25, 63) +
                        3 * lobe(138, 610, 27, 89)) +
                   b * (4.5f * lobe(79, 725, 32, 140) + 4 * lobe(126, 697, 32, 149) -
                        2 * lobe(104, 630, 16, 105));
        case 19: // Patella, tendon and the hollow behind the knee.
            return (5 * lobe(108, 466, 26, 30) + 2 * lobe(108, 421, 16, 31) -
                    1.8f * lobe(108, 503, 30, 15)) *
                       f -
                   3 * lobe(108, 458, 42, 24) * b;
        case 20: // Offset the two calf heads and taper towards the tendon.
            return b * (6 * lobe(92, 314, 30, 82) + 5 * lobe(135, 346, 28, 68) -
                        2 * lobe(115, 344, 14, 64) + 2 * lobe(118, 165, 15, 60)) +
                   2.5f * f * lobe(110, 293, 15, 110);
        }
        float collar =
            4 * lobe(91, 1491 + .105f * x, 83, 12) - 1.6f * lobe(92, 1473 + .105f * x, 75, 15);
        float chest = 7 * lobe(91, 1394, 78, 64) - 2.6f * lobe(0, 1392, 14, 73) -
                      2.4f * lobe(93, 1330 + .001f * (x - 65) * (x - 65), 71, 17);
        float abs = 3.6f * (lobe(39, 1288, 37, 35) + lobe(37, 1220, 35, 34) + lobe(34, 1154, 36, 38)) -
                    1.6f * lobe(0, 1215, 11, 108) + 2 * lobe(95, 1170, 32, 100);
        float spine =
            4 * lobe(74, 1420, 58, 84) + 3 * lobe(94, 1327, 61, 105) - 2 * lobe(0, 1320, 19, 168);
        float neck = 2 * lobe(25 + (y - 1510) * .42f, 1543, 10, 28) * ease(5, 30, z);
        float deltoid = 5.5f * lobe(224, 1439, 57, 61);
        float legs = (5 * lobe(97, 701, 67, 150) + 2.7f * lobe(108, 464, 34, 30)) * f +
                     (5 * lobe(110, 330, 51, 93) + 4 * lobe(80, 956, 66, 71)) * b;
        float arms = 4.8f * bell((along - 163) / 82) * f + 3.4f * bell((along - 193) / 99) * b +
                     3 * bell((along - 385) / 71);
        return deltoid + std::lerp((collar + chest + abs) * f + spine * b + neck + legs, arms, arm);
    }
};
struct Surface {
    QList<QList<int>> links;
    explicit Surface(const Mesh &m) : links(m.points.size()) {
        // Closed, consistently wound quads supply each directed edge once.
        for (const auto &face : m.faces)
            for (int j = 0; j < face.size(); j++)
                links[face[j]] << face[(j + 1) % face.size()];
    }
    // Normal component of the edge-length weighted Laplacian. Subtract its
    // local mean to separate sudden dents from broad anatomical curvature.
    QList<float> residual(const Mesh &m) const {
        QList<float> raw(links.size()), out(links.size());
        for (int i = 0; i < links.size(); i++) {
            float total = 0, sum = 0;
            for (int j : links[i]) {
                auto d = m.points[i] - m.points[j];
                float w = 1 / std::max(1e-7f, d.length());
                total += w;
                sum += V::dotProduct(m.normals[i], d) * w;
            }
            if (total)
                raw[i] = sum / total;
        }
        for (int i = 0; i < links.size(); i++) {
            float average = 0;
            for (int j : links[i])
                average += raw[j];
            out[i] = raw[i] - .72f * average / std::max<qsizetype>(1, links[i].size());
        }
        return out;
    }
};
double volume(const Mesh &m, QList<float> *area = nullptr) {
    double sum = 0;
    if (area)
        area->fill(0, m.points.size());
    for (const auto &f : m.faces)
        for (int k = 2; k < f.size(); k++) {
            V p = m.points[f[0]], q = m.points[f[k - 1]], r = m.points[f[k]];
            V n = V::crossProduct(q - p, r - p);
            sum += V::dotProduct(p, n);
            if (area)
                for (int i : {f[0], f[k - 1], f[k]})
                    (*area)[i] += n.length() / 6;
        }
    return std::abs(sum / 6);
}
struct Review {
    double rms = 0, litres = 0;
    J data;
    Review(const Mesh &m, const Surface &surface, const QList<float> &mask) {
        auto d = surface.residual(m);
        QList<float> area;
        litres = volume(m, &area) * 1000;
        double weight = 0;
        int pits = 0, bumps = 0, peak = -1;
        std::array<double, 8> sums{}, weights{};
        std::array<V, 8> dirs;
        for (int k = 0; k < 8; k++) {
            float angle = k * std::numbers::pi_v<float> / 4;
            dirs[k] = {std::sin(angle), 0, std::cos(angle)};
        }
        for (int i = 0; i < d.size(); i++) {
            if (mask[i] <= 0)
                continue;
            double w = area[i] * mask[i], mm = d[i] * 1000;
            weight += w;
            rms += w * mm * mm;
            if (peak < 0 || std::abs(d[i]) > std::abs(d[peak]))
                peak = i;
            pits += mm < -.65;
            bumps += mm > .65;
            for (int k = 0; k < 8; k++) {
                double facing = w * std::max(0.f, V::dotProduct(m.normals[i], dirs[k]));
                weights[k] += facing;
                sums[k] += facing * mm * mm;
            }
        }
        require(peak >= 0 && weight > 0, "Región sin superficie");
        rms = std::sqrt(rms / weight);
        A angles;
        for (int k = 0; k < 8; k++)
            angles.append(J{{"yaw", 45 * k},
                            {"rmsMm", weights[k] > 0 ? QJsonValue(std::sqrt(sums[k] / weights[k]))
                                                     : QJsonValue(QJsonValue::Null)}});
        data = {{"rmsMm", rms},    {"volumeL", litres},        {"bumps", bumps},
                {"dents", pits},   {"peakMm", 1000 * d[peak]}, {"point", arr(m.points[peak])},
                {"angles", angles}};
    }
};
void relax(Mesh &m, const Surface &surface, const QList<float> &mask, float amount, bool redistribute) {
    QList<float> d;
    if (!redistribute)
        d = surface.residual(m);
    const auto previous = redistribute ? m.points : QList<V>{};
    QList<float> area;
    double initial = volume(m, &area), freeArea = 0;
    for (int i = 0; i < mask.size(); i++) {
        if (!mask[i])
            continue;
        freeArea += mask[i] * area[i];
        V delta;
        if (redistribute) {
            // Relax crowded rows at the collar and pelvis as well as their depth.
            // Limit tangential drift where the rows fan out.
            V mean;
            for (int j : surface.links[i])
                mean += previous[j];
            mean = mean / surface.links[i].size() - previous[i];
            float limit = .002f / std::max(1e-7f, mean.length());
            delta = mean * std::min(1.f, limit);
        } else {
            delta = -m.normals[i] * std::clamp(d[i], -.003f, .003f);
        }
        m.points[i] += delta * (amount * mask[i]);
    }
    require(freeArea > 0, "Región inmóvil");
    // Offset only the movable patch to recover displaced volume, including
    // the second-order change of area after the first correction.
    for (int pass = 0; pass < 2; pass++) {
        float offset = (initial - volume(m)) / freeArea;
        for (int i = 0; i < mask.size(); i++)
            if (mask[i])
                m.points[i] += m.normals[i] * (mask[i] * offset);
    }
    m.update();
}
// The deepest point of a pelvic section moves from the centre towards
// either side as the glutes are shaped. Preserve the side profile without
// pinning the old centre line. Intersect mesh edges with horizontal slices.
void matchBackProfile(const Mesh &base, Mesh &refined, const QList<float> &mask) {
    constexpr int count = 128;
    float low = 1e6f, high = -1e6f;
    for (int i = 0; i < mask.size(); ++i)
        if (mask[i]) {
            low = std::min(low, base.points[i].y());
            high = std::max(high, base.points[i].y());
        }
    if (high <= low)
        return;
    auto row = [&](V p) { return (p.y() - low) * (count - 1) / (high - low); };
    auto profile = [&](const Mesh &mesh) {
        std::array<float, count> depth;
        depth.fill(1e6f);
        for (const auto &f : mesh.faces)
            for (int i = 0; i < f.size(); ++i) {
                int a = f[i], b = f[(i + 1) % f.size()];
                if (!mask[a] && !mask[b])
                    continue;
                V p = mesh.points[a], q = mesh.points[b];
                float u = row(p), v = row(q);
                if (v <= u)
                    continue;
                for (int k = std::max(0, int(std::ceil(u))); k < count && k <= v; ++k)
                    depth[k] = std::min(depth[k], std::lerp(p.z(), q.z(), (k - u) / (v - u)));
            }
        return depth;
    };
    auto before = profile(base), after = profile(refined);
    for (int i = 0; i < mask.size(); ++i)
        if (mask[i]) {
            auto &p = refined.points[i];
            float y = row(p), sum = 0, weights = 0;
            for (int k = std::max(0, int(y) - 6); k < count && k <= y + 6; ++k) {
                if (before[k] > 1e5f || after[k] > 1e5f)
                    continue;
                float w = 7 - std::abs(k - y);
                sum += w * (before[k] - after[k]);
                weights += w;
            }
            if (weights > 0)
                p.setZ(p.z() + mask[i] * sum / weights);
        }
}
J scores(const Scene &s) {
    auto prefix = bodyReferencePrefix(s);
    for (auto name : plateNames)
        if (!s.refs.contains(prefix + name))
            return {};
    auto views = compareBody(s, true).report["views"].toObject();
    J out;
    for (auto name : plateNames)
        out[name] = views[name].toObject()["iou"];
    return out;
}
} // namespace
QList<float> surfaceRelief(const Mesh &m) { return Surface(m).residual(m); }
QList<float> bodyMask(const Mesh &m, int level, QString region) {
    int r = bodyRegions.indexOf(region);
    require(r >= 0, "Región anatómica desconocida");
    const auto &base = atlas(level);
    require(base.points.size() == m.points.size() && base.faces == m.faces,
            "Topología de cuerpo incompatible");
    QList<float> weights;
    weights.reserve(m.points.size());
    for (auto p : base.points)
        weights << Landmark(p).weight(r);
    return weights;
}
J polishBody(Scene &s, const J &j, Scene *candidate) {
    auto study = bodyStudy(s);
    const auto &base = study.active();
    int level = s.anatomy.detailLevel;
    QString region = j.value("region").toString("all");
    require(!j.contains("region") || j["region"].isString(), "Región inválida");
    auto mask = bodyMask(base, level, region);
    Surface surface(base);
    Review before(base, surface, mask);
    J out{{"level", level}, {"region", region}, {"before", before.data}, {"applied", false}};
    if (j["command"] == "anatomy.diagnose")
        return out;
    auto integer = [&](const char *key, int fallback) {
        return j.contains(key) ? j[key].toInt(-101) : fallback;
    };
    int strength = integer("strength", 55), iterations = integer("iterations", 3),
        definition = integer("definition", 0);
    require(!definition || supportsDefinition(region), "Esta zona solo admite suavizado");
    require(strength >= 0 && strength <= 100 && iterations >= 1 && iterations <= 8 &&
                definition >= -100 && definition <= 100 && (strength || definition),
            "Ajustes de pulido inválidos");
    for (auto k : {"preview", "protect"})
        require(!j.contains(k) || j[k].isBool(), "Se esperaba un booleano");
    // Keep registration anchors stable. Even a subpixel shift in a single
    // extremum can otherwise move the reference comparison for every limb.
    auto movable = mask;
    if (j.value("protect").toBool(true)) {
        V low = base.points.first(), high = low;
        for (auto p : base.points)
            for (int k = 0; k < 3; ++k) {
                low[k] = std::min(low[k], p[k]);
                high[k] = std::max(high[k], p[k]);
            }
        for (int i = 0; i < movable.size(); ++i)
            for (int k = 0; k < 3; ++k) {
                float t = base.points[i][k];
                movable[i] *= ease(.002f, .012f, std::min(t - low[k], high[k] - t));
            }
    }
    Mesh refined = base;
    bool neckBase = region == "neckBase";
    bool redistribute = neckBase || region == "pelvis";
    if (definition) {
        const auto &coords = atlas(level).points;
        int index = bodyRegions.indexOf(region);
        float scale = s.anatomy.params["height"].toDouble() / 180 * .001 * definition * .01;
        for (int i = 0; i < movable.size(); i++) {
            if (!movable[i])
                continue;
            Landmark point(coords[i]);
            V delta = neckBase ? point.neckBaseOffset() : base.normals[i] * point.form(index);
            refined.points[i] += delta * (movable[i] * scale);
        }
        refined.update();
    }
    if (strength)
        for (int n = 0; n < iterations; n++)
            relax(refined, surface, movable, strength * (redistribute ? .0025f : .0055f), redistribute);
    // Near an orthographic contour, reduce the normal component that
    // changes the outline. Keep the interior relief and tangent edits.
    if (j.value("protect").toBool(true) &&
        (region == "thighs" || region == "knees" || region == "calves" || region == "glutes")) {
        for (int i = 0; i < movable.size(); ++i) {
            if (!movable[i])
                continue;
            auto n = base.normals[i];
            V d = refined.points[i] - base.points[i];
            float x = ease(.72f, .98f, std::abs(n.x()));
            float z = ease(.74f, .98f, std::abs(n.z()));
            d.setX(d.x() * (1 - x));
            d.setY(d.y() * (1 - std::max(x, z)));
            if (region != "glutes")
                d.setZ(d.z() * (1 - z));
            refined.points[i] = base.points[i] + d;
        }
        if (region == "glutes")
            matchBackProfile(base, refined, movable);
        refined.update();
    }
    Scene next = s;
    applyBodyStroke(next, base, refined);
    auto evaluated = bodyStudy(next);
    Review after(evaluated.active(), surface, mask);
    out["after"] = after.data;
    auto prior = scores(s), proposed = prior.empty() ? J{} : scores(next);
    out["referencesBefore"] = prior;
    out["referencesAfter"] = proposed;
    QString reason;
    if (evaluated.active().points == base.points)
        reason = "Sin cambios en esta zona";
    else if (j.value("protect").toBool(true)) {
        if (after.rms > before.rms + 1e-6)
            reason = "Aumenta la irregularidad";
        if (std::abs(after.litres - before.litres) > before.litres * (definition ? .005 : .0001))
            reason = "Cambia demasiado el volumen";
        for (auto k : prior.keys())
            if (proposed[k].toDouble() < prior[k].toDouble())
                reason = "Empeora la silueta";
    }
    if (candidate)
        *candidate = std::move(evaluated);
    out["accepted"] = reason.isEmpty();
    out["reason"] = reason;
    if (reason.isEmpty() && !j["preview"].toBool()) {
        s = std::move(next);
        out["applied"] = true;
    }
    return out;
}
} // namespace deylam
