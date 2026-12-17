#include "cliptime.h"
#include "motion.h"
#include <cmath>

namespace deylam {
namespace {
QQuaternion world(const Pose &p, int j) {
    return QQuaternion::fromRotationMatrix(p.skin[j].normalMatrix()).normalized();
}
// Symmetric least-squares quadratic filter. Preserve the apex and velocity
// of a ballistic arc while suppressing isolated changes of support vertex.
QList<V> filter(const Motion &m, const QList<V> &input) {
    int n = input.size();
    QList<V> out(n);
    for (int i = 0; i < n; ++i) {
        auto at = [&](int d) { return input[clipIndex(m, i + d, n)]; };
        out[i] = (17 * at(0) + 12 * (at(-1) + at(1)) - 3 * (at(-2) + at(2))) / 35;
    }
    return out;
}
} // namespace

void stabilizeBody(const Rig &r, const Motion &m, QList<Pose> &poses) {
    const int n = poses.size();
    const float scale = std::max(.1f, r[Hips].y());
    QList<V> trajectory, feet;
    QList<QQuaternion> gaze;
    for (const auto &p : std::as_const(poses)) {
        trajectory << p.offset;
        gaze << world(p, Head);
        V support;
        if (m.weightShift && p.clearance >= 0) {
            const auto sole = soleContacts(r, p);
            const float load = std::clamp(.5f + (sole[1].y() - sole[0].y()) / (.14f * scale), 0.f, 1.f);
            const float left = p.skin[FootL].map(r[FootL]).x();
            const float right = p.skin[FootR].map(r[FootR]).x();
            const float error = std::lerp(right, left, load) - centerOfMass(r, p).x();
            const float stance = std::clamp(1.f - p.clearance / (.025f * scale), 0.f, 1.f);
            support.setX(std::clamp(error, -.045f * scale, .045f * scale) * stance);
        }
        feet << support;
    }
    const auto smooth = filter(m, filter(m, trajectory));
    for (int i = 0; i < n; ++i) {
        auto &p = poses[i];
        auto at = [&](int d) { return clipIndex(m, i + d, n); };
        // Lead the support change by half a frame. Spread the transfer
        // over the surrounding contacts to avoid a sideways snap in flight.
        float transfer = 0;
        for (int k = -2; k <= 3; ++k)
            transfer += feet[at(k)].x() * std::array{1, 5, 10, 10, 5, 1}[k + 2];
        transfer *= m.weightShift * (.0055f / 32);
        V delta = smooth[i] - trajectory[i];
        if (delta.length() > .014f * scale)
            delta = delta.normalized() * (.014f * scale);
        delta = delta * (.01f * m.inertia) + V(transfer, 0, 0);
        std::array<IKKey, 4> goals;
        for (int e = 0; e < 4; ++e) {
            const int end = effectors[e];
            const bool manual = m.ik.contains(end) && controlAt(m, end, i).weight > 0;
            if ((m.inertia || transfer != 0) && (manual || (e >= 2 && p.clearance == 0)))
                goals[e] = matchIK(r, p, end);
            else
                goals[e].weight = 0;
        }
        p.offset += delta;
        // The shoulders lag the pelvis slightly, with a small counter-roll.
        auto chest = p.rotations[Chest];
        auto lag = trajectory[at(-1)].x() - trajectory[i].x();
        float roll = std::clamp((transfer - .006f * m.inertia * lag) * 90 / scale, -2.5f, 2.5f);
        p.rotations[Chest] = chest * QQuaternion::fromAxisAndAngle(0, 0, 1, roll);
        if (m.gazeStability) {
            // Smooth in world space. Keep intentional slow turns and distribute
            // compensation over the neck and skull rather than freezing a joint.
            auto target = gaze[i];
            for (int k = 1; k <= 4; ++k) {
                auto pair = QQuaternion::slerp(gaze[at(-k)], gaze[at(k)], .5f);
                target = QQuaternion::slerp(target, pair, 2.f / (2 * k + 1));
            }
            const auto under = p.rotations[Hips] * p.rotations[Spine] * p.rotations[Chest];
            auto current = under * p.rotations[Neck] * p.rotations[Head];
            target = QQuaternion::slerp(current, target, m.gazeStability * .01f);
            auto correction = current.conjugated() * target;
            const auto half = QQuaternion::slerp({}, correction, .45f);
            p.rotations[Neck] *= p.rotations[Head] * half * p.rotations[Head].conjugated();
            p.rotations[Head] *= half.conjugated() * correction;
        }
        bakePose(p, r, m);
        bool solved = false;
        for (int e = 0; e < 4; ++e)
            if (goals[e].weight > 0) {
                solveIK(p, r, effectors[e], goals[e]);
                solved = true;
            }
        if (solved)
            bakePose(p, r, m);
        if (p.clearance >= 0 && (!delta.isNull() || solved)) {
            auto sole = soleContacts(r, p);
            const auto height = std::min(sole[0].y(), sole[1].y());
            if (p.clearance > 0)
                p.clearance = std::max(std::min(p.clearance, .001f), height);
            p.offset += V(0, p.clearance - height, 0);
            bakePose(p, r, m);
        }
    }
}
} // namespace deylam
