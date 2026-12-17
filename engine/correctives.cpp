#include "motion.h"
#include <QtMath>

namespace deylam {
namespace {
float smooth(float x) {
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3 - 2 * x);
}
float bell(float x) { return std::exp(-x * x); }
// Local shapes in millimetres on a 1.8 m figure. The long axis spreads the
// crease across adjacent rings. The transverse taper counters the bulge of
// dual skinning. Falloffs stop at the next joint and at the sagittal plane.
struct Profile {
    float reach, spread, slip;
    V depth, width;
};
constexpr Profile shoulder{92, 7, .12f, {0, -2, 8}, {-2, 2, -2}};
constexpr Profile elbow{140, 11, .20f, {0, -3, 1}, {-3, -2, -3}};
constexpr Profile kneeBend{159, 13, .30f, {-1, -4, -2}, {-3, 2, -3}};
constexpr Profile hipFlexion{184, 13, -.10f, {0, -4, -7.5f}, {-1.75f, 2.5f, 2.5f}};

V shape(const Profile &profile, V d, V axis, V face) {
    V across = V::crossProduct(axis, face).normalized();
    float t = V::dotProduct(d, axis) / profile.reach;
    float z = V::dotProduct(d, face);
    float y = V::dotProduct(d, across);
    float slide = t * (profile.spread - profile.slip * std::clamp(z, -65.f, 65.f));
    V coeff(1, std::clamp(z / 50, -1.f, 1.f), t);
    float depth = V::dotProduct(coeff, profile.depth);
    float width = y * .02f * V::dotProduct(V(1, t, coeff.y()), profile.width);
    return bell(t) * (axis * slide + face * depth + across * width);
}
QVector4D correction(const Rig &r, V p) {
    const float mm = r[Head].y() / 1574;
    const int side = p.x() < 0;
    const int arm = side ? ArmR : ArmL, knee = side ? KneeR : KneeL;
    const V axis = r[arm + 1] - r[arm];
    const V along = axis.normalized();
    const float armScale = std::min(1.f, axis.length() / (286 * mm));
    auto bounded = [&](V delta, int id, float mask) {
        if (delta.lengthSquared() > 14 * 14)
            delta = 14 * delta.normalized();
        return QVector4D(delta * mm * mask, float(id));
    };
    if (r.correctives[2]) {
        V d = (p - r[knee]) / mm;
        if (std::abs(d.y()) < 230 && std::abs(d.x()) < 90 && std::abs(d.z()) < 155) {
            float mask = smooth((90 - std::abs(d.x())) / 25) * smooth((155 - std::abs(d.z())) / 30) *
                         smooth((230 - std::abs(d.y())) / 90) * smooth(std::abs(p.x()) / (mm * 32));
            return bounded(shape(kneeBend, d, {0, 1, 0}, {0, 0, 1}), 4 + side, mask);
        }
    }
    if (r.correctives[3]) {
        const int hip = knee - 1;
        const V d = (p - r[hip]) / mm;
        // Keep the groin on the pelvis. Fade out before the knee profile,
        // including on characters with shorter thigh proportions.
        const float reach = std::min(194.f, (r[hip].y() - r[knee].y()) / mm - 230);
        if (std::abs(d.y()) < reach && std::abs(d.x()) < 130 && std::abs(d.z()) < 180) {
            float mask = smooth((130 - std::abs(d.x())) / 45) * smooth((180 - std::abs(d.z())) / 55) *
                         smooth((reach - std::abs(d.y())) / 80) * smooth(std::abs(p.x()) / (mm * 53));
            return bounded(shape(hipFlexion, d, {0, 1, 0}, {0, 0, 1}), 6 + side, mask);
        }
    }
    if (r.correctives[1]) {
        V d = (p - r[arm + 1]) / mm;
        if (d.length() < 156 * armScale)
            return bounded(shape(elbow, d, along, {0, 0, -1}), 2 + side,
                           smooth((156 * armScale - d.length()) / 65));
    }
    if (r.correctives[0]) {
        V d = (p - r[arm]) / mm;
        if (d.length() < 130 * armScale) {
            V crown((side ? -1 : 1) * -along.y(), std::abs(along.x()), 0);
            return bounded(shape(shoulder, d, along, crown), side,
                           smooth((130 * armScale - d.length()) / 60) *
                               smooth(std::abs(p.x()) / (mm * 50)));
        }
    }
    return {};
}
} // namespace

void bindCorrectives(const Rig &r, const Mesh &m, QList<Skin> &skin) {
    if (r.correctives == CorrectiveAmounts{})
        return;
    const auto mat = m.transform.matrix();
    bool changed = false;
    for (int i = 0; i < skin.size(); ++i) {
        auto delta = correction(r, mat.map(m.points[i]));
        skin[i].shape = delta;
        changed |= !delta.toVector3D().isNull();
    }
    if (!changed)
        return;
    // Area-weighted normal delta relative to the same triangulation. Keep
    // any custom normal already painted on the base mesh.
    QList<V> original(skin.size()), moved(skin.size());
    const auto &bound = std::as_const(skin);
    for (const auto &face : m.faces) {
        for (int i = 2; i < face.size(); ++i) {
            int a = face[0], b = face[i - 1], c = face[i];
            V u = bound[a].shape.toVector3D(), v = bound[b].shape.toVector3D(),
              w = bound[c].shape.toVector3D();
            if (u.isNull() && v.isNull() && w.isNull())
                continue;
            V x = mat.mapVector(m.points[b] - m.points[a]), y = mat.mapVector(m.points[c] - m.points[a]);
            V n = V::crossProduct(x, y), bent = V::crossProduct(x + v - u, y + w - u);
            for (int j : {a, b, c}) {
                original[j] += n;
                moved[j] += bent;
            }
        }
    }
    for (int i = 0; i < skin.size(); ++i)
        if (!bound[i].shape.toVector3D().isNull())
            skin[i].normalDelta = moved[i].normalized() - original[i].normalized();
}
void driveCorrectives(const Rig &r, Pose &p) {
    for (int side : {0, 1}) {
        int arm = side ? ArmR : ArmL, knee = side ? KneeR : KneeL;
        V axis = (r[arm + 1] - r[arm]).normalized();
        float down = axis.y() - p.rotations[arm].rotatedVector(axis).y();
        p.shapeWeights[side] = smooth(down / .30f) * r.correctives[0] * .01f;
        // A high knee folds the front and stretches the back. Measure signed
        // sagittal flexion relative to the bind leg, excluding axial twist.
        if (r.correctives[3]) {
            const V leg = (r[knee] - r[knee - 1]).normalized();
            const V to = p.rotations[knee - 1].rotatedVector(leg);
            const float angle = qRadiansToDegrees(std::atan2(leg.z() * to.y() - leg.y() * to.z(),
                                                             leg.y() * to.y() + leg.z() * to.z()));
            p.shapeWeights[6 + side] = smooth((angle - 8) / 42) * r.correctives[3] * .01f;
        }
        for (int j : {arm + 1, knee}) {
            const int region = j == knee ? 2 : 1;
            V dir = (r[j + 1] - r[j]).normalized();
            float angle = qRadiansToDegrees(
                std::acos(std::clamp(V::dotProduct(dir, p.rotations[j].rotatedVector(dir)), -1.f, 1.f)));
            p.shapeWeights[region * 2 + side] =
                smooth((angle - 8) / (region == 2 ? 100.f : 86.f)) * r.correctives[region] * .01f;
        }
    }
}
} // namespace deylam
