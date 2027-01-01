#include "animation/motion.h"
#include "animation/cliptime.h"
#include "animation/running.h"
#include <numbers>

namespace deylam {
namespace {
QQuaternion pitch(float angle) { return QQuaternion::fromAxisAndAngle(1, 0, 0, angle); }
// Apply a bounded fraction of a relative rotation in the local frame.
// A cut in a captured performance should not amplify into a whip.
QQuaternion towards(QQuaternion q, QQuaternion other, float amount, float limit) {
    auto delta = (q.conjugated() * other).normalized();
    if (delta.scalar() < 0)
        delta = -delta;
    V axis;
    float angle;
    delta.getAxisAndAngle(&axis, &angle);
    if (angle < .0001f || amount == 0)
        return q;
    return q * QQuaternion::fromAxisAndAngle(axis, std::clamp(angle * amount, -limit, limit));
}
void driveLeg(Pose &p, int side, float phase, float amount) {
    // Run contacts occupy [0,6] of each 20-frame stride. Start and
    // finish the accent in swing, with a flat tangent before heel strike.
    float f = std::fmod(phase + (side > 0 ? 0 : strideFrames / 2), float(strideFrames));
    if (f <= 6 || f >= 19)
        return;
    auto accent = [](float u) {
        float t = std::clamp(u, 0.f, 1.f);
        return std::pow(std::sin(t * std::numbers::pi_v<float>), 2.f);
    };
    const float recovery = accent((f - 6) / 9);
    const float drive = accent((f - 9) / 10);
    const int hip = side > 0 ? ThighL : ThighR;
    auto &a = p.rotations[hip], &b = p.rotations[hip + 1], &c = p.rotations[hip + 2];
    const auto ankle = a * b * c;
    a = pitch((-9 * drive - 2 * recovery) * amount) * a;
    b *= pitch((10 * recovery + 5 * drive) * amount);
    c = (a * b).conjugated() * ankle;
}
} // namespace
void stylizeMotion(const Rig &r, const Motion &m, QList<Pose> &poses) {
    const int count = poses.size();
    const float amount = m.anime * .01f;
    const float separation = m.silhouette * .01f * amount;
    const float lead = m.anticipation * .01f * amount;
    const float lag = m.overlap * .01f * amount;
    const bool run = m.clip == "run", gait = run || m.clip == "walk";
    // Sample unmodified neighbours to keep scrubbing and looping deterministic.
    using Channels = std::array<QQuaternion, JointCount>;
    QList<Channels> source(count);
    for (int f = 0; f < count; ++f)
        std::copy_n(poses.at(f).rotations.begin(), JointCount, source[f].begin());
    for (int f = 0; f < count; ++f) {
        auto &p = poses[f];
        const auto &next = source[clipIndex(m, f + 1, count)];
        const auto &prev = source[clipIndex(m, f - 1, count)];
        auto &q = p.rotations;
        const auto original = q[Spine] * q[Chest];
        q[Spine] = towards(q[Spine], next[Spine], lead * .45f, 3 * lead);
        q[Chest] = towards(q[Chest], next[Chest], lead * .8f, 4 * lead);
        if (gait) {
            const auto rib = q[Chest].toEulerAngles();
            q[Spine] = pitch((run ? 6 : 2) * separation) * q[Spine];
            q[Chest] = QQuaternion::fromEulerAngles(
                           0, std::clamp(rib.y(), -12.f, 12.f) * .42f * separation, 0) *
                       q[Chest];
        }
        // Lead from the ribs without rotating the sight line by the same amount.
        auto counter = (q[Spine] * q[Chest]).conjugated() * original;
        q[Neck] = QQuaternion::slerp({}, counter, .72f) * q[Neck];
        for (int side : {1, -1}) {
            const int arm = side > 0 ? ArmL : ArmR, elbow = arm + 1, hand = arm + 2;
            q[arm] = towards(q[arm], next[arm], lead * .28f, 3 * lead);
            q[elbow] = towards(q[elbow], prev[elbow], lag * .58f, 5 * lag);
            q[hand] = towards(q[hand], prev[hand], lag * .95f, 7 * lag);
            // Use the measured arm arc rather than the clip clock. Moving
            // an FK key also moves the accent. A static take remains still.
            const auto bind = (r[elbow] - r[arm]).normalized();
            const auto upper = q[arm].rotatedVector(bind);
            const float drive = std::clamp(bind.z() - upper.z(), -.82f, .82f);
            const float opening = gait ? (run ? 4.2f : 2.f) : 0;
            q[arm] =
                QQuaternion::fromEulerAngles(drive * (gait ? 12 : 5) * separation, 0,
                                             side * opening * separation * (1 - .42f * drive * drive)) *
                q[arm];
            if (!run)
                continue;
            const float step = float(f) * runFrames / count;
            // The compressed hip and the ankle reach their useful range
            // earlier than the arms. Keep a soft ceiling on leg exaggeration.
            driveLeg(p, side, step, .5f * std::tanh(2.f * separation));
            // Relax the distal grip on the return without re-keying fingers.
            for (int d = 1; d < 5; ++d)
                for (int k = 1; k < 3; ++k) {
                    int digit = fingerJoint((side > 0 ? 0 : 5) + d, k);
                    q[digit] = QQuaternion::slerp(q[digit], {}, lag * (.09f + .05f * drive));
                }
        }
    }
}
} // namespace deylam
