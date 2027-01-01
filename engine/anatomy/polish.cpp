#include "anatomy/volume.h"
#include "modeling/field.h"
#include "anatomy/polish.h"
#include "anatomy/feet.h"
#include "anatomy/anatomy.h"
#include "references/intelligence.h"
#include "anatomy/master.h"
#include "animation/motion.h"
#include "modeling/topology.h"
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
    float weight(int region, Finger finger) const {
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
        case 21:
            return arm * band(along, 468, 586, 37);
        case 22:
        case 23:
            if (finger.digit < 0 || (region == 23) != (finger.digit % 5 == 0))
                return 0;
            return ease(0, 1.5f, finger.along);
        case 24:
            return band(y, 41, 168, 45) * ease(91, 28, z);
        case 25:
            return ease(70, 125, z) * ease(87, 49, y);
        case 26: // Upper trunk, neck and proximal arms. Fade below the jaw and before the elbows.
            return band(y, 1140, 1580, 42) * ease(355, 265, x);
        case 27: // Fade at the collar, keeping the shoulders out of the brush.
            return ease(1470, 1520, y) * ease(135, 70, x);
        case 28: // Cranial vault and occiput.
            return ease(1590 + 84 * front, 1655 + 74 * front, y);
        case 29: // Mandible, from the chin up to the jaw angle.
            return band(y - .43f * x, 1545, 1638, 28) * ease(0, 46, z);
        case 30:
            return band(y, 1544, 1620, 22) * ease(52, 19, x) * ease(46, 80, z);
        case 31:
            return band(y, 1480, 1624, 43) * ease(0, -34, z) * ease(103, 48, x);
        case 32: // The arm by sections. The elbow lies 302 mm from the shoulder.
            return arm * band(along, 52, 292, 48);
        case 33:
            return arm * band(along, 236, 368, 46);
        case 34:
            return arm * band(along, 312, 548, 50);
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
        case 9:
        case 21: {
            // Undo the forearm twist to distinguish dorsal, palm and thumb sides.
            float angle = ease(320, 565, along) * 1.02f;
            float depth = z - std::max(0.f, along - 302) * .145f;
            float up = radial * std::cos(angle) + depth * std::sin(angle);
            float lateral = depth * std::cos(angle) - radial * std::sin(angle);
            auto pad = [&](float t, float w, float r, float h) {
                return bell((along - t) / w) * bell((lateral - r) / h);
            };
            float wrist =
                2.8f * pad(537, 16, -24, 10) + 2.1f * pad(548, 18, 23, 11) - 1.3f * pad(553, 10, 0, 18);
            if (region == 21)
                return wrist;
            float dorsal = ease(-6, 8, up), knuckles = 0;
            for (float x : {-30, -10, 10, 30})
                knuckles += 2.1f * pad(632 - .007f * x * x, 12, x, 8) + .85f * pad(598, 33, .82f * x, 5);
            return wrist + dorsal * knuckles +
                   (1 - dorsal) * (3.1f * pad(586, 29, 22, 16) + 2.2f * pad(593, 35, -25, 14) -
                                   2.4f * pad(603, 22, 0, 14));
        }
        case 10:
        case 24:
        case 25: {
            float ankle = 5.2f * lobe(150, 82, 17, 18) + 4.6f * lobe(90, 97, 16, 17);
            ankle = ankle * bell((z + 5) / 26) + 3.5f * lobe(120, 111, 12, 49) * ease(-12, -28, z);
            if (region == 24)
                return ankle;
            float top = ease(16, 40, y);
            float ball = 3.5f * lobe(85, 30, 17, 24) * bell((z - 117) / 35);
            float toes = 0;
            for (float groove : {97, 113, 128, 142})
                toes -= 6.0f * bell((x - groove) / 4.3f);
            float fore =
                ball + ease(112, 153, z) * (ease(4, 20, y) * (toes + 1.8f) + 2.8f * bell((x - 86) / 14) -
                                            .10f * std::max(0.f, x - 119));
            if (region == 25)
                return fore;
            float arch = bell((z - 39) / 54) * ease(129, 87, x) * ease(62, 13, y);
            return ankle + fore - 6.5f * arch + 4 * lobe(119, 38, 29, 26) * ease(-13, -48, z) +
                   3.8f * bell((z - 69) / 39) * bell((x - 105) / 28) * top;
        }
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
    Review(const Mesh &m, const Surface &surface, const QList<float> &mask,
           QList<float> *residual = nullptr) {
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
        if (residual)
            *residual = std::move(d);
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
// Restore the cross sections of flattened phalanges relative to each
// sculpted knuckle. Do not move the web or use a nearest-finger search.
QList<V> fingerOffsets(const Scene &s, const Mesh &body, int level) {
    const auto &digits = fingerMap(body);
    auto reference = bodyMaster(s.anatomy.profile == "female", true);
    for (int l = 0; l < level; l++)
        subdivideSurface(reference);
    std::array<V, 10> anchors{};
    std::array<int, 10> count{};
    QList<V> offsets(body.points.size());
    float scale = s.anatomy.params["height"].toDouble() / 180;
    for (int i = 0; i < digits.size(); ++i) {
        auto [digit, t] = digits[i];
        if (digit < 0)
            continue;
        offsets[i] = reference.points[i] * scale - body.points[i];
        if (t == 1) {
            anchors[digit] += offsets[i];
            ++count[digit];
        }
    }
    for (int i = 0; i < digits.size(); ++i) {
        auto [digit, t] = digits[i];
        if (digit < 0)
            continue;
        V correction = offsets[i] - anchors[digit] / count[digit];
        float cap = digit % 5 == 0 ? 5 : 6;
        float pad = .9f * ease(cap - 1, cap, t);
        offsets[i] = correction * std::min(1.f, .012f * scale / std::max(correction.length(), 1e-8f)) +
                     body.normals[i] * (pad * .001f * scale);
    }
    return offsets;
}
void easeWebbing(const Mesh &base, Mesh &refined, const Surface &surface, const QList<float> &movable,
                 int strength, int iterations) {
    // Distribute crowded rows at the web and first ring of each finger.
    const auto &digits = fingerMap(base);
    QList<float> bridge(movable.size());
    for (int i = 0; i < digits.size(); ++i)
        if (digits[i].digit >= 0) {
            float w = ease(2.f, .5f, digits[i].along);
            bridge[i] = w;
            if (w > 0)
                for (int j : surface.links[i])
                    if (digits[j].digit < 0)
                        bridge[j] = .7f;
        }
    for (int iter = 0; iter < iterations; ++iter) {
        const auto last = refined.points;
        for (int i = 0; i < bridge.size(); ++i)
            if (bridge[i] * movable[i] > 0) {
                V avg;
                for (int j : surface.links[i])
                    avg += last[j];
                refined.points[i] += (avg / surface.links[i].size() - last[i]) *
                                     (strength * .0025f * bridge[i] * movable[i]);
            }
    }
}

// At webbing, tips and the sole adjacent triangles can be far smaller
// than a brush step. Back off locally before the final whole-mesh check.
void limitExtremities(const Mesh &base, Mesh &next) {
    for (int pass = 0; pass < 16; ++pass) {
        next.update();
        QSet<int> tight;
        for (const auto &face : base.faces)
            for (int k = 2; k < face.size(); ++k) {
                int a = face[0], b = face[k - 1], c = face[k];
                auto cross = [&](const Mesh &m) {
                    return V::crossProduct(m.points[b] - m.points[a], m.points[c] - m.points[a]);
                };
                auto u = cross(base), v = cross(next);
                auto facing = [&](const Mesh &m, V n) {
                    V sum;
                    for (int i : face)
                        sum += m.normals[i];
                    return V::dotProduct(sum, n);
                };
                if (u == v)
                    continue;
                if ((facing(next, v) < 0 && facing(base, u) > 0) ||
                    V::dotProduct(u, v) < .34f * u.lengthSquared() ||
                    v.lengthSquared() > 4 * u.lengthSquared()) {
                    tight.insert(a);
                    tight.insert(b);
                    tight.insert(c);
                }
            }
        if (tight.empty())
            return;
        for (int i : tight)
            next.points[i] = .5f * (base.points[i] + next.points[i]);
    }
    next.update();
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
    const auto &digits = fingerMap(base);
    for (int i = 0; i < base.points.size(); ++i)
        weights << Landmark(base.points[i]).weight(r, digits[i]);
    return weights;
}
QList<float> footMask(const Mesh &m, int level, QString zone, bool left, bool mirror) {
    require(footZones.contains(zone), "Zona de pie desconocida");
    auto mask = bodyMask(m, level, zone == "ankles" || zone == "forefeet" ? zone : "feet");
    const auto &base = atlas(level);
    for (int i = 0; i < mask.size(); ++i) {
        if (!mirror && (base.points[i].x() > 0) != left)
            mask[i] = 0;
        if (!mask[i])
            continue;
        Landmark p(base.points[i]);
        if (zone == "heel")
            mask[i] *= ease(14, -30, p.z) * ease(106, 58, p.y);
        if (zone == "arch")
            mask[i] *= band(p.z, -16, 114, 34) * ease(65, 18, p.y);
        if (zone == "instep")
            mask[i] *= band(p.z, -14, 153, 38) * ease(14, 42, p.y);
        if (zone == "toes" || zone == "bigToe" || zone == "littleToe") {
            // The outer toes recede towards the ankle. Use the neutral atlas
            // so the falloff stays put across strokes and pose changes.
            mask[i] *= ease(103, 146, p.z + .56f * std::abs(p.x - 119)) * ease(63, 36, p.y);
            if (zone == "bigToe")
                mask[i] *= ease(106, 86, p.x);
            if (zone == "littleToe")
                mask[i] *= ease(137, 159, p.x);
        }
    }
    return mask;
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
    auto prior = scores(s);
    Mesh refined = base;
    bool neckBase = region == "neckBase";
    bool redistribute = neckBase || region == "pelvis";
    if (definition && (region == "fingers" || region == "thumbs")) {
        auto delta = fingerOffsets(s, base, level);
        for (int i = 0; i < movable.size(); ++i)
            refined.points[i] += delta[i] * (definition * .005f * movable[i]);
        refined.update();
    } else if (definition) {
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
    bool hand = region == "wrists" || region == "hands" || region == "fingers" || region == "thumbs";
    if (hand || region == "feet" || region == "ankles" || region == "forefeet") {
        if (j.value("protect").toBool(true) && !prior.empty()) {
            // Work in the reference pose. In particular the forearms may
            // twist almost 90 degrees between the A and T poses.
            Pose pose;
            if (duration(s.motion)) {
                auto clip = sampleClip(skeleton(s), s.motion);
                pose = clip.at(s.motion.frame);
            }
            for (int i = 0; i < movable.size(); ++i) {
                if (!movable[i])
                    continue;
                bool left = base.points[i].x() > 0;
                auto &mat = pose.skin[hand ? (left ? HandL : HandR) : (left ? FootL : FootR)];
                V delta = mat.mapVector(refined.points[i] - base.points[i]);
                // Keep front and back silhouettes stable where a finger
                // is narrower than a pixel. Ease off the side contour of the foot.
                delta.setX(0);
                if (hand)
                    delta.setY(0);
                else {
                    auto p = atlas(level).points[i] * 1000;
                    delta.setY(delta.y() * ease(100, 143, p.z()) * ease(8, 28, p.y()) *
                               ease(1.f, .5f, std::abs(base.normals[i].x())));
                }
                if (!hand)
                    delta.setZ(delta.z() *
                               ease(.98f, .64f, std::abs(mat.mapVector(base.normals[i]).z())));
                refined.points[i] = base.points[i] + mat.transposed().mapVector(delta);
            }
        }
        if (hand && strength)
            easeWebbing(base, refined, surface, movable, strength, iterations);
        limitExtremities(base, refined);
    }
    Scene next = s;
    applyBodyStroke(next, base, refined);
    auto evaluated = bodyStudy(next);
    Review after(evaluated.active(), surface, mask);
    out["after"] = after.data;
    auto proposed = prior.empty() ? J{} : scores(next);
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

namespace {
// Locate the throat and upper sternum on the unchanging master, then
// measure their actual positions on the user's sculpt, in the current layer.
V anchor(const Mesh &m, int level, V target) {
    const auto &p = atlas(level).points;
    float best = 1e10f;
    int index = 0;
    for (int i = 0; i < p.size(); ++i) {
        float d = (p[i] * 1000 - target).lengthSquared();
        if (d < best) {
            best = d;
            index = i;
        }
    }
    return m.points[index];
}
void blendThroat(Mesh &m, int level, QList<float> &mask, float strength, float scale) {
    auto top = anchor(m, level, {0, 1557, 38});
    auto chest = anchor(m, level, {0, 1448, 104});
    float span = (top.y() - chest.y()) / scale;
    require(span > 50 && span < 185, "Revisa los puntos de referencia del cuello");
    float slope = std::clamp((chest.z() - top.z()) / scale / (span * .53f), .15f, .68f);
    for (int i = 0; i < mask.size(); ++i) {
        if (!mask[i])
            continue;
        auto p = (m.points[i] - top) / scale;
        float x = std::abs(p.x()), h = -p.y(), z = p.z();
        mask[i] *= ease(0, 22, h) * ease(108, 34, x) * ease(-36, -8, z);
        if (!mask[i])
            continue;
        // Vertical cylinder and sloping chest plane. Sample the zero set
        // along +Z so the two flanks of a deep crease cannot cross.
        float offset =
            (chest.z() - top.z()) / scale + slope * (h - span) - .0025f * x * x * ease(82, 25, h);
        float neck = std::hypot(x, z + 66) - 66;
        float plane = (z - offset) / std::hypot(1.f, slope);
        float field = smoothUnion(neck, plane, 24);
        auto bell = [](float a) { return std::exp(-a * a); };
        float tendon = bell((x - std::max(14.f, 36 - .38f * h)) / 11) * bell((h - 36) / 34);
        float notch = bell(x / 16) * bell((h - 57) / 17);
        float collar = bell((x - 50) / 34) * bell((h - 64 + .14f * x) / 16);
        float sternum = 3.5f * bell(x / 27) * bell((h - 86) / 22);
        float delta =
            std::clamp(-field + sternum + 1.9f * tendon - 1.25f * notch + 2.6f * collar, -4.f, 18.f);
        m.points[i].setZ(m.points[i].z() + scale * strength * mask[i] * delta);
    }
    updateSurfaceNormals(m);
}

// Work in head units (225 from chin to crown). A cubic follows the lower
// border from the chin to the angle, then turns up towards the ear.
void shapeJaw(Mesh &m, const Anatomy &a, QList<float> &mask, float strength, const J &j) {
    const float unit = a.params["height"].toDouble() * .01 / a.params["heads"].toDouble() / 225;
    const V chin = bodyLandmark(a, {0, 1800, 0}) - V(0, 225 * unit, 0);
    auto control = [&](QString name) {
        int value = j.contains(name) ? j[name].toInt(-1) : 100;
        require(value >= 0 && value <= 100, "Control de mandíbula fuera de 0–100");
        return value * .01f;
    };
    float edge = control("jawEdge"), angle = control("jawAngle");
    float tip = control("chinTaper"), hollow = control("underChin");
    auto bell = [](float t) { return std::exp(-t * t); };
    for (int i = 0; i < mask.size(); ++i) {
        if (!mask[i])
            continue;
        V v = (m.points[i] - chin) / unit;
        float x = std::abs(v.x()), y = v.y(), z = v.z();
        mask[i] *= ease(-30, -10, y) * ease(70, 45, y) * ease(0, 24, z) * ease(78, 57, x) *
                   (1 - ease(95, 112, z) * ease(11, 28, y));
        if (!mask[i])
            continue;
        float t = std::clamp((96 - z) / 82, 0.f, 1.f);
        float guide = -6 + t * (14 + t * (44 - 14 * t)) + 11 * ease(27, 9, z);
        float h = y - guide;
        float side = ease(0, 27, x);
        float body = ease(27, 55, z) * ease(100, 72, z);
        float corner = bell((z - 25) / 27) * ease(24, 44, x);
        // Blend a lateral plane above the edge into a recessed underside.
        float ledge = ease(-15, 8, h);
        float dx = edge * body * side * (3.3f * bell((h - 2) / 12) - 3.9f * bell((h + 13) / 14)) +
                   angle * corner *
                       (2.6f * ledge * bell((h - 14) / 25) - 4.6f * (1 - ledge) * bell((h + 9) / 17));
        float dy = -edge * side * body * 1.9f * bell(h / 12);
        // Round off the chin pad and lift its underside gradually back to the throat.
        float pad = tip * ease(65, 90, z) * bell((y - 1) / 15);
        dx -= pad * .16f * x * ease(37, 13, x);
        dy += pad * (.6f - 1.6f * bell(x / 10));
        float floor = hollow * bell((z - 76) / 10) * bell((y + 4) / 14) * bell(x / 29);
        dy += 3.9f * floor;
        float dz =
            pad * (3.8f * bell((y + 5) / 7) - 2.2f * bell((y - 11) / 10)) * bell(x / 19) - .8f * floor;
        m.points[i] += V(v.x() < 0 ? -dx : dx, dy, dz) * (unit * strength * mask[i]);
    }
    updateSurfaceNormals(m);
}

// In head coordinates the pad rolls from the front into the underside.
// Keep the side taper symmetric and independent of the surface normal.
void shapeChin(Mesh &m, const Anatomy &a, QList<float> &mask, float strength, const J &j) {
    auto control = [&](QString key, int initial) {
        int value = j.contains(key) ? j[key].toInt(101) : initial;
        require(value >= -100 && value <= 100, "Control de mentón fuera de −100 a 100");
        return value * .01f;
    };
    float projection = control("chinProjection", ChinProfile::projection),
          height = control("chinHeight", ChinProfile::height);
    float roundness = control("chinRoundness", ChinProfile::roundness),
          definition = control("chinDefinition", ChinProfile::definition);
    const float unit = a.params["height"].toDouble() * .01 / a.params["heads"].toDouble() / 225;
    const V origin = bodyLandmark(a, {0, 1800, 0}) - V(0, 225 * unit, 0);
    auto bell = [](float t) { return std::exp(-t * t); };
    for (int i = 0; i < mask.size(); ++i) {
        if (!mask[i])
            continue;
        V p = (m.points[i] - origin) / unit;
        float x = std::abs(p.x()), y = p.y(), z = p.z();
        // Keep the throat, mouth and cheeks outside both the guide and fairing.
        mask[i] *= ease(55, 76, z) * ease(36, 18, x) * band(y, -26, 33, 12);
        if (!mask[i])
            continue;
        float pad = ease(69, 99, z) * bell(x / 24) * ease(23, 2, y);
        float underside = bell((y + 6) / 15) * bell(x / 23);
        float dz = projection * 9 * pad;
        float dy = height * 8 * underside;
        // Lift the flat behind the tip and roll the anterior corner inward.
        dy += roundness * underside * (1.4f * bell((z - 80) / 13) - 2.2f * bell((z - 66) / 8));
        dz -= roundness * 3 * pad * bell((y + 5) / 6);
        // Shallow mentolabial fold with a soft return to the pad below.
        float groove = ease(82, 102, z) * bell(x / 15);
        dz += definition * groove *
              (1.15f * bell((y - 7) / 3) - 3.6f * bell((y - 14.7f) / 4.3f) +
               3.55f * bell((y - 20.5f) / 3.5f));
        float dx = -.33f * roundness * p.x() * bell((y - 1) / 13) * ease(73, 97, z);
        m.points[i] += V(dx, dy, dz) * (unit * strength * mask[i]);
    }
    updateSurfaceNormals(m);
}

// Work on the paired lateral surfaces in the same head frame as the chin.
// Shape a broad malar plane and roll the lower jaw into its underside.
void shapeFacialPlanes(Mesh &m, const Anatomy &a, QList<float> &mask, float strength, const J &j) {
    auto control = [&](QString key, int initial) {
        int n = j.contains(key) ? j[key].toInt(101) : initial;
        require(n >= -100 && n <= 100, "Control de planos faciales fuera de −100 a 100");
        return n * .01f;
    };
    const float taper = control("jawBlend", FacialPlanes::blend);
    const float lift = control("jawUnderside", FacialPlanes::underside);
    const float malar = control("cheekProjection", FacialPlanes::projection);
    const float plane = control("cheekPlane", FacialPlanes::plane);
    const float unit = a.params["height"].toDouble() * .01 / a.params["heads"].toDouble() / 225;
    const V origin = bodyLandmark(a, {0, 1800, 0}) - V(0, 225 * unit, 0);
    auto bell = [](float t) { return std::exp(-t * t); };
    for (int i = 0; i < mask.size(); ++i) {
        if (!mask[i])
            continue;
        V p = (m.points[i] - origin) / unit;
        float x = std::abs(p.x()), y = p.y(), z = p.z();
        // Exclude the centreline, ear roots, eyes, lips and throat, also during fairing.
        mask[i] *= band(y, -5, 81, 14) * ease(17, 36, x) * ease(14, 34, z) * ease(119, 99, z);
        if (!mask[i])
            continue;
        // The angle climbs toward the ear. Avoid a horizontal groove across the ramus.
        float h = y - (24 - .31f * (z - 42));
        float angle = bell((h - 4) / 12) * bell((z - 44) / 23);
        float floor = bell((h + 8) / 13) * bell((z - 61) / 21);
        // Carry the zygomatic prominence obliquely toward the temple and
        // blend into the flatter cheek below it, clear of the lip corners.
        float arch = y - (63 - .26f * (z - 86));
        float crest = bell(arch / 15) * bell((z - 88) / 22);
        float hollow = bell((arch + 23) / 17) * bell((z - 74) / 24);
        float dx = -6.5f * taper * angle + 2.6f * malar * crest - 3.2f * plane * hollow;
        float dy = 4.5f * lift * floor;
        float dz = 4.6f * malar * crest - 1.6f * plane * hollow;
        m.points[i] += V(p.x() < 0 ? -dx : dx, dy, dz) * (unit * strength * mask[i]);
    }
    updateSurfaceNormals(m);
}

// Signed distance to a tube swept along a cubic Bezier in head coordinates.
// Project onto segments rather than isolated samples to keep the ridge continuous.
struct Sweep {
    std::array<V, 25> points;
    Sweep(V a, V b, V c, V d) {
        for (int k = 0; k < int(points.size()); ++k) {
            float t = float(k) / (points.size() - 1), u = 1 - t;
            points[k] = a * (u * u * u) + b * (3 * u * u * t) + c * (3 * u * t * t) + d * (t * t * t);
        }
    }
    float distance(V p, float radius) const {
        float best = 1.e9f;
        for (int k = 1; k < int(points.size()); ++k) {
            auto e = points[k] - points[k - 1], v = p - points[k - 1];
            float t = std::clamp(V::dotProduct(v, e) / e.lengthSquared(), 0.f, 1.f);
            best = std::min(best, (v - t * e).lengthSquared());
        }
        return std::sqrt(best) - radius;
    }
};

// The same five fields drive the brush mask, simulation and inspection map.
// Distances are measured on a mirrored half-head in chin-relative coordinates.
struct JawGuide {
    const Sweep masseter{{53, 63, 51}, {52, 51, 46}, {49, 39, 39}, {47, 30, 35}};
    const Sweep border{{12, -4, 96}, {34, 3, 75}, {46, 19, 48}, {47, 28, 34}};
    const Sweep ramus{{46, 22, 40}, {48, 26, 32}, {47, 36, 26}, {47, 46, 23}};
    const Sweep floor{{8, -5, 77}, {21, 1, 60}, {34, 9, 47}, {40, 16, 34}};
    const Sweep recess{{9, -9, 57}, {25, -5, 49}, {38, 3, 33}, {43, 14, 22}};
    float unit;
    V origin;
    explicit JawGuide(const Anatomy &a)
        : unit(a.params["height"].toDouble() * .01 / a.params["heads"].toDouble() / 225),
          origin(bodyLandmark(a, {0, 1800, 0}) - V(0, 225 * unit, 0)) {}
    JawLayers sample(V point) const {
        V p = (point - origin) / unit;
        p.setX(std::abs(p.x()));
        float x = p.x(), y = p.y(), z = p.z();
        float mask =
            band(y, -31, 74, 19) * ease(4, 25, z) * ease(98, 78, z) * ease(4, 18, x) * ease(76, 58, x);
        if (!mask)
            return {};
        auto field = [&](const Sweep &curve, float radius) {
            return ease(radius, -radius, curve.distance(p, radius));
        };
        return {mask * field(masseter, 14), mask * field(border, 11), mask * field(ramus, 12),
                mask * field(floor, 13), mask * field(recess, 14)};
    }
};

void structureJaw(Mesh &m, const Anatomy &a, QList<float> &mask, float strength, const J &j) {
    const JawGuide guide(a);
    JawLayers controls;
    for (int k = 0; k < int(controls.size()); ++k) {
        const auto &key = jawControls[k];
        int value = j.contains(key) ? j[key].toInt(101) : jawDefaults[k];
        require(value >= -100 && value <= 100, "Control mandibular fuera de −100 a 100");
        controls[k] = value * .01f;
    }
    for (int i = 0; i < mask.size(); ++i) {
        if (!mask[i])
            continue;
        auto fields = guide.sample(m.points[i]);
        mask[i] *= *std::max_element(fields.begin(), fields.end());
        if (!mask[i])
            continue;
        for (int k = 0; k < int(fields.size()); ++k)
            fields[k] *= controls[k];
        auto [muscle, rim, angle, underside, throat] = fields;
        // Roll the side into a flatter underside. The inner surface moves
        // up and in, leaving a continuous lip of bone below the masseter.
        float dx = 3.4f * muscle + 2.4f * rim + .9f * angle - 3.4f * underside - 4.4f * throat;
        float dy = -2.5f * rim - 2.8f * angle + 4.2f * underside + .8f * throat;
        float dz = .8f * muscle - 2.5f * angle - .7f * underside - 4.3f * throat;
        m.points[i] +=
            V(m.points[i].x() < guide.origin.x() ? -dx : dx, dy, dz) * (guide.unit * strength * mask[i]);
    }
    updateSurfaceNormals(m);
}

void separateJaw(Mesh &m, const Anatomy &a, QList<float> &mask, float strength, const J &j) {
    auto control = [&](QString key) {
        int n = j.contains(key) ? j[key].toInt(-1) : 100;
        require(n >= 0 && n <= 100, "Control cervical fuera de 0–100");
        return n * .01f;
    };
    float border = control("border"), recess = control("recess"), throat = control("throat"),
          muscle = control("muscle");
    const float unit = a.params["height"].toDouble() * .01 / a.params["heads"].toDouble() / 225;
    const V chin = bodyLandmark(a, {0, 1800, 0}) - V(0, 225 * unit, 0);
    const Sweep ridge({12, -3, 91}, {34, 8, 69}, {54, 20, 31}, {48, 46, 20});
    const Sweep groove({17, -7, 73}, {36, -5, 50}, {49, 10, 23}, {45, 32, 11});
    const Sweep band({44, 28, 1}, {51, -1, 10}, {40, -28, 43}, {18, -66, 56});
    auto bell = [](float v) { return std::exp(-v * v); };
    for (int i = 0; i < mask.size(); ++i) {
        if (!mask[i])
            continue;
        V v = (m.points[i] - chin) / unit;
        float x = std::abs(v.x()), y = v.y(), z = v.z();
        // Leave the anterior face, chin pad, nape and shoulder line untouched.
        mask[i] *=
            ease(-62, -29, y) * ease(55, 34, y) * ease(-22, 8, z) * ease(91, 62, z) * ease(71, 52, x);
        if (!mask[i])
            continue;
        V p(x, y, z);
        float edge = border * ease(5, 34, x) * ease(6, 32, z) * ease(22, -14, ridge.distance(p, 16));
        float hollow = recess * ease(4, 32, x) * ease(17, -13, groove.distance(p, 16));
        float tendon = muscle * ease(12, 38, x) * ease(30, -3, y) * ease(17, -13, band.distance(p, 15));
        float back = throat * bell((y + 12) / 26) * ease(15, 54, z);
        float lift = recess * bell((z - 60) / 21) * bell((y + 2) / 20) * ease(44, 13, x);
        // Blend the plane under the ridge into the hollow. Avoid a second
        // narrow ridge from the paired sternocleidomastoid muscles.
        // The lower surface turns inwards along the ascending jaw. Blend
        // the two planes rather than pinching a thin line into the skin.
        float lower = ease(10, -10, y - (36 - .47f * z));
        float dx = (1.65f - 3.1f * lower) * edge - (2.f + 3.4f * lower) * hollow + .75f * tendon -
                   .9f * back * ease(8, 36, x);
        dx *= ease(5, 34, z) * ease(49, 22, y);
        float dy = -1.15f * edge + .75f * hollow + .95f * lift;
        float dz = -2.2f * back - (1.45f + 1.35f * lower) * hollow + .55f * tendon;
        m.points[i] += V(v.x() < 0 ? -dx : dx, dy, dz) * (unit * strength * mask[i]);
    }
    updateSurfaceNormals(m);
}

// Bilateral weights depend on edge length and normal similarity. Keep
// them fixed across the two Taubin passes to avoid sharpening new noise.
void fairVolume(Mesh &m, const Surface &surface, const QList<float> &mask, int passes, float amount) {
    QList<int> active;
    for (int i = 0; i < mask.size(); ++i)
        if (mask[i] > 0)
            active << i;
    QList<V> delta(active.size());
    auto normals = m.normals;
    auto points = m.points;
    auto step = [&](float lambda) {
        for (int k = 0; k < active.size(); ++k) {
            int i = active[k];
            V sum;
            float weight = 0;
            for (int j : surface.links[i]) {
                float d = (points[j] - points[i]).length();
                float angle = (normals[j] - normals[i]).lengthSquared();
                float w = std::exp(-angle * 3.f) / std::max(d, 1.e-6f);
                sum += w * (m.points[j] - m.points[i]);
                weight += w;
            }
            delta[k] = sum * (mask[i] * lambda / std::max(weight, 1.e-8f));
        }
        for (int k = 0; k < active.size(); ++k)
            m.points[active[k]] += delta[k];
    };
    for (int k = 0; k < passes; ++k) {
        step(.48f * amount);
        step(-.5f * amount);
    }
    updateSurfaceNormals(m);
}
// Evaluate the same weighted joints used for display and animation export.
// Flag excessive local compression and normal reversal, not self-intersections.
A neckFlexion(const Scene &study, const QList<float> &mask) {
    const Mesh &m = study.meshes.first();
    const auto rig = skeleton(study);
    const auto weights = bindSkin(rig, m);
    QList<std::array<int, 3>> triangles;
    for (const auto &f : m.faces)
        for (int j = 2; j < f.size(); ++j)
            if (mask[f[0]] || mask[f[j - 1]] || mask[f[j]])
                triangles.append({f[0], f[j - 1], f[j]});
    A report;
    for (auto angle :
         {V(18, 0, 0), V(-18, 0, 0), V(0, 28, 0), V(0, -28, 0), V(0, 0, 16), V(0, 0, -16)}) {
        Motion clip;
        clip.clip = "rest";
        clip.physics = false;
        clip.keys[Neck][0] = angle;
        auto pose = sampleClip(rig, clip).first();
        auto deform = [&](int i) {
            return SkinPoint{m.points[i], weights[i]}.position(pose);
        };
        int faults = 0;
        for (auto [a, b, c] : triangles) {
            V n = V::crossProduct(m.points[b] - m.points[a], m.points[c] - m.points[a]);
            V origin = deform(a);
            V bent = V::crossProduct(deform(b) - origin, deform(c) - origin);
            if (V::dotProduct(n, bent) <= 0 || bent.lengthSquared() < .0625f * n.lengthSquared())
                ++faults;
        }
        report.append(J{{"rotation", arr(angle)}, {"atRisk", faults}});
    }
    return report;
}
} // namespace

QList<JawLayers> jawLayerMap(const Mesh &m, const Anatomy &a) {
    JawGuide guide(a);
    auto mask = bodyMask(m, a.detailLevel, "headNeck");
    QList<JawLayers> map(m.points.size(), JawLayers{});
    for (int i = 0; i < map.size(); ++i) {
        if (!mask[i])
            continue;
        map[i] = guide.sample(m.points[i]);
        for (auto &weight : map[i])
            weight *= mask[i];
    }
    return map;
}

J volumeBody(Scene &s, const J &j, Scene *candidate) {
    const int level = s.anatomy.detailLevel;
    QString region = j.contains("region") ? j["region"].toString() : "neckBase";
    int strength = j.contains("strength") ? j["strength"].toInt(-1) : 45;
    int passes = j.contains("iterations") ? j["iterations"].toInt(-1) : 3;
    bool fuse = j.value("fuse").toBool(region == "neckBase");
    require(strength >= 1 && strength <= 100 && passes >= 1 && passes <= 8,
            "Ajustes de volumen inválidos");
    for (auto key : {"preview", "fuse", "separate", "structure"})
        require(!j.contains(key) || j[key].isBool(), "Se esperaba un booleano");
    const bool planes = region == "headNeck" && fuse;
    for (auto key : {"jawBlend", "jawUnderside", "cheekProjection", "cheekPlane"})
        require(planes || !j.contains(key), "Activa la guía de planos faciales");
    const bool jaw = region == "jaw" && fuse;
    const bool chin = region == "chin" && fuse;
    for (auto key : {"chinProjection", "chinHeight", "chinRoundness", "chinDefinition"})
        require(chin || !j.contains(key), "Activa la guía de mentón para usar estos controles");
    const bool separate = j.value("separate").toBool();
    const bool structure = j.value("structure").toBool();
    require(!structure || (region == "jaw" && !fuse && !separate),
            "Estructura mandibular requiere jaw sin fusión ni separación");
    for (const auto &key : jawControls)
        require(structure || !j.contains(key), "Activa la estructura mandibular");
    if (j.contains("jawShadow"))
        require(structure && j["jawShadow"].toInt(-1) >= 0 && j["jawShadow"].toInt() <= 100,
                "Sombra mandibular inválida");
    require(!separate || (region == "jaw" && !fuse), "La separación requiere mandíbula sin fusión");
    for (auto key : {"border", "recess", "throat", "muscle"})
        require(separate || !j.contains(key), "Activa la separación mandibular");
    require(!fuse || region == "neckBase" || jaw || chin || planes,
            "La guía requiere base del cuello, mandíbula, mentón o cabeza y cuello");
    for (auto key : {"jawEdge", "jawAngle", "chinTaper", "underChin"})
        require(jaw || !j.contains(key), "Activa la guía de mandíbula para usar estos controles");
    auto study = bodyStudy(s);
    const auto &base = study.active();
    auto mask = bodyMask(base, level, (structure || separate) ? "headNeck" : region);
    Surface surface(base);
    Mesh m = base;
    if (structure)
        structureJaw(m, study.anatomy, mask, strength * .01f, j);
    else if (separate)
        separateJaw(m, study.anatomy, mask, strength * .01f, j);
    else if (planes)
        shapeFacialPlanes(m, study.anatomy, mask, strength * .01f, j);
    else if (chin)
        shapeChin(m, study.anatomy, mask, strength * .01f, j);
    else if (jaw)
        shapeJaw(m, study.anatomy, mask, strength * .01f, j);
    else if (fuse)
        blendThroat(m, level, mask, strength * .01f, s.anatomy.params["height"].toDouble() / 180000.);
    Review before(base, surface, mask);
    double target = volume(m);
    fairVolume(m, surface, mask, passes, strength * .01f);
    // On an exceptionally smooth base the guide may introduce more local
    // curvature than the cage can resolve. Dampen only the normal residual,
    // stopping as soon as it fits the original surface's roughness budget.
    if (jaw || separate || chin || planes || structure) {
        for (int pass = 0; pass < 8 * (level + 1); ++pass) {
            QList<float> residual;
            if (Review(m, surface, mask, &residual).rms <= before.rms * 1.04)
                break;
            for (int i = 0; i < mask.size(); ++i)
                if (mask[i])
                    m.points[i] -=
                        m.normals[i] * (.65f * mask[i] * std::clamp(residual[i], -.003f, .003f));
            updateSurfaceNormals(m);
        }
    }
    // Compensate smoothing only, preserving the intentional change from fusion.
    for (int k = 0; k < 3; ++k) {
        QList<float> area;
        double diff = target - volume(m, &area), free = 0;
        if (std::abs(diff) < 1e-10)
            break;
        for (int i = 0; i < mask.size(); ++i)
            free += area[i] * mask[i];
        require(free > 0, "Zona sin superficie");
        for (int i = 0; i < mask.size(); ++i)
            if (mask[i])
                m.points[i] += m.normals[i] * (mask[i] * diff / free);
    }
    Scene next = s;
    applyBodyStroke(next, base, m);
    auto result = bodyStudy(next);
    Review after(result.active(), surface, mask);
    double drift = (after.litres - 1000 * target) * 1000;
    QString reason;
    if (result.active().points == base.points)
        reason = "Sin cambios";
    else if (std::abs(drift) > .05)
        reason = "No se pudo conservar el volumen";
    else if (after.rms > before.rms * 1.05 + 1.e-5)
        reason = "Aumenta la irregularidad local";
    if (region == "neckBase" || region == "neck" || jaw || separate || chin || planes || structure) {
        if (separate || chin || structure) {
            before.data["submentalDepthMm"] = jawSection(base, study.anatomy).depthMm();
            after.data["submentalDepthMm"] = jawSection(result.active(), study.anatomy).depthMm();
        }
        if (planes || structure) {
            for (bool cheeks : {false, true}) {
                QString key = cheeks ? "cheekWidthMm" : "jawWidthMm";
                before.data[key] = faceSection(base, study.anatomy, cheeks).widthMm();
                after.data[key] = faceSection(result.active(), study.anatomy, cheeks).widthMm();
            }
        }
        const auto checkMask =
            (separate || chin || planes || structure) ? mask : bodyMask(base, level, region);
        auto prior = neckFlexion(study, checkMask), proposed = neckFlexion(result, checkMask);
        before.data["neckPoses"] = prior;
        after.data["neckPoses"] = proposed;
        for (int k = 0; k < proposed.size(); ++k)
            if (proposed.at(k).toObject()["atRisk"].toInt() > prior.at(k).toObject()["atRisk"].toInt())
                reason = "Aumentan los pliegues al mover el cuello";
    }
    bool applied = reason.isEmpty() && !j.value("preview").toBool(true);
    if (applied && structure && j.contains("jawShadow") &&
        j["jawShadow"].toInt() != next.celestial.value("jawShadow").toInt())
        execute(next, {{"command", "celestial.set"}, {"values", J{{"jawShadow", j["jawShadow"]}}}});
    if (candidate)
        *candidate = std::move(result);
    if (applied)
        s = std::move(next);
    return {{"level", level},
            {"region", region},
            {"before", before.data},
            {"after", after.data},
            {"fusionMl", (1000 * target - before.litres) * 1000},
            {"driftMl", drift},
            {"accepted", reason.isEmpty()},
            {"reason", reason},
            {"applied", applied}};
}
} // namespace deylam
