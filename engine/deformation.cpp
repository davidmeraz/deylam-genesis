#include "motion.h"
namespace deylam {
QString paletteName(int j) {
    if (j < JointCount)
        return boneNames[j];
    if (j < paletteSize)
        return "Volume." + boneNames[pivot(j)];
    if (j < paletteSize + 2)
        return j == paletteSize ? "Scapula.L" : "Scapula.R";
    return "Twist." + boneNames[pivot(j)];
}
namespace {
QQuaternion twistAbout(QQuaternion q, V axis) {
    QQuaternion t(q.scalar(), axis * V::dotProduct(q.vector(), axis));
    if (t.lengthSquared() < 1.e-9f)
        return {};
    return (t.scalar() < 0 ? -t : t).normalized();
}
// Split a weight only when a channel is available. Preserve four-way webs and seams.
void share(Skin &skin, int source, int target, float fraction) {
    int amount = qRound(skin.weights[source] * std::clamp(fraction, 0.f, 1.f));
    if (!amount)
        return;
    for (int k = 0; k < 4; ++k)
        if (!skin.weights[k]) {
            skin.weights[source] -= amount;
            skin.weights[k] = amount;
            skin.joints[k] = target;
            return;
        }
}
} // namespace
void driveHelpers(const Rig &r, Pose &p) {
    for (int i = paletteSize; i < maxPalette; ++i) {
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
        if (j == Chest || j == ClavicleL || j == ClavicleR) {
            int arm = point.x() > 0 ? ArmL : ArmR;
            float unit = r[Head].y() / 1.574f;
            V d = (point - r[arm]) / unit;
            float dist =
                V((std::abs(d.x()) - .068f) / .063f, (d.y() + .042f) / .085f, (d.z() + .068f) / .06f)
                    .lengthSquared();
            if (d.z() < 0 && std::abs(point.x()) < std::abs(r[arm].x()))
                share(skin, k, paletteSize + (arm == ArmR),
                      .55f * std::exp(-dist) * std::min(1.f, -d.z() / .045f));
            continue;
        }
        for (int i = paletteSize + 2; i < maxPalette; ++i) {
            if (pivot(i) != j)
                continue;
            V axis = r[j + 1] - r[j];
            float t = std::clamp(
                V::dotProduct(point - r[j], axis) / std::max(1.e-9f, axis.lengthSquared()), 0.f, 1.f);
            share(skin, k, i, .88f * (1 - t * t * (3 - 2 * t)));
        }
    }
}
} // namespace deylam
