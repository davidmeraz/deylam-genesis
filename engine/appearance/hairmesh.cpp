#include "wardrobe/atelier.h"
#include "wardrobe/hood.h"
#include "appearance/strands.h"
#include "references/cranium.h"
#include <QQuaternion>
#include <numbers>
namespace deylam {
float headUnit(const Anatomy &a) {
    return a.params["height"].toDouble() * .01 / a.params["heads"].toDouble() / 225;
}
namespace {
constexpr float pi = std::numbers::pi_v<float>;
V world(const Anatomy &a, V point, float along = 0) {
    return V(0, a.params["height"].toDouble() * .01, 0) +
           (Cranium(a.identity).scalp(point, along) - V(0, 225, 0)) * headUnit(a);
}
// Centripetal Catmull-Rom keeps unevenly spaced knots from overshooting sharp turns.
V sample(const QList<V> &p, int i, float u) {
    V b = p[i], c = p[i + 1], a = i ? p[i - 1] : 2 * b - c, d = i + 2 < p.size() ? p[i + 2] : 2 * c - b;
    float l = std::sqrt((b - a).length()), m = std::sqrt((c - b).length()),
          r = std::sqrt((d - c).length());
    V t0 = m * ((b - a) / l - (c - a) / (l + m) + (c - b) / m);
    V t1 = m * ((c - b) / m - (d - b) / (m + r) + (d - c) / r);
    return b + (c - b) * u * u * (3 - 2 * u) + u * (1 - u) * ((1 - u) * t0 - u * t1);
}
void bridge(Mesh &m, int first, int n) {
    for (int i = 0; i < n; i++) {
        int a = first + i, b = first + (i + 1) % n;
        m.faces.append({a, b, b + n, a + n});
    }
}
void pole(Mesh &m, int first, int n, int point, bool end) {
    for (int i = 0; i < n; i++) {
        int a = first + i, b = first + (i + 1) % n;
        m.faces.append(end ? Face{a, b, point} : Face{b, a, point});
    }
}
} // namespace
static float waveOffset(const Hair &hair, int index, float t) {
    const auto &g = hair.locks.at(index);
    return (g.mirrored ? -.19f : .19f) * hair.wave * t * t *
           std::sin(t * 9 + g.points.first().z() * .04f);
}
// Work in the same ellipsoid as Hair.Cap. Below the widest ring, contract
// horizontally so the nape keeps its length. The weights depend only on
// direction and (below the ring) height, both invariant along a ray.
namespace {
constexpr float capX = 96, capY = 112, capZ = 115;
const V capCenter(0, 128, -5);
struct ZoneVolume {
    const Hair &h;
    const float unit;
    const Cranium skull;
    const V origin;
    explicit ZoneVolume(const Anatomy &a)
        : h(a.hair), unit(headUnit(a)), skull(a.identity), origin(world(a, {})) {}
    V operator()(V point, float along, bool inverse = false) const {
        if (along == 0 || (h.crownVolume == 100 && h.backVolume == 100 && h.napeVolume == 100 &&
                           h.sideVolume == 100 && h.frontVolume == 100))
            return point;
        const V local = skull.scalp((point - origin) / unit, 0, true);
        const float drop = std::max(0.f, capCenter.y() - local.y());
        const V center = capCenter - V(0, drop, 0);
        const V offset = local - center;
        const V ray(offset.x() / capX, offset.y() / capY, offset.z() / capZ);
        const float radius = ray.length();
        const float floor = std::sqrt(std::max(.38f, 1 - drop * drop / (capY * capY)));
        if (radius <= floor)
            return point;

        const V dir = ray / radius;
        const float crown = Cranium::smooth((dir.y() - .43f) / .51f);
        const float rear = Cranium::smooth((-dir.z() - .04f) / .62f);
        const float sides = Cranium::smooth((std::abs(dir.x()) - .50f) / .40f);
        const float nape = Cranium::smooth((drop - 5) / 67);
        const float back = std::lerp(float(h.backVolume - 100), float(h.napeVolume - 100), nape);
        const float front = Cranium::smooth((dir.z() - .35f) / .52f);
        const float lower = std::clamp(std::lerp(sides * (h.sideVolume - 100), back, rear) +
                                           front * (h.frontVolume - 100),
                                       -25.f, 25.f);
        const float delta =
            .01f * Cranium::smooth(along / .34f) * std::lerp(lower, float(h.crownVolume - 100), crown);
        if (!delta)
            return point;
        // Ease to zero at the scalp. Slope stays positive even at 75%, so a
        // guide can still be dragged or combed back into its original space.
        auto warp = [&](float r) {
            float x = std::min(1.f, (r - floor) / (.8f * floor));
            return r + delta * (r - floor * (1 - x) * (1 - x));
        };
        float target = warp(radius);
        if (inverse) {
            float low = floor, high = radius / .75f;
            for (int i = 0; i < 24; ++i) {
                float mid = (low + high) * .5f;
                if (warp(mid) < radius)
                    low = mid;
                else
                    high = mid;
            }
            target = (low + high) * .5f;
        }
        return origin + skull.scalp(center + offset * (target / radius)) * unit;
    }
};
} // namespace
static QList<V> basePoints(const Anatomy &a, int index) {
    const auto &hair = a.hair;
    const Guide &g = hair.locks[index];
    QList<V> line;
    for (int i = 0; i < g.points.size(); i++) {
        float t = float(i) / (g.points.size() - 1);
        V p = g.points[i];
        p.setY(p.y() + (hair.length - 100) * .01f * qMin(0.f, p.y() - 160) * t);
        p.setX(p.x() + waveOffset(hair, index, t));
        line << world(a, p, t);
    }
    return line;
}
static QList<V> baseCurve(const Anatomy &a, int index) {
    auto p = basePoints(a, index);
    QList<V> centers;
    for (int i = 0; i + 1 < p.size(); i++) {
        require((p[i + 1] - p[i]).length() > headUnit(a) * .2f, "Separa los puntos de la guía");
        for (int j = 0; j < 5; j++)
            centers << sample(p, i, j * .2f);
    }
    centers << p.last();
    return centers;
}
static QList<V> applyZones(const Anatomy &a, QList<V> path) {
    const ZoneVolume zonePoint(a);
    for (int i = 1; i < path.size(); ++i)
        path[i] = zonePoint(path.at(i), float(i) / (path.size() - 1));
    return path;
}
QList<V> guidePoints(const Anatomy &a, int index) { return applyZones(a, basePoints(a, index)); }
QList<V> guideCurve(const Anatomy &a, int index) { return applyZones(a, baseCurve(a, index)); }
V guidePosition(const Anatomy &a, int index, int knot, V worldPoint) {
    auto &hair = a.hair;
    const auto &points = hair.locks.at(index).points;
    float t = float(knot) / (points.size() - 1);
    worldPoint = ZoneVolume(a)(worldPoint, t, true);
    V p = Cranium(a.identity).scalp((worldPoint - world(a, {})) / headUnit(a), t, true);
    if (p.y() < 160)
        p.setY(160 + (p.y() - 160) / (1 + (hair.length - 100) * .01f * t));
    p.setX(p.x() - waveOffset(hair, index, t));
    return p;
}
Mesh lockMesh(const Anatomy &a, int index) {
    const auto &hair = a.hair;
    const auto &g = hair.locks[index];
    Mesh m;
    m.name = QString("Hair.%1").arg(index + 1, 3, 10, QChar('0'));
    m.parent = "Cabello";
    m.color = hair.color.lighter(g.shade);
    const ZoneVolume zonePoint(a);
    auto centers = baseCurve(a, index);
    // Transport the broad axis along the curve before applying the requested twist.
    V axis = g.axis, last;
    V scalpCenter = world(a, capCenter);
    float roll = 0;
    constexpr int sides = lockSides;
    for (int i = 0; i + 1 < centers.size(); i++) {
        float u = float(i) / (centers.size() - 1);
        V t = (centers[i + 1] - centers[std::max(0, i - 1)]).normalized();
        require(!t.isNull(), "La guía se repliega sobre sí misma");
        if (i)
            axis = QQuaternion::rotationTo(last, t).rotatedVector(axis);
        axis -= t * V::dotProduct(axis, t);
        axis = axis.lengthSquared() < 1e-6f ? V::normal(t, V(0, 0, 1)) : axis.normalized();
        if (axis.isNull())
            axis = V(1, 0, 0);
        last = t;
        if (g.follow) {
            // Align the wide section to the scalp tangent plane. A lens has no
            // preferred edge, so unwrap modulo 180° to avoid flips at the part.
            V radial = (centers[i] - scalpCenter).normalized();
            V across = V::crossProduct(t, radial);
            if (across.lengthSquared() > .01f) {
                float target = std::atan2(V::dotProduct(across, V::crossProduct(t, axis)),
                                          V::dotProduct(across, axis)) *
                               180.f / pi;
                float step = std::remainder(target - roll, 180.f);
                roll += i ? std::clamp(step, -12.f, 12.f) : step;
            }
        }
        V x = QQuaternion::fromAxisAndAngle(t, g.twist * u + roll * g.follow * .01f).rotatedVector(axis);
        V z = V::crossProduct(t, x);
        float taper = std::pow(1 - u * u, .74f) * (.57f + .61f * std::sin(pi * std::pow(u, .78f)));
        if (g.taper)
            taper *= std::pow(1 - u * u, g.taper * .01f);
        float width = .005f * g.width * hair.volume * headUnit(a) * taper;
        int start = m.points.size();
        for (int j = 0; j < sides; j++) {
            float angle = 2 * pi * j / sides;
            float across = std::cos(angle), depth = std::sin(angle);
            // A slightly peaked, lens-shaped section gives each lock a fine ridge.
            depth *= .48f - .18f * std::abs(across);
            depth *= g.thickness * .01f;
            m.points << zonePoint(centers[i] + width * (x * across + z * depth), u);
        }
        if (i)
            bridge(m, start - sides, sides);
    }
    int end = m.points.size();
    m.points << centers.first() << zonePoint(centers.last(), 1);
    pole(m, 0, sides, end, false);
    pole(m, end - sides, sides, end + 1, true);
    if (hoodUp(a.outfit))
        tuckUnderHood(a, m.points);
    return m;
}
Mesh hairCap(const Anatomy &a) {
    Mesh m;
    m.name = "Hair.Cap";
    m.parent = "Cabello";
    m.color = a.hair.color.darker(133);
    constexpr int sides = 64, rings = 20;
    for (int j = 1; j <= rings; j++) {
        for (int i = 0; i < sides; i++) {
            float az = 2 * pi * i / sides;
            float cut = 1.78f - .55f * std::cos(az) + .06f * std::sin(az * 7);
            float phi = cut * j / rings;
            m.points << world(a, capCenter + V(capX * std::sin(az) * std::sin(phi), capY * std::cos(phi),
                                               capZ * std::cos(az) * std::sin(phi)));
        }
        if (j > 1)
            bridge(m, (j - 2) * sides, sides);
    }
    m.points << world(a, {0, 240, -5}) << world(a, {0, 110, 0});
    if (hoodUp(a.outfit))
        tuckUnderHood(a, m.points);
    pole(m, 0, sides, rings * sides, false);
    pole(m, (rings - 1) * sides, sides, rings * sides + 1, true);
    // Ring longitude increases clockwise as seen from below.
    for (auto &f : m.faces)
        std::reverse(f.begin(), f.end());
    return m;
}
} // namespace deylam
