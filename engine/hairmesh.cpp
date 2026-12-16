#include "strands.h"
#include "cranium.h"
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
QList<V> guidePoints(const Anatomy &a, int index) {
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
QList<V> guideCurve(const Anatomy &a, int index) {
    auto p = guidePoints(a, index);
    QList<V> centers;
    for (int i = 0; i + 1 < p.size(); i++) {
        require((p[i + 1] - p[i]).length() > headUnit(a) * .2f, "Separa los puntos de la guía");
        for (int j = 0; j < 5; j++)
            centers << sample(p, i, j * .2f);
    }
    centers << p.last();
    return centers;
}
V guidePosition(const Anatomy &a, int index, int knot, V worldPoint) {
    auto &hair = a.hair;
    const auto &points = hair.locks.at(index).points;
    float t = float(knot) / (points.size() - 1);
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
    auto centers = guideCurve(a, index);
    // Transport the broad axis along the curve before applying the requested twist.
    V axis = g.axis, last;
    V scalpCenter = world(a, {0, 128, -5});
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
            m.points << centers[i] + width * (x * across + z * depth);
        }
        if (i)
            bridge(m, start - sides, sides);
    }
    int end = m.points.size();
    m.points << centers.first() << centers.last();
    pole(m, 0, sides, end, false);
    pole(m, end - sides, sides, end + 1, true);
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
            m.points << world(a, {96 * std::sin(az) * std::sin(phi), 128 + 112 * std::cos(phi),
                                  -5 + 115 * std::cos(az) * std::sin(phi)});
        }
        if (j > 1)
            bridge(m, (j - 2) * sides, sides);
    }
    m.points << world(a, {0, 240, -5}) << world(a, {0, 110, 0});
    pole(m, 0, sides, rings * sides, false);
    pole(m, (rings - 1) * sides, sides, rings * sides + 1, true);
    // Ring longitude increases clockwise as seen from below.
    for (auto &f : m.faces)
        std::reverse(f.begin(), f.end());
    return m;
}
} // namespace deylam
