#include "animation/motion.h"

namespace deylam {
void Pose::updateDual() {
    if (!dualMix)
        return;
    for (int i = 0; i < maxPalette; ++i) {
        auto &dq = dual[i];
        dq.real = QQuaternion::fromRotationMatrix(skin[i].toGenericMatrix<3, 3>()).normalized();
        dq.dual = .5f * QQuaternion(0, skin[i].column(3).toVector3D()) * dq.real;
    }
}

namespace {
struct Rigid {
    QQuaternion rotation;
    V translation;
};
Rigid blendDual(const Pose &p, const Skin &w) {
    // Choose the strongest influence for a stable common hemisphere. A
    // zero-weight first slot is legal (especially at interdigital seams).
    int primary = 0;
    for (int k = 1; k < 4; ++k)
        if (w.weights[k] > w.weights[primary])
            primary = k;
    auto anchor = p.dual[w.joints[primary]].real;
    QQuaternion q(0, 0, 0, 0), d(0, 0, 0, 0);
    for (int k = 0; k < 4; ++k) {
        if (!w.weights[k])
            continue;
        const auto &entry = p.dual[w.joints[k]];
        float weight = w.weights[k] / 255.f;
        if (QQuaternion::dotProduct(anchor, entry.real) < 0)
            weight = -weight;
        q += entry.real * weight;
        d += entry.dual * weight;
    }
    float length = q.length();
    if (length < 1.e-7f)
        return {};
    q /= length;
    // The projection of d parallel to q contributes only to the scalar part.
    return {q, (d * q.conjugated()).vector() * (2 / length)};
}
} // namespace
QMatrix4x4 Pose::transform(const Skin &w) const {
    QMatrix4x4 result;
    result.fill(0);
    for (int k = 0; k < 4; ++k)
        if (w.weights[k])
            result += skin[w.joints[k]] * (w.weights[k] / 255.f);
    if (dualMix) {
        auto rigid = blendDual(*this, w);
        QMatrix4x4 dq;
        dq.translate(rigid.translation);
        dq.rotate(rigid.rotation);
        result = result * (1 - dualMix) + dq * dualMix;
    }
    result.translate(w.shape.toVector3D() * shapeWeights[int(w.shape.w())]);
    return result;
}
V SkinPoint::position(const Pose &pose) const {
    const V corrected = point + skin.shape.toVector3D() * pose.shapeWeights[int(skin.shape.w())];
    V p;
    for (int k = 0; k < 4; ++k) {
        if (skin.weights[k] == 255)
            return pose.skin[skin.joints[k]].map(corrected);
        if (skin.weights[k])
            p += pose.skin[skin.joints[k]].map(corrected) * (skin.weights[k] / 255.f);
    }
    if (!pose.dualMix)
        return p;
    const auto rigid = blendDual(pose, skin);
    return p + pose.dualMix * (rigid.rotation.rotatedVector(corrected) + rigid.translation - p);
}
} // namespace deylam
