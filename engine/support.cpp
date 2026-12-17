#include "running.h"
namespace deylam {
V centerOfMass(const Rig &r, const Pose &p) {
    auto at = [&](int j) { return p.skin[j].map(r[j]); };
    // Stylized segment masses, normalized to one across both sides.
    V com = .26f * at(Hips) + .23f * at(Chest) + .09f * at(Head);
    for (int side : {0, 1}) {
        int arm = side ? ArmR : ArmL, leg = side ? ThighR : ThighL;
        com += .02f * at(arm) + .02f * at(arm + 1) + .01f * at(arm + 2) + .05f * at(leg) +
               .08f * at(leg + 1) + .03f * at(leg + 2);
    }
    return com;
}
V SkinPoint::position(const Pose &pose) const {
    V p;
    for (int k = 0; k < 4; ++k)
        if (skin.weights[k])
            p += pose.skin[skin.joints[k]].map(point) * (skin.weights[k] / 255.f);
    return p;
}
std::array<V, 2> soleContacts(const Rig &r, const Pose &p) {
    std::array<V, 2> result;
    for (auto &point : result)
        point.setY(1.e5f);
    for (const auto &sample : r.soles) {
        V pos = sample.position(p);
        auto &lowest = result[sample.point.x() < 0];
        if (pos.y() < lowest.y())
            lowest = pos;
    }
    for (int side : {0, 1}) {
        if (result[side].y() >= 1.e5f) {
            int foot = side ? FootR : FootL;
            V sole = r[foot];
            sole.setY(0);
            result[side] = p.skin[foot].map(sole);
        }
    }
    return result;
}
void supportPose(const Rig &r, const Motion &m, int frame, Pose &p, const std::function<void()> &bake) {
    // Each half-stride has a stance interval followed by flight. Preserve
    // the authored leg sweep and integrate gravity only during flight.
    float gap = 0, stance = 1;
    if (m.clip == "run") {
        float phase = std::fmod(float(frame) * runFrames / duration(m), float(strideFrames / 2));
        float flight = std::max(0.f, phase - 6.f);
        float dt = std::min(1.f / 20, float(duration(m)) / (runFrames * motionFps));
        gap = 4.905f * flight * (4 - flight) * dt * dt;
        stance = std::clamp(std::min(phase, 6.f - phase), 0.f, 1.f);
    }
    if (m.rig.balance && stance > 0) {
        auto contact = soleContacts(r, p);
        float support = std::clamp(.5f + (contact[1].y() - contact[0].y()) / .14f, 0.f, 1.f);
        auto left = matchIK(r, p, FootL), right = matchIK(r, p, FootR);
        float center = std::lerp(right.target.x(), left.target.x(), support);
        float error = std::clamp(center - centerOfMass(r, p).x(), -.035f, .035f);
        p.offset += V(error * stance * m.rig.balance * .01f, 0, 0);
        bake();
        // Compensate at the ankles so the pelvis does not drag the feet.
        solveIK(p, r, FootL, left);
        solveIK(p, r, FootR, right);
        bake();
    }
    if (m.rig.ground) {
        p.clearance = gap;
        auto contact = soleContacts(r, p);
        float lift = gap - std::min(contact[0].y(), contact[1].y());
        p.offset += V(0, lift, 0);
        bake();
    }
}
// At take-off the trailing toes and the incoming heel can both retract.
// Snapping the lower one back down to the minimum gap pulls the entire body
// down for one frame. Fly the centre of mass between actual support poses.
void arcRunFlight(const Rig &r, QList<Pose> &poses) {
    const int count = poses.size();
    // Frame zero is always a contact. The last flight lands at frame zero.
    for (int start = 0; start < count;) {
        int end = start + 1;
        while (end < count && poses[end].clearance > 0)
            ++end;
        if (end > start + 1) {
            float from = centerOfMass(r, poses[start]).y();
            float to = centerOfMass(r, poses[end % count]).y();
            for (int i = start + 1; i < end; ++i) {
                auto &pose = poses[i];
                float t = float(i - start) / (end - start);
                float target = std::lerp(from, to, t) + pose.clearance;
                float lift = target - centerOfMass(r, pose).y();
                if (lift <= 0)
                    continue; // Preserve minimum clearance for low or edited feet.
                pose.offset += V(0, lift, 0);
                pose.clearance += lift;
                QMatrix4x4 shift;
                shift.translate(0, lift, 0);
                for (auto &matrix : pose.skin)
                    matrix = shift * matrix;
            }
        }
        start = end;
    }
}
} // namespace deylam
