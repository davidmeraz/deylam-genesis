#include "animation/cliptime.h"
#include "animation/motion.h"
#include <cmath>
#include <numbers>
namespace deylam {
namespace {
struct Spring {
    V angle, velocity;
};
// Integrate the same four semi-implicit steps per frame at every playback
// speed. The input is interpolated so the derivative is continuous at keys.
void integrate(Spring &s, const V &from, const V &to, float omega, float damping) {
    constexpr float dt = 1.f / (motionFps * 4);
    for (int k = 1; k <= 4; ++k) {
        V target = from + (to - from) * (.25f * k);
        s.velocity += ((target - s.angle) * omega * omega - (2 * omega * damping) * s.velocity) * dt;
        s.angle += s.velocity * dt;
    }
}
// The one-period state update is affine: S1 = A S0 + B. Solve
// (I-A) S0 = B once, even for short clips with slow springs.
QList<V> periodic(const QList<V> &targets, float omega, float damping) {
    Spring columns{V(1, 0, 0), V(0, 1, 0)}, response;
    const int n = targets.size();
    for (int i = 0; i < n; ++i) {
        integrate(columns, {}, {}, omega, damping);
        integrate(response, targets[i], targets[(i + 1) % n], omega, damping);
    }
    float a = 1 - columns.angle.x(), b = -columns.angle.y(), c = -columns.velocity.x(),
          d = 1 - columns.velocity.y();
    float det = a * d - b * c;
    Spring s{(d * response.angle - b * response.velocity) / det,
             (a * response.velocity - c * response.angle) / det};
    QList<V> out;
    for (int i = 0; i < n; ++i) {
        out << s.angle;
        integrate(s, targets[i], targets[(i + 1) % n], omega, damping);
    }
    return out;
}
float axisDistance(V p, V a, V b) {
    const V ab = b - a;
    float t = std::clamp(V::dotProduct(p - a, ab) / std::max(1.e-8f, ab.lengthSquared()), 0.f, 1.f);
    return (p - a - ab * t).length();
}
// Conservative proxy, not a cloth solver. Test nape and front hem probes
// against the animated skeleton and only attenuate the added swing.
float allowedSwing(const Rig &r, const Pose &p, int bone, V swing) {
    const int driver = pivot(bone);
    const auto origin = r[driver];
    const float scale = r[Hips].y() / .93f;
    auto world = [&](int j) { return p.skin[j].map(r[j]); };
    auto clearance = [&](float factor) {
        QQuaternion delta = QQuaternion::fromEulerAngles(swing * factor);
        auto at = [&](V v) { return p.skin[driver].map(origin + delta.rotatedVector(v * scale)); };
        if (driver == HairTip)
            return axisDistance(at({0, -.165f, -.073f}), world(Neck), world(Chest)) - .073f * scale;
        float gap = 1.e5f;
        for (int thigh : {ThighL, ThighR}) {
            auto end = at({thigh == ThighL ? .048f : -.048f, -.30f, .13f});
            gap = std::min(gap, axisDistance(end, world(thigh), world(thigh + 1)) - .085f * scale);
        }
        return gap;
    };
    const float initial = std::min(0.f, clearance(0));
    if (clearance(1) < initial) {
        float lo = 0, hi = 1;
        for (int i = 0; i < 9; ++i) {
            float mid = (lo + hi) / 2;
            if (clearance(mid) >= initial)
                lo = mid;
            else
                hi = mid;
        }
        return lo;
    }
    return 1;
}
void follow(const Rig &r, const Motion &m, QList<Pose> &poses, int bone, int strength) {
    if (!strength)
        return;
    const int driver = pivot(bone);
    const bool hair = driver == HairTip;
    int parent = parentJoint[driver], n = poses.size();
    // Sample the motion of each attachment in head space. Turning the head
    // accelerates the temples in opposite directions even without any wind.
    V anchor = r[driver];
    QList<V> targets;
    const float size = std::max(.1f, r[Hips].y() / .93f);
    for (int i = 0; i < n; ++i) {
        const auto &p = poses.at(i);
        const auto &a = poses.at(clipIndex(m, i - 1, n)), &b = poses.at(clipIndex(m, i + 1, n));
        auto pivot = [&](const Pose &x) { return x.skin[parent].map(anchor); };
        auto rotation = [&](const Pose &x) {
            return QQuaternion::fromRotationMatrix(x.skin[parent].normalMatrix()).normalized();
        };
        // Acceleration of the actual attachment. Constant forward travel
        // cancels in this second difference, including at the loop boundary.
        V accel = rotation(p).conjugated().rotatedVector(pivot(a) + pivot(b) - 2 * pivot(p)) *
                  (motionFps * motionFps / size);
        if (openTake(m) && (i == 0 || i == n - 1))
            accel = {};
        auto angular = (rotation(a).conjugated() * rotation(b)).toEulerAngles() * .5f;
        V response =
            V(accel.z() + accel.y() * (hair ? .28f : -.15f), 0, -accel.x()) * (hair ? 1.3f : .85f) -
            (hair ? 2.2f : 1.6f) * angular;
        float phase = 2 * std::numbers::pi_v<float> * i / n;
        // Short loops force a faster gust. Limit its velocity so it cannot
        // drive a low-damping spring through resonance every few frames.
        const float wind = m.wind * std::min(1.f, float(n) / motionFps);
        response += V(.24f * std::sin(phase * 2), .12f * std::cos(phase * 3),
                      std::sin(phase) + .32f * std::cos(phase * 3)) *
                    wind * (hair ? .11f : .07f);
        response[0] += p.travel * motionFps * (hair ? 1.25f : -.5f);
        for (int k = 0; k < 3; ++k)
            response[k] = 24 * std::tanh(response[k] / 24);
        targets << response;
    }
    float omega = (hair ? 13.f : 9.f) + m.stiffness * (hair ? .17f : .13f);
    const float damping = .32f + .008f * m.damping;
    QList<V> result;
    if (openTake(m)) {
        Spring initial{targets.first(), {}};
        result << initial.angle;
        for (int i = 1; i < n; ++i) {
            integrate(initial, targets[i - 1], targets[i], omega, damping);
            result << initial.angle;
        }
    } else
        result = periodic(targets, omega, damping);
    QList<float> allowed;
    for (int i = 0; i < n; ++i) {
        auto &swing = result[i];
        swing *= .01f * strength;
        for (int k = 0; k < 3; ++k) {
            const float limit = k == 1 ? 8 : hair ? 15 : 18;
            swing[k] = limit * std::tanh(swing[k] / limit);
        }
        allowed << allowedSwing(r, poses[i], bone, swing);
    }
    // Anticipate restrictions and ease out of them. The envelope never
    // exceeds the safe fraction at the frame being evaluated.
    for (int i = 0; i < n; ++i) {
        float fraction = allowed[i];
        for (int k : {-3, -2, -1, 1, 2, 3}) {
            float t = .25f * std::abs(k);
            fraction = std::min(fraction, allowed[clipIndex(m, i + k, n)] + t * t * (3 - 2 * t));
        }
        poses[i].rotations[bone] *= QQuaternion::fromEulerAngles(result[i] * fraction);
    }
}
// Simulate link directions in HairSwing space. Filter from root to tip so
// changes in direction reach the ends later, even on short looping clips.
void springHair(const Rig &r, const Motion &m, QList<Pose> &poses) {
    if (!m.hairSwing || poses.empty())
        return;
    const int n = poses.size();
    const float scale = std::max(.1f, r[Hips].y() / .93f);
    QList<QQuaternion> toLocal;
    toLocal.reserve(n);
    for (const auto &pose : std::as_const(poses))
        toLocal << QQuaternion::fromRotationMatrix(pose.skin[HairTip].normalMatrix())
                       .normalized()
                       .conjugated();
    for (int c = 0; c < r.hairChains.size(); ++c) {
        const auto &path = r.hairChains.at(c);
        float length = 0;
        for (int k = 0; k < hairLinks; ++k)
            length += (path[k + 1] - path[k]).length();
        const float flex = std::clamp(length / (.20f * scale), .20f, 1.f);
        QList<V> force, origins(n, path[0]), lag(n);
        QList<QQuaternion> parent(n);
        for (int i = 0; i < n; ++i) {
            const auto &p = poses.at(i);
            auto at = [&](int frame) {
                return poses.at(clipIndex(m, frame, n)).skin[HairTip].map(path[0]);
            };
            V accel;
            if (!openTake(m) || (i > 0 && i + 1 < n))
                accel = (at(i - 1) + at(i + 1) - 2 * at(i)) * (motionFps * motionFps / scale);
            const float phase = 2 * std::numbers::pi_v<float> * i / n;
            const float gust = std::sin(phase) + .28f * std::sin(phase * 3 + .65f * c);
            V world =
                V(.10f * m.wind * gust, -3.f, -.035f * m.wind - 1.8f * p.travel * motionFps) - accel;
            force << toLocal.at(i).rotatedVector(world);
        }
        for (int k = 0; k < hairLinks; ++k) {
            const V segment = path[k + 1] - path[k];
            const float len = segment.length();
            if (len < 1.e-6f)
                continue;
            QList<V> targets;
            for (int i = 0; i < n; ++i) {
                const V f = force.at(i);
                const float gain = (.018f + .005f * k) * flex * (1.4f - .01f * m.stiffness);
                V bend = f * (gain / (1 + gain * f.length()));
                targets << (k ? .52f * bend + .65f * lag.at(i) : bend);
            }
            const float omega = (20.f + .22f * m.stiffness) * (1.55f - .55f * flex) * (1.f - .09f * k);
            const float damping = .4f + .007f * m.damping;
            if (openTake(m)) {
                Spring state{targets.first(), {}};
                for (int i = 0; i < n; ++i) {
                    if (i)
                        integrate(state, targets[i - 1], targets[i], omega, damping);
                    lag[i] = state.angle;
                }
            } else
                lag = periodic(targets, omega, damping);
            for (int i = 0; i < n; ++i) {
                auto &pose = poses[i];
                const auto &head = pose.skin[HairTip];
                V bend = lag.at(i);
                bend *= .01f * m.hairSwing * std::min(1.f, .48f / std::max(.001f, bend.length()));
                V direction = (segment / len + bend).normalized();
                const V start = head.map(origins.at(i));
                V end = start + head.mapVector(direction) * len;
                auto joint = [&](int j) { return pose.skin[j].map(r[j]); };
                // Project against posed capsules, preserving the bind length.
                // Respect the artist's original clearance on close-cut styles.
                auto capsule = [&](int a, int b, float radius) {
                    const V from = joint(a), axis = joint(b) - from;
                    const float t = std::clamp(V::dotProduct(end - from, axis) /
                                                   std::max(1.e-8f, axis.lengthSquared()),
                                               0.f, 1.f);
                    const V radial = end - from - t * axis;
                    float gap = std::min(radius * scale, axisDistance(path[k + 1], r[a], r[b])) -
                                radial.length();
                    if (gap > 0)
                        end = start +
                              len * (end - start + radial.normalized() * gap * (.01f * m.hairSwing))
                                        .normalized();
                };
                capsule(Head, HairTip, .108f);
                capsule(Neck, Head, .066f);
                capsule(Chest, Neck, .091f);
                capsule(ClavicleL, ArmL, .063f);
                capsule(ClavicleR, ArmR, .063f);
                const V local = toLocal.at(i).rotatedVector(end - start);
                const auto turn = QQuaternion::rotationTo(segment, local);
                pose.rotations[bodyPalette + c * hairLinks + k] = parent.at(i).conjugated() * turn;
                parent[i] = turn;
                origins[i] += turn.rotatedVector(segment);
            }
        }
    }
}
} // namespace
void secondaryMotion(const Rig &r, const Motion &m, QList<Pose> &poses) {
    if (!r.hairChains.empty())
        springHair(r, m, poses);
    else
        follow(r, m, poses, HairTip, m.hairSwing);
    follow(r, m, poses, CoatTip, m.clothSwing);
    if (m.hairSwing || m.clothSwing)
        for (auto &p : poses)
            bakePose(p, r, m);
}
} // namespace deylam
