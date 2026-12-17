#include "motion.h"
#include "running.h"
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
// Match the shorter support bands in bindSkin. Feed skin towards the
// outside of each hinge and release the inner fold along the shaft.
constexpr Profile elbowFold{143, 19, .965f, {3, -4, 4.75f}, {-6.25f, -6.5f, -7.5f}};
constexpr Profile kneeFold{126, 12.5f, .61f, {.25f, -4.5f, -1}, {-4, -.75f, -12}};
constexpr Profile hipFold{218, 10, -.28f, {.25f, -1.5f, -5.25f}, {-.5f, 5, 4.5f}};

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
            return bounded(shape(r.preserveVolume ? kneeFold : kneeBend, d, {0, 1, 0}, {0, 0, 1}),
                           4 + side, mask);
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
            return bounded(shape(r.preserveVolume ? hipFold : hipFlexion, d, {0, 1, 0}, {0, 0, 1}),
                           6 + side, mask);
        }
    }
    if (r.correctives[1]) {
        V d = (p - r[arm + 1]) / mm;
        if (d.length() < 156 * armScale)
            return bounded(shape(r.preserveVolume ? elbowFold : elbow, d, along, {0, 0, -1}), 2 + side,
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
// Bake a small pre-skin correction per foot at bind time. Use a rolled
// extension pose so all three phalanges contribute, independently of the
// current clip, speed or frame. The live driver needs just two scalars.
constexpr int toeRegion = 4;
constexpr float toeExtension = 28.f, extensionFalloff = .07f;
constexpr float meanExtension = toeExtension * (1 - 2 * extensionFalloff);
void fitToeShape(const Rig &r, const Mesh &mesh, QList<Skin> &skin) {
    Motion reference;
    Pose push;
    for (int side : {0, 1}) {
        push.rotations[side ? ForefootR : ForefootL] = QQuaternion::fromAxisAndAngle(1, 0, 0, -8);
        for (int d = 0; d < 5; ++d)
            push.rotations[toeJoint(5 * side + d)] =
                QQuaternion::fromAxisAndAngle(1, 0, 0, -toeExtension * (1 - extensionFalloff * d));
    }
    rollToes(push, reference);
    bakePose(push, r, reference);
    struct Node {
        int source;
        V rest, bent, delta, step;
        QMatrix4x4 linear;
        int count;
    };
    struct Patch {
        std::array<int, 3> ids;
        float area;
    };
    const auto mat = mesh.transform.matrix();
    QList<int> ids(mesh.points.size(), -1);
    QList<Node> nodes;
    QList<Patch> patches;
    for (int i = 0; i < mesh.points.size(); ++i) {
        const V rest = mat.map(mesh.points[i]);
        const float h = r[rest.x() < 0 ? FootR : FootL].y();
        if (rest.y() > h || rest.z() < .5f * h)
            continue;
        ids[i] = nodes.size();
        nodes.append({i, rest, {}, {}, {}, push.transform(skin[i]), 0});
    }
    for (const auto &f : mesh.faces) {
        if (f.size() < 3 || ids[f[0]] < 0)
            continue;
        for (int k = 2; k < f.size(); ++k) {
            int a = ids[f[0]], b = ids[f[k - 1]], c = ids[f[k]];
            if (b < 0 || c < 0)
                continue;
            float area =
                V::crossProduct(nodes[b].rest - nodes[a].rest, nodes[c].rest - nodes[a].rest).length();
            if (area > 1.e-10f)
                patches.append({{a, b, c}, area});
        }
    }
    // Project triangle areas into a soft tolerance band. Pull the gradients
    // through each vertex's actual blend matrix to solve in bind space.
    const float limit = .0008f * r[Head].y() / 1.574f;
    for (int pass = 0; pass < 6; ++pass) {
        for (auto &v : nodes) {
            v.bent = v.linear.map(v.rest + v.delta);
            v.step = {};
            v.count = 0;
        }
        for (const auto &patch : std::as_const(patches)) {
            const auto [a, b, c] = patch.ids;
            const V x = nodes[a].bent, y = nodes[b].bent, z = nodes[c].bent;
            V n = V::crossProduct(y - x, z - x);
            float area = n.length();
            float error = std::clamp(area, .84f * patch.area, 1.16f * patch.area) - area;
            if (!error || area <= 1.e-10f)
                continue;
            n /= area;
            const V opposite[] = {y - z, z - x, x - y};
            V gradient[3];
            float norm = 0;
            for (int j = 0; j < 3; ++j) {
                auto &v = nodes[patch.ids[j]];
                gradient[j] = v.linear.transposed().mapVector(V::crossProduct(opposite[j], n));
                norm += gradient[j].lengthSquared();
            }
            if (norm < 1.e-12f)
                continue;
            for (int j = 0; j < 3; ++j) {
                auto &v = nodes[patch.ids[j]];
                v.step += gradient[j] * (error / norm);
                ++v.count;
            }
        }
        for (auto &v : nodes) {
            if (!v.count)
                continue;
            v.delta += v.step * (.8f / v.count);
            if (v.delta.lengthSquared() > limit * limit)
                v.delta = v.delta.normalized() * limit;
        }
    }
    for (const auto &v : std::as_const(nodes))
        if (!v.delta.isNull())
            skin[v.source].shape = QVector4D(v.delta, 2 * toeRegion + (v.rest.x() < 0));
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
    if (r.correctives[toeRegion] && m.name == "Body") {
        fitToeShape(r, m, skin);
        changed = true;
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
        if (r.correctives[toeRegion]) {
            // Measure combined extension across the toe chain relative to
            // the forefoot. Lifting the entire leg must not trigger this.
            float extension = 0;
            for (int d = side * 5; d < side * 5 + 5; ++d) {
                QQuaternion rotation;
                for (int k = 0; k < toeSegments(d); ++k)
                    rotation *= p.rotations[toeJoint(d, k)];
                V tip = rotation.rotatedVector(V(0, 0, 1));
                extension += std::max(0.f, qRadiansToDegrees(std::atan2(tip.y(), tip.z())));
            }
            const float mean = extension / 5;
            p.shapeWeights[2 * toeRegion + side] =
                smooth((mean - 4) / (meanExtension - 4)) * r.correctives[toeRegion] * .01f;
        }
        // A high knee folds the front and stretches the back. Measure signed
        // sagittal flexion relative to the bind leg, excluding axial twist.
        if (r.correctives[3]) {
            const V leg = (r[knee] - r[knee - 1]).normalized();
            const V to = p.rotations[knee - 1].rotatedVector(leg);
            const float angle = qRadiansToDegrees(
                std::atan2(leg.z() * to.y() - leg.y() * to.z(), leg.y() * to.y() + leg.z() * to.z()));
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
