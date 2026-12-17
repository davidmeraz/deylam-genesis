#include "running.h"
#include <numbers>

namespace deylam {
namespace {
constexpr float pi = std::numbers::pi_v<float>;
// Ankle trajectory in millimetres for an 817 mm leg. Contact, compression,
// toe-off, heel recovery and knee drive. The other leg trails by half a stride.
struct Step {
    float reach, height, pitch, arch, toes;
};
constexpr std::array<Step, strideFrames> steps{
    {{235, 100, -9, 0, -4},    {130, 95, -3, 0, -2},     {25, 94, 0, 0, 0},
     {-80, 94, 0, 0, 0},       {-190, 105, 7, -2, -5},   {-295, 132, 22, -5, -16},
     {-398, 178, 42, -8, -29}, {-495, 282, 56, -5, -19}, {-547, 393, 65, 0, -5},
     {-509, 469, 67, 2, 4},    {-418, 489, 65, 3, 7},    {-300, 465, 60, 3, 6},
     {-164, 403, 52, 2, 4},    {-14, 351, 41, 1, 2},     {140, 317, 27, 0, 0},
     {278, 293, 11, -1, -2},   {365, 267, -3, -2, -4},   {398, 234, -12, -2, -6},
     {384, 192, -15, -1, -7},  {326, 142, -13, 0, -6}}};
QQuaternion pitch(float angle) { return QQuaternion::fromAxisAndAngle(1, 0, 0, angle); }
float scale(const Rig &r) { return (r[ThighL].y() - r[FootL].y()) / 817.f; }

void legKeys(Motion &m, const Rig &r, int f, int side, QQuaternion pelvis, V offset) {
    int leg = side > 0 ? ThighL : ThighR, foot = leg + 2;
    int index = (f + (side > 0 ? 0 : strideFrames / 2)) % strideFrames;
    const auto &step = steps[index];
    float unit = scale(r);
    auto hip = r[Hips] + offset + pelvis.rotatedVector(r[leg] - r[Hips]);
    float swing = std::max(0.f, std::sin((index - 6) * pi / 14));
    V target(side * (54 + 42 * swing) * unit, r[foot].y() + (step.height - 94) * unit,
             step.reach * unit);
    // Solve the hinge in the sagittal plane, preserving the bind pose's
    // lateral displacement and its small initial extension.
    V a = r[leg + 1] - r[leg], b = r[foot] - r[leg + 1];
    auto delta = target - hip;
    const float aa = std::hypot(a.y(), a.z()), bb = std::hypot(b.y(), b.z());
    const float width = a.x() + b.x();
    float cosine = (delta.lengthSquared() - width * width - aa * aa - bb * bb) / (2 * aa * bb);
    float rest = std::atan2(a.z(), -a.y()) - std::atan2(b.z(), -b.y());
    float knee = std::clamp((std::acos(std::clamp(cosine, -1.f, 1.f)) - rest) * 180 / pi, 4.f, 120.f);
    auto shin = pitch(knee);
    auto thigh = QQuaternion::rotationTo(a + shin.rotatedVector(b), delta);
    auto ankle = QQuaternion::fromEulerAngles(step.pitch, 3.f * side, 0);
    m.keys[leg][f] = (pelvis.conjugated() * thigh).toEulerAngles();
    m.keys[leg + 1][f] = V(knee, 0, 0);
    m.keys[foot][f] = ((thigh * shin).conjugated() * ankle).toEulerAngles();
    m.keys[side > 0 ? ForefootL : ForefootR][f] = V(step.arch, 0, 0);
    if (index <= 9 || index == 11 || index == 14 || index == 18) {
        for (int d = 0; d < 5; ++d) {
            int toe = toeJoint(d + (side > 0 ? 0 : 5));
            m.keys[toe][f] = V(step.toes * (1 - .07f * d), 0, 0);
        }
    }
}
} // namespace

V runOffset(const Rig &r, float phase) {
    float stride = phase * (runFrames / strideFrames);
    return scale(r) * V(14 * std::cos(stride - .84f), -59 - 42 * std::cos(2 * (stride - .82f)), 0);
}

void rollToes(Pose &p, const Motion &m) {
    // Share push-off extension along each ray while retaining the tip's
    // world orientation. Explicit phalanx tracks always take precedence.
    for (int d = 0; d < 10; ++d) {
        int base = toeJoint(d);
        if (m.keys.contains(base + 1) || (toeSegments(d) == 3 && m.keys.contains(base + 2)))
            continue;
        float extension = -p.rotations[base].toEulerAngles().x();
        if (extension <= 0)
            continue;
        float share = .32f * extension * std::clamp(extension / 25.f, 0.f, 1.f);
        p.rotations[base] *= pitch(share);
        float distal = toeSegments(d) == 3 ? .25f * share : 0;
        p.rotations[base + 1] = pitch(distal - share);
        if (distal)
            p.rotations[base + 2] = pitch(-distal);
    }
}

void keyRun(Motion &m, const Rig &r) {
    m.interpolation = "flow";
    m.wind = 28;
    m.damping = 68;
    for (int f = 0; f < runFrames; ++f) {
        float phase = 2 * pi * f / runFrames;
        float stride = 2 * pi * f / strideFrames;
        float swing = std::cos(stride + .64f), roll = std::sin(stride - .6f);
        float bounce = std::sin(2 * stride - 1.3f), breath = std::sin(phase);
        V hips(5 + bounce, -7 * swing, -2.5f * roll);
        m.keys[Hips][f] = hips;
        m.keys[Spine][f] = V(6 - .8f * bounce, 6 * swing, 1.7f * roll);
        m.keys[Chest][f] = V(4 + .8f * breath, 10 * swing, 2 * roll);
        m.keys[Neck][f] = V(-7, -4 * swing, -.6f * roll);
        m.keys[Head][f] = V(-6 - breath + 1.3f * std::cos(2 * stride), -4 * swing + 2 * breath, -roll);
        for (int side : {1, -1}) {
            legKeys(m, r, f, side, QQuaternion::fromEulerAngles(hips), runOffset(r, phase));
            int arm = side > 0 ? ArmL : ArmR;
            float drive = side * std::cos(stride + .65f);
            m.keys[side > 0 ? ClavicleL : ClavicleR][f] = V(0, 4 * side * drive, side * (1 - bounce));
            // Bring the diagonal rest arm down first. Conjugate the flexion
            // axis back into its local space so the elbow bends forwards.
            auto down = QQuaternion::fromAxisAndAngle(0, 0, 1, -45.f * side);
            auto upper = QQuaternion::fromEulerAngles(-2 + 37 * drive, -7 * side, 0) * down;
            auto elbow = down.conjugated() * pitch(-80 + 15 * drive) * down;
            // Supinate around the forearm itself to lead with the thumb,
            // keeping the wrist on the swing arc.
            auto axis = (r[arm + 2] - r[arm + 1]).normalized();
            auto twist = QQuaternion::fromAxisAndAngle(axis, -side * 14.f);
            m.keys[arm][f] = upper.toEulerAngles();
            m.keys[arm + 1][f] = (elbow * twist).toEulerAngles();
            auto wrist = QQuaternion::fromAxisAndAngle(axis, -side * (31 - 6 * drive));
            m.keys[arm + 2][f] = (wrist * QQuaternion::fromEulerAngles(
                                              3 * drive, -5 * side, 4 * side * std::sin(stride + .2f)))
                                     .toEulerAngles();
        }
    }
}
} // namespace deylam
