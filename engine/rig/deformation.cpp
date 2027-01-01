#include "animation/motion.h"
namespace deylam {
QString paletteName(int j) {
    if (j < JointCount)
        return boneNames[j];
    if (j < paletteSize)
        return "Volume." + boneNames[pivot(j)];
    if (j < paletteSize + 2)
        return j == paletteSize ? "Scapula.L" : "Scapula.R";
    if (j >= bodyPalette) {
        return QString("Hair.%1.%2")
            .arg((j - bodyPalette) / hairLinks + 1)
            .arg((j - bodyPalette) % hairLinks + 1);
    }
    if (j >= muscleStart) {
        static const QStringList names{"Biceps.L",    "Biceps.R",   "Quadriceps.L", "Quadriceps.R",
                                       "Patella.L",   "Patella.R",  "Palm.L",       "Palm.R",
                                       "Olecranon.L", "Olecranon.R"};
        return names.at(j - muscleStart);
    }
    return "Twist." + boneNames[pivot(j)];
}
namespace {
QQuaternion twistAbout(QQuaternion q, V axis) {
    QQuaternion t(q.scalar(), axis * V::dotProduct(q.vector(), axis));
    if (t.lengthSquared() < 1.e-9f)
        return {};
    return (t.scalar() < 0 ? -t : t).normalized();
}
// Fade optional helpers before a neighbouring hinge needs all four slots.
// Otherwise one extra nonzero byte can abruptly remove a whole muscle or twist.
float fade(float a, float b, float x) {
    float t = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return t * t * (3 - 2 * t);
}
// A vertex shared by the chest and clavicle can reach the same scapula
// through both drivers. Keep its contributions together in a single slot
// so Vulkan, the CPU and glTF agree on all four influences.
void share(Skin &skin, int source, int target, float fraction) {
    int amount = qRound(skin.weights[source] * std::clamp(fraction, 0.f, 1.f));
    if (!amount || skin.joints[source] == target)
        return;
    for (int k = 0; k < 4; ++k)
        if (skin.weights[k] && skin.joints[k] == target) {
            skin.weights[source] -= amount;
            skin.weights[k] += amount;
            return;
        }
    for (int k = 0; k < 4; ++k)
        if (!skin.weights[k]) {
            skin.weights[source] -= amount;
            skin.weights[k] = amount;
            skin.joints[k] = target;
            return;
        }
}
} // namespace
namespace {
// Use the change in segment direction rather than Euler magnitude: pronation
// by itself must not inflate the biceps.
float flexion(const Rig &r, const Pose &p, int joint) {
    if (p.rotations[joint].isIdentity())
        return 0;
    V axis = (r[joint + 1] - r[joint]).normalized();
    return std::clamp((axis - p.rotations[joint].rotatedVector(axis)).lengthSquared() * .35f, 0.f, 1.f);
}
void driveMuscles(const Rig &r, Pose &p) {
    for (int k = 0; k < int(muscleDrivers.size()); ++k) {
        int j = muscleDrivers[k];
        auto q = p.rotations[j];
        V delta;
        if (k < 4) {
            delta = V(0, 0, k < 2 ? 12 : 9) * flexion(r, p, j + 1);
        } else if (j != HandL && j != HandR) {
            // The bony cap follows the bisector. Only swing, not axial twist,
            // projects the patella forward or the olecranon backward.
            bool elbow = j == ElbowL || j == ElbowR;
            q = QQuaternion::slerp({}, q, .5f);
            delta = (elbow ? V(0, 0, -13) : V(0, 4, 14)) * flexion(r, p, j);
        } else {
            int first = j == HandL ? 0 : 5;
            V palm = r[fingerJoint(first + 2)] - r[j];
            V across = r[fingerJoint(first + 4)] - r[fingerJoint(first + 1)];
            V normal = V::crossProduct(palm, across).normalized();
            V thumb = r[fingerJoint(first)] - r[j];
            if (V::dotProduct(normal, thumb) < 0)
                normal = -normal;
            float curl = 0;
            for (int i = 1; i <= 4; ++i)
                curl += flexion(r, p, fingerJoint(first + i, 1));
            delta = normal * (curl * 2.2f);
        }
        p.rotations[muscleStart + k] = q;
        p.muscleOffsets[k] = q.rotatedVector(delta) * (r.muscle * r[Head].y() / 1574.f);
    }
}
void muscleWeight(const Rig &r, V point, Skin &s, int slot) {
    int j = s.joints[slot];
    if (j >= muscleStart)
        return;
    const int driver = pivot(j);
    if (r.preserveVolume &&
        (driver == KneeL || driver == KneeR || driver == ElbowL || driver == ElbowR)) {
        // Split only the central ring, leaving limb shafts and rolls intact.
        if (j != supportIndex(driver))
            return;
        j = driver;
    }
    for (int k = 0; k < int(muscleDrivers.size()); ++k) {
        if (j != muscleDrivers[k])
            continue;
        V d = point - r[j];
        float unit = r[Head].y() / 1574.f;
        float weight;
        if (k < 4) {
            V axis = r[j + 1] - r[j];
            float t = V::dotProduct(axis, d) / std::max(1.e-9f, axis.lengthSquared());
            float z = (d - t * axis).z() / unit;
            float u = (t - .51f) / .235f;
            weight = .7f * std::exp(-u * u) * std::clamp((z + 10) / 45, 0.f, 1.f);
            if (r.preserveVolume && k < 2)
                weight *= fade(.4f, .58f, t);
        } else if (j != HandL && j != HandR) {
            bool elbow = j == ElbowL || j == ElbowR;
            V a = (d / unit - V(0, 0, elbow ? -31 : 48)) / (elbow ? 26 : 34);
            weight = .91f * std::exp(-a.lengthSquared());
        } else {
            int little = fingerJoint(j == HandL ? 4 : 9);
            V a = (d - .7f * (r[little] - r[j])) / (unit * 34);
            weight = .78f * std::exp(-a.lengthSquared());
        }
        share(s, slot, muscleStart + k, weight);
        break;
    }
}
} // namespace

void driveHelpers(const Rig &r, Pose &p) {
    if (r.muscle)
        driveMuscles(r, p);
    for (int i = paletteSize; r.twist && i < muscleStart; ++i) {
        int j = pivot(i);
        auto q = p.rotations[j];
        if (j == ClavicleL || j == ClavicleR) {
            int arm = j == ClavicleL ? ArmL : ArmR;
            V axis = (r[arm + 1] - r[arm]).normalized();
            V reach = p.rotations[arm].rotatedVector(axis);
            // The shoulder blade follows a fraction of elevation and protraction,
            // independent of humeral roll. Do not move the IK chain.
            auto swing = QQuaternion::rotationTo(axis, reach);
            p.rotations[i] = q * QQuaternion::slerp({}, swing, .21f);
        } else {
            auto roll = twistAbout(q, (r[j + 1] - r[j]).normalized());
            p.rotations[i] = q * QQuaternion::slerp({}, roll.conjugated(), .72f);
        }
    }
}
void bindHelpers(const Rig &r, V point, Skin &skin) {
    for (int k = 0; k < 4; ++k) {
        if (!skin.weights[k])
            continue;
        int j = skin.joints[k];
        if (r.muscle)
            muscleWeight(r, point, skin, k);
        if (!r.twist)
            continue;
        if (j == Chest || j == ClavicleL || j == ClavicleR) {
            int arm = point.x() > 0 ? ArmL : ArmR;
            float unit = r[Head].y() / 1.574f;
            V d = (point - r[arm]) / unit;
            float dist =
                V((std::abs(d.x()) - .068f) / .063f, (d.y() + .042f) / .085f, (d.z() + .068f) / .06f)
                    .lengthSquared();
            float inside = (std::abs(r[arm].x()) - std::abs(point.x())) / unit;
            float mask = r.preserveVolume ? fade(.085f, .125f, inside) : float(inside > 0);
            if (d.z() < 0 && mask > 0)
                share(skin, k, paletteSize + (arm == ArmR),
                      .55f * std::exp(-dist) * std::min(1.f, -d.z() / .045f) * mask);
            continue;
        }
        for (int i = paletteSize + 2; i < muscleStart; ++i) {
            if (pivot(i) != j)
                continue;
            V axis = r[j + 1] - r[j];
            float t = std::clamp(
                V::dotProduct(point - r[j], axis) / std::max(1.e-9f, axis.lengthSquared()), 0.f, 1.f);
            float weight = .88f * (1 - t * t * (3 - 2 * t));
            if (r.preserveVolume && (j == ArmL || j == ArmR))
                weight *= fade(.4f, .58f, t);
            share(skin, k, i, weight);
        }
    }
}
} // namespace deylam
