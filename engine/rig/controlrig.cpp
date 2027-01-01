#include "animation/cliptime.h"
#include "animation/motion.h"
#include <algorithm>

namespace deylam {
bool isEffector(int joint) { return std::ranges::find(effectors, joint) != effectors.end(); }
namespace {
V position(const Rig &rig, const Pose &pose, int joint) { return pose.skin[joint].map(rig[joint]); }
// Project the guide onto the bend plane. Prefer the current bend when a user
// drags the pole onto the chain axis. Straight limbs have a deterministic rest side.
V bend(V axis, V guide, V current, bool arm) {
    for (auto v : {guide, current, V(0, 0, arm ? -1 : 1), V(0, 1, 0), V(1, 0, 0)}) {
        v -= axis * V::dotProduct(v, axis);
        if (v.lengthSquared() > 1e-9f)
            return v.normalized();
    }
    return {};
}
QQuaternion world(const Pose &pose, int joint) {
    return QQuaternion::fromRotationMatrix(pose.skin[joint].normalMatrix()).normalized();
}
} // namespace
IKKey matchIK(const Rig &r, const Pose &p, int end) {
    require(isEffector(end), "Se requiere una mano o un pie");
    V a = position(r, p, end - 2), b = position(r, p, end - 1), c = position(r, p, end);
    auto axis = (c - a).normalized();
    auto direction = bend(axis, b - a, {}, end == HandL || end == HandR);
    return {c, b + direction * (.52f * (b - a).length()), 1};
}
IKKey controlAt(const Motion &m, int end, int frame) {
    auto track = m.ik.constFind(end);
    require(track != m.ik.cend() && !track->empty(), "Falta la pista IK");
    const auto &keys = track.value();
    if (openTake(m))
        frame = std::clamp(frame, keys.firstKey(), keys.lastKey());
    auto next = keys.upperBound(frame);
    auto prev = next == keys.cbegin() ? std::prev(keys.cend()) : std::prev(next);
    if (next == keys.cend())
        next = keys.cbegin();
    if (next == prev || prev.key() == frame)
        return *prev;
    const int n = duration(m);
    float t = float((frame - prev.key() + n) % n) / ((next.key() - prev.key() + n) % n);
    if (m.interpolation != "linear")
        t *= t * (3 - 2 * t);
    // Keys with zero weight release the limb. Their stored positions must
    // not pull the active target away as the weight fades.
    float u = !prev->weight ? 1.f : !next->weight ? 0.f : t;
    return {prev->target + (next->target - prev->target) * u, prev->pole + (next->pole - prev->pole) * u,
            std::lerp(prev->weight, next->weight, t)};
}
void solveIK(Pose &p, const Rig &r, int end, const IKKey &key) {
    require(isEffector(end), "Se requiere una mano o un pie");
    if (!key.weight)
        return;
    const int root = end - 2, mid = end - 1;
    V a = position(r, p, root), b = position(r, p, mid), c = position(r, p, end);
    const float upper = (r[mid] - r[root]).length(), lower = (r[end] - r[mid]).length();
    if (std::min(upper, lower) < 1e-6f)
        return;
    V delta = key.target - a;
    V axis = delta.lengthSquared() > 1e-10f ? delta.normalized() : (c - a).normalized();
    if (axis.isNull())
        axis = (b - a).normalized();
    const float distance =
        std::clamp(delta.length(), std::max(1e-5f, std::abs(upper - lower)), upper + lower);
    float along = (upper * upper - lower * lower + distance * distance) / (2 * distance);
    const float height = std::sqrt(std::max(0.f, upper * upper - along * along));
    V plane = bend(axis, key.pole - a, b - a, end == HandL || end == HandR);
    V elbow = axis * along + plane * height;
    // Swing from the authored FK pose without discarding its axial twist.
    // Re-express the world rotations in parent space for ordinary GLB tracks.
    auto swing = QQuaternion::rotationTo(b - a, elbow);
    auto upperGoal = swing * world(p, root);
    auto lowerGoal = QQuaternion::rotationTo(swing.rotatedVector(c - b), axis * distance - elbow) *
                     swing * world(p, mid);
    auto parent = world(p, parentJoint[root]);
    auto blend = [&](int j, QQuaternion goal) {
        p.rotations[j] = QQuaternion::slerp(p.rotations[j], goal.normalized(), key.weight).normalized();
    };
    blend(root, parent.conjugated() * upperGoal);
    blend(mid, upperGoal.conjugated() * lowerGoal);
    // Keep the FK wrist/ankle orientation even at partial influence.
    auto actual = parent * p.rotations[root] * p.rotations[mid];
    p.rotations[end] = (actual.conjugated() * world(p, end)).normalized();
}
} // namespace deylam
