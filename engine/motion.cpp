#include "cliptime.h"
#include "cloth.h"
#include "motion.h"
#include "running.h"
#include "curves.h"
#include "capture.h"
#include "blend.h"
#include "locomotion.h"
#include "strain.h"
#include "quality.h"
#include "footprobe.h"
#include "anatomy.h"
#include "osteology.h"
#include <numbers>
namespace deylam {
int duration(const Motion &m) {
    if (m.frames && !m.clip.isEmpty())
        return m.frames;
    if (m.clip == "run")
        return runFrames;
    if (m.clip == "walk")
        return 36;
    if (m.clip == "wave")
        return 72;
    if (m.clip == "idle")
        return 90;
    return m.clip == "rest" ? 60 : 0;
}
namespace {
int boneIndex(const J &j) {
    int bone = boneNames.indexOf(j["bone"].toString());
    require(bone >= 0, "Articulación desconocida");
    return bone;
}
int frameIndex(const Motion &m, QJsonValue value) {
    int frame = value.toInt(-1);
    require(frame >= 0 && frame < duration(m), "Fotograma fuera del clip");
    return frame;
}
void settings(Motion &m, J values) {
    for (auto it = values.constBegin(); it != values.constEnd(); ++it) {
        auto key = it.key();
        auto option = std::ranges::find(motionAmounts, key, &MotionAmount::name);
        if (option != motionAmounts.end()) {
            const int value = it.value().toInt(-1);
            require(value >= 0 && value <= 100, key + " fuera de 0–100");
            m.*(option->field) = value;
        } else if (key == "inPlace") {
            require(m.clip == "capture" && it.value().isBool(), "inPlace requiere una toma BVH y un booleano");
            m.capture.inPlace = it.value().toBool();
        } else if (key == "interpolation") {
            const auto mode = it.value().toString();
            require(mode == "smooth" || mode == "flow" || mode == "linear", "Interpolación desconocida");
            m.interpolation = mode;
        } else if (key == "frames") {
            const int count = it.value().toInt(-1);
            require(count >= 12 && count <= 600, "La duración admite de 12 a 600 fotogramas");
            for (const auto &track : std::as_const(m.keys))
                require(track.isEmpty() || track.lastKey() < count,
                        "Hay claves después del nuevo final del clip");
            for (const auto &track : std::as_const(m.ik))
                require(track.isEmpty() || track.lastKey() < count,
                        "Hay claves IK después del nuevo final");
            if (m.layer.source && m.layer.end >= count) {
                require(m.layer.mode == "mix", "Acorta primero la transición de mezcla");
                m.layer.start = 0;
                m.layer.end = count - 1;
            }
            m.frames = count;
            m.frame = std::min(m.frame, count - 1);
        } else if (auto shape = std::ranges::find(correctiveRegions, key);
                   shape != correctiveRegions.end()) {
            const int amount = it.value().toInt(-1);
            require(amount >= 0 && amount <= 100, "Corrector fuera de 0–100");
            m.correctives[shape - correctiveRegions.begin()] = amount;
        } else if (key == "dualQuaternion") {
            const int amount = it.value().toInt(-1);
            require(amount >= 0 && amount <= 100, "Mezcla dual fuera de 0–100");
            m.dualQuaternion = amount;
        } else if (key == "footLock" || key == "rootMotion") {
            require(it.value().isBool(), key + " requiere un booleano");
            const bool on = it.value().toBool();
            if (on) {
                require(isGait(m), "Usa una caminata o carrera para los apoyos");
                m.rig.ground = true;
            }
            (key == "footLock" ? m.footLock : m.rootMotion) = on;
        } else if (key == "preserveVolume") {
            require(it.value().isBool(), "preserveVolume requiere un booleano");
            m.preserveVolume = it.value().toBool();
        } else if (key == "secondaryDynamics") {
            require(it.value().isBool(), "secondaryDynamics requiere un booleano");
            m.secondaryDynamics = it.value().toBool();
        } else if (key == "physics") {
            require(it.value().isBool(), "physics requiere un booleano");
            m.physics = it.value().toBool();
        } else {
            int n = it.value().toInt(-1);
            require((key == "wind" || key == "damping") && n >= 0 && n <= 100,
                    "Ajuste inválido: " + key);
            (key == "wind" ? m.wind : m.damping) = n;
        }
    }
}
// A fitted knee can sit well behind the leg axis. Feeding this offset into
// the stride solver adds flexion before the skin bends. Generate the keys on
// the proportional stance, keeping manual pivots, and fit only for playback.
Rig strideReference(Scene reference) {
    const auto pivots = reference.motion.rig.pivots;
    reference.motion = {};
    reference.motion.preserveVolume = true;
    reference.motion.rig.pivots = pivots;
    return skeleton(reference);
}
void insertKey(Motion &m, const J &key, bool replace) {
    int frame = frameIndex(m, key["frame"]), bone = boneIndex(key);
    V rotation = vec(key["rotation"]);
    for (int i = 0; i < 3; i++)
        require(std::abs(rotation[i]) <= 120, "Giro fuera de ±120 grados");
    require(replace || !m.keys[bone].contains(frame), "Clave repetida");
    m.keys[bone][frame] = rotation;
}
void insertIK(Motion &m, const J &key, bool replace) {
    const int end = boneIndex(key), frame = frameIndex(m, key["frame"]);
    require(isEffector(end), "Usa Hand.L, Hand.R, Foot.L o Foot.R");
    float w = key.value("weight").toDouble(-1);
    require(w >= 0 && w <= 1, "Influencia IK fuera de 0–1");
    IKKey goal{vec(key["target"]), vec(key["pole"]), w};
    auto &track = m.ik[end];
    require(replace || !track.contains(frame), "Clave IK repetida");
    // Optional boundary keys ease the first edit back to FK on either side.
    if (replace && key.contains("radius")) {
        int radius = key["radius"].toInt(-1), n = duration(m);
        require(radius >= 0 && radius <= n / 2, "Radio de influencia inválido");
        if (radius && track.empty()) {
            auto off = goal;
            off.weight = 0;
            track[clipIndex(m, frame - radius, n)] = off;
            track[clipIndex(m, frame + radius, n)] = off;
        }
    }
    track[frame] = goal;
}
// Split elevation above horizontal between the clavicle and humerus.
// Measure the rotated bone axis so axial twist never drives shoulder lift.
// User keys on the clavicle remain an independent local rotation.
void liftShoulders(Pose &pose, const Rig &rig, bool preserveVolume) {
    for (int side : {-1, 1}) {
        int arm = side > 0 ? ArmL : ArmR, clavicle = side > 0 ? ClavicleL : ClavicleR;
        const auto axis = (rig[arm + 1] - rig[arm]).normalized();
        float up = pose.rotations[arm].rotatedVector(axis).y();
        float elevation = std::asin(std::clamp(up, -1.f, 1.f)) * 180 / std::numbers::pi_v<float>;
        float lift = std::clamp((elevation - 4) * .4f, 0.f, 24.f);
        if (preserveVolume) {
            // Depress the collar as the arm leaves its diagonal rest axis.
            // Use the vertical projection, which stays smooth at the bottom
            // of the swing. Counter-rotate the arm to retain its direction.
            float drop = std::clamp((axis.y() - up) / std::max(.1f, 1 + axis.y()), 0.f, 1.f);
            lift -= 6.f * drop * drop * (3 - 2 * drop);
            // The collar starts to rise before the arm is level. Reach the full
            // share just above the horizontal, from any diagonal rest axis.
            const float rest = std::asin(std::clamp(axis.y(), -1.f, 1.f)) * 180 / std::numbers::pi_v<float>;
            const float rise = std::clamp((elevation - rest) / std::max(20.f, 8 - rest), 0.f, 1.f);
            lift = std::min(24.f, lift + 7.f * rise * rise * (3 - 2 * rise));
        }
        if (lift == 0)
            continue;
        auto swing = QQuaternion::fromAxisAndAngle(0, 0, 1, side * lift);
        pose.rotations[clavicle] *= swing;
        pose.rotations[arm] = swing.conjugated() * pose.rotations[arm];
    }
}
void animate(Pose &p, const Motion &m, float phase, float height) {
    if (m.clip == "rest")
        return;
    float x = std::sin(phase), y = std::cos(phase);
    bool walk = m.clip == "walk", wave = m.clip == "wave";
    auto rotate = [&](int j, float a, float b, float c) {
        p.rotations[j] = QQuaternion::fromEulerAngles(a, b, c);
    };
    p.offset =
        height * V(walk ? .009f * y : 0, walk ? -.012f + .006f * std::cos(2 * phase) : .0018f * x, 0);
    rotate(Hips, 0, walk ? -5 * x : 0, walk ? -2 * y : 0);
    rotate(Spine, walk ? 4 : 1.4f * x, walk ? 4 * x : 1.6f * y, walk ? 1.5f * y : 0);
    rotate(Chest, -1.3f * x, walk ? 6 * x : 0, wave ? -3 : 0);
    rotate(Head, walk ? -3 : 1.6f * y, walk ? -3 * x : 6 * x, wave ? -6 : 1.5f * y);
    for (int side : {-1, 1}) {
        int arm = side > 0 ? ArmL : ArmR, leg = side > 0 ? ThighL : ThighR;
        rotate(arm, walk ? side * 19 * x : 0, 0, -side * (34 + 1.2f * x));
        rotate(arm + 1, -10, 0, 0);
        if (walk) {
            float bend = 5 + 32 * std::max(0.f, side * y);
            rotate(leg, -side * 19 * x - bend * .48f, 0, 0);
            rotate(leg + 1, bend, 0, 0);
            rotate(leg + 2, side * 16 * x - .55f * bend, 0, 0);
        }
    }
    if (walk)
        rotate(CoatTip, -3 - 4 * x * x, 0, 0);
    if (wave) {
        rotate(ArmR, -10, 6, -27 + 3 * x);
        rotate(ElbowR, -9, 0, -100 + 13 * std::sin(phase * 2));
        rotate(HandR, 0, -12, -16 * std::sin(phase * 2 - .6f));
    }
}
// Solve the same periodic motion for playback, random access and GLB sampling.
void secondary(QList<Pose> &poses, const Motion &m, int bone) {
    bool hair = bone == HairTip;
    float stiffness = hair ? 92 : 58;
    float drag = 2 * std::sqrt(stiffness) * (.35f + .007f * m.damping);
    V angle, velocity;
    const int length = poses.size();
    auto drive = [&](int f) {
        const auto &p = poses.at((f + length) % length);
        auto q = p.rotations[Hips];
        if (hair)
            q = q * p.rotations[Spine] * p.rotations[Chest] * p.rotations[Neck] * p.rotations[Head];
        return q;
    };
    // Warm up several periods before recording the final cycle.
    for (int k = 0; k < length * 5; k++) {
        int f = k % length;
        float t = 2 * std::numbers::pi_v<float> * f / length;
        auto delta = (drive(f) * drive(f - 1).conjugated()).toEulerAngles();
        V target = V(.25f * std::sin(2 * t), 0, std::sin(t) + .35f * std::cos(3 * t)) *
                       (m.wind * (hair ? .12f : .08f)) -
                   V(delta.x(), delta.y() * .6f, delta.z()) * (hair ? 3.4f : 2.3f);
        for (int i = 0; i < 4; i++) {
            constexpr float dt = 1.f / (4 * motionFps);
            velocity += ((target - angle) * stiffness - velocity * drag) * dt;
            angle += velocity * dt;
        }
        if (k >= 4 * length) {
            auto swing = angle;
            for (int i = 0; i < 3; i++)
                swing[i] = std::clamp(swing[i], -18.f, 18.f);
            poses[f].rotations[bone] *= QQuaternion::fromEulerAngles(swing);
        }
    }
}
} // namespace
namespace {
using FingerRotations = std::array<QQuaternion, 15>;

FingerRotations gesture(const Rig &rig, int first, const QString &name) {
    FingerRotations q{};
    if (name == "normal")
        return q;
    const int hand = first ? HandR : HandL;
    const auto joint = [&](int d) { return rig[fingerJoint(first + d)]; };
    const float side = first ? -1.f : 1.f;
    const V across = (joint(4) - joint(1)).normalized();
    const V reach = (joint(2) - rig[hand]).normalized();
    const V normal = V::crossProduct(reach, across).normalized();
    const V bend = across * side;
    auto turn = [](V axis, float degrees) { return QQuaternion::fromAxisAndAngle(axis, degrees); };
    if (name == "spread") {
        for (int d = 0; d < 5; ++d)
            q[3 * d] = turn(normal, std::array<float, 5>{-13, -10, -3, 4, 13}[d]);
        return q;
    }
    for (int d = 1; d < 5; ++d) {
        float amount = name == "grip" ? 1.f : .15f + .075f * d;
        q[3 * d] = turn(bend, amount * (22 + 3 * d));
        q[3 * d + 1] = turn(bend, amount * 42);
        q[3 * d + 2] = turn(bend, amount * 21);
    }
    if (name == "grip" || name == "opposition") {
        bool oppose = name == "opposition";
        q[0] = turn(normal, oppose ? 17 : 15) * turn(bend, oppose ? 6 : 5);
        q[1] = turn(normal, oppose ? 20 : 15);
        q[2] = turn(normal, oppose ? 35 : 9);
        return q;
    }

    // Compute the articulated reach in the palm frame, before the wrist
    // transform. Adjust index flexion to the actual thumb length.
    auto offset = [&](int d) {
        int j = fingerJoint(first + d);
        V tip = rig.tips[first + d] - rig[j + 2];
        for (int k = 2; k > 0; --k)
            tip = rig[j + k] - rig[j + k - 1] + q[3 * d + k].rotatedVector(tip);
        return q[3 * d].rotatedVector(tip);
    };
    q[1] = turn(normal, 18);
    q[2] = turn(normal, 14);
    V thumb = offset(0);
    float low = 0, high = 1;
    V target;
    for (int i = 0; i < 12; ++i) {
        float t = (low + high) * .5f;
        q[3] = turn(normal, -5) * turn(bend, 18 + 24 * t);
        q[4] = turn(bend, 38 + 38 * t);
        q[5] = turn(bend, 20 + 22 * t);
        target =
            joint(1) + offset(1) - joint(0) -
            (across * .057f + normal * (side * .035f) + reach * .024f) * (joint(2) - rig[hand]).length();
        if (target.length() > thumb.length())
            low = t;
        else
            high = t;
    }
    q[0] = QQuaternion::rotationTo(thumb, target);
    return q;
}
} // namespace
Pose armTestPose(const Rig &rig, int test) {
    constexpr std::array<float, 5> angles{0, -31, 0, 41, 85};
    require(test > 0 && test < armTests.size(), "Prueba de brazos desconocida");
    Motion m;
    m.clip = "rest";
    m.physics = false;
    if (test < int(angles.size())) {
        m.keys[ArmL][0] = V(0, 0, angles[test]);
        m.keys[ArmR][0] = V(0, 0, -angles[test]);
    } else if (armTests.at(test).startsWith("elbow")) {
        // With level arms the forearm closes forward, towards the chest.
        for (int arm : {ArmL, ArmR}) {
            m.keys[arm][0] = V(0, 0, arm == ArmL ? angles[3] : -angles[3]);
            const auto axis = V::crossProduct(rig[arm + 2] - rig[arm + 1], V(0, 0, 1)).normalized();
            m.keys[arm + 1][0] =
                QQuaternion::fromAxisAndAngle(axis, armTests.at(test) == "elbowBend" ? 90 : 135)
                    .toEulerAngles();
        }
    } else
        for (int first : {0, 5}) {
            if (test == 7 || test == 8) {
                auto across = (rig[fingerJoint(first + 4)] - rig[fingerJoint(first + 1)]).normalized();
                m.keys[first ? HandR : HandL][0] =
                    QQuaternion::fromAxisAndAngle(across, (first ? -1 : 1) * (test == 7 ? 38 : -32))
                        .toEulerAngles();
                continue;
            }
            auto rotations = gesture(rig, first, armTests.at(test));
            for (int k = 0; k < int(rotations.size()); ++k)
                m.keys[fingerJoint(first) + k][0] = rotations[k].toEulerAngles();
        }
    return sampleClip(rig, m).first();
}
namespace {
void keyFoot(Motion &m, bool left, const QString &pose, int frame, float strength) {
    if (pose == "heelIn" || pose == "heelOut") {
        float tilt = (pose == "heelIn" ? -8.f : 8.f) * (left ? 1.f : -1.f);
        m.keys[left ? HeelL : HeelR][frame] = V(0, 0, tilt * strength);
        return;
    }
    if (pose == "normal")
        m.keys[left ? HeelL : HeelR][frame] = V();
    float arch = 0;
    if (pose == "toePush")
        arch = -7;
    if (pose == "toeCurl")
        arch = 3;
    if (pose == "toeLift")
        arch = -3;
    m.keys[left ? ForefootL : ForefootR][frame] = V(arch * strength, 0, 0);
    for (int i = 0; i < 5; ++i) {
        int d = i + (left ? 0 : 5);
        float fan = 0;
        std::array<float, 3> angles{};
        if (pose == "toeCurl")
            angles = i == 0 ? std::array{12.f, 20.f, 0.f} : std::array{14.f, 21.f, 12.f};
        if (pose == "toeLift")
            angles = {-23.f + 1.7f * i, -4.f, 0.f};
        if (pose == "toePush")
            angles = {-19.f + 2.f * i, 4.f, 2.f};
        if (pose == "toeSpread")
            fan = (left ? 1 : -1) * std::array{-7.f, -2.f, 1.f, 4.f, 8.f}[i];
        for (int k = 0; k < toeSegments(d); k++)
            m.keys[toeJoint(d, k)][frame] = strength * V(angles[k], k == 0 ? fan : 0, 0);
    }
}
} // namespace
Pose legTestPose(const Rig &rig, int test) {
    require(test > 0 && test < legTests.size(), "Prueba de piernas desconocida");
    Motion m;
    m.physics = false;
    if (test <= 2) {
        m.clip = "walk";
        return sampleClip(rig, m).at(duration(m) * (test == 1 ? 1 : 3) / 4);
    }
    m.clip = "rest";
    if (footGestures.contains(legTests.at(test))) {
        for (bool left : {true, false})
            keyFoot(m, left, legTests.at(test), 0, 1);
        return sampleClip(rig, m).first();
    }
    if (legTests.at(test) == "kneeFold") {
        // The deepest bend of a run, close to 120 degrees.
        for (int leg : {ThighL, ThighR}) {
            m.keys[leg][0] = V(-25, 0, 0);
            m.keys[leg + 1][0] = V(120, 0, 0);
        }
        return sampleClip(rig, m).first();
    }
    if (test >= 6) {
        for (int foot : {FootL, FootR})
            m.keys[foot][0] = V(test == 6 ? -20 : 30, 0, 0);
        return sampleClip(rig, m).first();
    }
    if (test == 3 || test == 4) {
        int leg = test == 3 ? ThighL : ThighR;
        m.keys[leg][0] = V(-60, 0, leg == ThighL ? 3 : -3);
        m.keys[leg + 1][0] = V(80, 0, 0);
        m.keys[leg + 2][0] = V(-20, 0, 0);
        return sampleClip(rig, m).first();
    }
    for (int leg : {ThighL, ThighR}) {
        m.keys[leg][0] = V(-48, 0, 0);
        m.keys[leg + 1][0] = V(75, 0, 0);
        m.keys[leg + 2][0] = V(-27, 0, 0);
    }
    m.keys[Spine][0] = V(17, 0, 0);
    auto pose = sampleClip(rig, m).first();
    // Align both feet in the symmetric squat, including non-default proportions.
    pose.offset = rig[FootL] - pose.skin[FootL].map(rig[FootL]);
    QMatrix4x4 ground;
    ground.translate(pose.offset);
    for (auto &matrix : pose.skin)
        matrix = ground * matrix;
    pose.updateDual();
    return pose;
}
static void buildSkin(Pose &p, const Rig &rig) {
    for (int j = 0; j < std::max(bodyPalette, rig.jointCount()); j++) {
        const int parent = rig.driverParent(j);
        auto &mat = p.skin[j];
        mat.setToIdentity();
        if (parent >= 0)
            mat = p.skin[parent];
        mat.translate(rig.jointPosition(j) + p.translation(rig, j));
        mat.rotate(p.rotations[j]);
        mat.translate(-rig.jointPosition(j));
    }
    p.dualMix = rig.dualMix;
    p.updateDual();
}
void bakePose(Pose &p, const Rig &rig, const Motion &m) {
    if (m.rig.limits)
        for (int j = 0; j < JointCount; ++j)
            p.rotations[j] = limitedRotation(j, p.rotations[j]);
    // With a common pivot the midpoint of a normalized dual-quaternion
    // blend is exactly a half rotation at that pivot. Bake it as a joint
    // so standard four-weight glTF players can reproduce the correction.
    if (rig.preserveVolume || m.preserveVolume)
        for (int joint : supports)
            p.rotations[supportIndex(joint)] = QQuaternion::nlerp({}, p.rotations[joint], .5f);
    if (rig.twist || rig.muscle)
        driveHelpers(rig, p);
    driveCorrectives(rig, p);
    buildSkin(p, rig);
}
Pose playbackPose(const Rig &rig, const QList<Pose> &poses, int frame, float fraction) {
    require(frame >= 0 && frame < poses.size() && fraction >= 0 && fraction <= 1,
            "Tiempo de reproducción inválido");
    const auto &a = poses.at(frame);
    if (!fraction || poses.size() == 1 || a.hold)
        return a;
    const auto &b = poses.at((frame + 1) % poses.size());
    if (fraction == 1)
        return b;
    // Blend the baked local channels as in GLB. Blending skin matrices would
    // shear the limbs and change bone lengths between frames.
    Pose p;
    for (int j = 0; j < shapeCount; ++j)
        p.shapeWeights[j] = std::lerp(a.shapeWeights[j], b.shapeWeights[j], fraction);
    p.travel = a.travel;
    p.distance = a.distance + a.travel * fraction;
    p.offset = a.offset + (b.offset - a.offset) * fraction;
    for (int j = 0; j < maxPalette; j++)
        p.rotations[j] = QQuaternion::slerp(a.rotations[j], b.rotations[j], fraction);
    for (int i=0;i<int(p.muscleOffsets.size());++i)
        p.muscleOffsets[i]=a.muscleOffsets[i]+(b.muscleOffsets[i]-a.muscleOffsets[i])*fraction;
    if (rig.cloth)
        for (int i = 0; i < clothLimit; ++i)
            p.clothOffsets[i] = a.clothOffsets[i] + (b.clothOffsets[i] - a.clothOffsets[i]) * fraction;
    if (a.curves.empty())
        buildSkin(p, rig);
    else {
        for (const auto &sample : a.curves) {
            const int j = sample.joint;
            const float u = fraction * 4;
            const int k = int(u);
            const auto left = k == 0 ? a.rotations[j] : sample.rotations[k - 1];
            const auto right = k == 3 ? b.rotations[j] : sample.rotations[k];
            p.rotations[j] = QQuaternion::slerp(left, right, u - k);
        }
        bakePose(p, rig, {});
    }
    if (a.clearance >= 0 && b.clearance >= 0) {
        // The lowest vertex can change while toes roll. A linear root track
        // cannot keep a slerped chain on the support plane by itself.
        p.clearance = std::lerp(a.clearance, b.clearance, fraction);
        auto feet = soleContacts(rig, p);
        if (a.supportInertia > 0)
            interpolateSupport(rig, poses, frame, fraction, p, feet);
        float lowest = std::min(feet[0].y(), feet[1].y());
        // A change of lowest foot in flight must not yank the pelvis down.
        if (p.clearance > 0)
            p.clearance = std::max(p.clearance, lowest);
        p.offset += V(0, p.clearance - lowest, 0);
        buildSkin(p, rig);
    }
    return p;
}
QList<Pose> sampleClip(const Rig &rig, const Motion &m) {
    int count = duration(m);
    require(count > 0, "Falta un clip Motion");
    if (m.layer.source && m.layer.amount) {
        // Only the final, blended trajectory drives the fabric.
        auto body = rig;
        body.cloth.reset();
        auto poses = blendClip(body, m);
        simulateCloth(rig, m, poses);
        return poses;
    }
    QList<Pose> result(count);
    for (int i = 0; i < count; i++) {
        auto &p = result[i];
        const auto phase = 2 * std::numbers::pi_v<float> * i / count;
        if (m.clip == "capture")
            sampleCapture(p, m, i);
        else if (m.clip == "run")
            p.offset = runOffset(rig, phase);
        else
            animate(p, m, phase, rig[Head].y());
        if (m.clip == "walk" && (m.footLock || m.rootMotion))
            walkSteps(rig, p, phase);
        p.offset += .001f*m.rig.pelvis;
        for (auto it = m.keys.constBegin(); it != m.keys.constEnd(); ++it)
            p.rotations[it.key()] *= curveRotation(m, it.key(), i);
        if (m.clip == "run" && m.preserveVolume)
            rollToes(p, m);
    }
    if (m.anime)
        stylizeMotion(rig, m, result);
    if (m.physics && !m.secondaryDynamics && !openTake(m)) {
        secondary(result, m, HairTip);
        secondary(result, m, CoatTip);
    }
    for (int frame = 0; frame < count; ++frame) {
        auto &p = result[frame];
        liftShoulders(p, rig, rig.preserveVolume || m.preserveVolume);
        auto bake = [&] { bakePose(p,rig,m); };
        bake();
        if (m.clip == "walk") {
            // Align the lower sole with the ground without changing the bind pose.
            float lowest = 1e6f;
            for (int foot : {FootL, FootR}) {
                for (float z : {-.55f, 1.95f}) {
                    auto sole = V(rig[foot].x(), 0, z * rig[foot].y());
                    lowest = std::min(lowest, p.skin[foot].map(sole).y());
                }
            }
            p.offset -= V(0, lowest, 0);
            QMatrix4x4 lift;
            lift.translate(0, -lowest, 0);
            for (auto &matrix : p.skin)
                matrix = lift * matrix;
            p.updateDual();
        }
        bool solved = false;
        for (auto it = m.ik.cbegin(); it != m.ik.cend(); ++it) {
            auto goal = controlAt(m, it.key(), frame);
            if (goal.weight > 0) {
                solveIK(p, rig, it.key(), goal);
                solved = true;
            }
        }
        if (solved)
            bake();
        if (m.rig.ground || m.rig.balance)
            supportPose(rig,m,frame,p,bake);
    }
    if (m.clip == "run" && m.rig.ground)
        arcRunFlight(rig, result);
    if (m.inertia || m.weightShift || m.gazeStability)
        stabilizeBody(rig, m, result);
    if (isGait(m) && (m.footLock || m.rootMotion))
        solveContacts(rig, m, result);
    if (m.physics && (m.secondaryDynamics || openTake(m)))
        secondaryMotion(rig, m, result);
    simulateCloth(rig, m, result);
    if (!m.tangents.empty())
        sampleCurves(m, result);
    return result;
}
J motionData(const Motion &m) {
    A keys;
    for (auto it = m.keys.constBegin(); it != m.keys.constEnd(); ++it)
        for (auto k = it->constBegin(); k != it->constEnd(); ++k)
            keys.append(
                J{{"bone", boneNames.at(it.key())}, {"frame", k.key()}, {"rotation", arr(k.value())}});
    A ik;
    for (auto it = m.ik.cbegin(); it != m.ik.cend(); ++it)
        for (auto k = it->cbegin(); k != it->cend(); ++k)
            ik.append(J{{"bone", boneNames.at(it.key())},
                        {"frame", k.key()},
                        {"target", arr(k->target)},
                        {"pole", arr(k->pole)},
                        {"weight", k->weight}});
    J data{{"rig", rigData(m.rig)},
            {"tangents", tangentData(m)},
            {"ik", ik},
            {"clip", m.clip},
            {"frame", m.frame},
            {"physics", m.physics},
            {"secondaryDynamics", m.secondaryDynamics},
            {"preserveVolume", m.preserveVolume},
            {"dualQuaternion", m.dualQuaternion},
            {"footLock", m.footLock},
            {"rootMotion", m.rootMotion},
            {"wind", m.wind},
            {"damping", m.damping},
            {"keys", keys},
            {"interpolation", m.interpolation},
            {"frames", duration(m)}};
    for (size_t i = 0; i < correctiveRegions.size(); ++i)
        data[correctiveRegions[i]] = m.correctives[i];
    if (m.layer.source)
        data["blend"] = layerData(m.layer);
    if (m.clip == "capture")
        data["capture"] = captureData(m.capture);
    for (const auto &[name, field] : motionAmounts)
        data[name] = m.*field;
    return data;
}
Motion readMotion(const J &j) {
    Motion m;
    if (j.contains("rig")) {
        require(j["rig"].isObject(), "Rig inválido");
        auto rig = j["rig"].toObject();
        auto offsets = rig.take("pivots");
        require(offsets.isUndefined() || offsets.isObject(), "Pivotes inválidos");
        const auto pivots = offsets.toObject();
        for (auto it = pivots.begin(); it != pivots.end(); ++it)
            editPivot(m.rig, {{"bone", it.key()}, {"offset", it.value()}});
        configureRig(m.rig, rig);
    }
    m.clip = j["clip"].toString();
    if (m.clip == "capture") {
        m.capture = readCapture(j["capture"].toObject());
        m.frames = m.capture.root.size();
    }
    require(duration(m) > 0, "Clip desconocido");
    for (const auto key : {"frames", "interpolation", "preserveVolume", "footLock", "rootMotion", "dualQuaternion", "secondaryDynamics"})
        if (j.contains(key))
            settings(m, {{key, j[key]}});
    for (const auto &[name, field] : motionAmounts)
        if (j.contains(name))
            settings(m, {{name, j[name]}});
    for (const auto key : correctiveRegions)
        if (j.contains(key))
            settings(m, {{key, j[key]}});
    m.frame = frameIndex(m, j["frame"]);
    settings(m, {{"physics", j["physics"]}, {"wind", j["wind"]}, {"damping", j["damping"]}});
    require(j["keys"].isArray() && j["keys"].toArray().size() <= duration(m) * JointCount,
            "Claves inválidas");
    for (auto key : j["keys"].toArray())
        insertKey(m, key.toObject(), false);
    if (j.contains("tangents")) {
        require(j["tangents"].isArray() && j["tangents"].toArray().size() <= 3 * j["keys"].toArray().size(),
                "Tangentes inválidas");
        for (auto key : j["tangents"].toArray())
            editTangent(m, key.toObject(), false);
    }
    if (j.contains("ik")) {
        require(j["ik"].isArray() && j["ik"].toArray().size() <= 4 * duration(m), "Pistas IK inválidas");
        for (auto key : j["ik"].toArray())
            insertIK(m, key.toObject(), false);
    }
    if (j.contains("blend"))
        readLayer(m, j["blend"].toObject());
    return m;
}
J motionCommand(Scene &s, const J &j) {
    auto cmd = j["command"].toString();
    auto m = s.motion;
    if (cmd == "motion.quality") {
        for (auto k : {"full", "summary"})
            require(!j.contains(k) || j[k].isBool(), QString(k) + " requiere un booleano");
        auto report = motionQuality(s, j["full"].toBool());
        if (j["summary"].toBool())
            report.remove("frames");
        return report;
    }
    if (cmd == "motion.footRig") {
        require(!j.contains("rest") || j["rest"].isBool(), "rest requiere un booleano");
        bool rest = j["rest"].toBool();
        require(!rest || (!j.contains("frame") && !j.contains("fraction")),
                "Elige reposo o una pose del clip");
        double t = j.value("fraction").toDouble(j.contains("fraction") ? -1 : 0);
        require(t >= 0 && t < 1, "fraction debe estar entre 0 y 1, sin incluir 1");
        return footRigData(s, j.contains("frame") ? frameIndex(m, j["frame"]) : m.frame, t, rest);
    }
    if (cmd == "motion.contacts")
        return contactData(s);
    if (cmd == "motion.strain")
        return motionStrain(s, frameIndex(m, j.contains("frame") ? j.value("frame") : m.frame));
    if (cmd == "motion.skeleton")
        return skeletonData(skeleton(m.rig.adaptiveFeet ? characterPreview(s) : s));
    if (cmd == "motion.export") {
        const auto names = exportMotion(s, j["path"].toString(), j.value("allClips").toBool());
        return {{"clip", m.clip}, {"frames", duration(m)}, {"clips", A::fromStringList(names)}};
    }
    if (cmd == "motion.import") {
        require(motionReady(s), "Motion requiere una base nativa activa");
        Scene next = s;
        leaveClip(next);
        auto result = importBvh(next, j);
        s = next;
        return result;
    }
    if (cmd == "motion.store" || cmd == "motion.recall" || cmd == "motion.forget") {
        clipCommand(s, j);
        return {{"name", s.clipName}, {"clip", s.motion.clip}, {"frames", duration(s.motion)}};
    }
    if (cmd == "motion.create") {
        require(motionReady(s), "Motion requiere una base nativa activa");
        m = {};
        m.rig = s.motion.rig;
        m.clip = j.contains("clip") ? j["clip"].toString() : QString("idle");
        // The multiview fitter uses rest clips to register its reference
        // silhouette. Keep that construction pose on the original weights.
        m.preserveVolume = m.clip != "rest";
        m.secondaryDynamics = s.anatomy.hair.style == "vivo" && m.clip != "rest";
        require(duration(m) > 0, "Clip desconocido");
        require(!j.contains("stable") || (j["stable"].isBool() && m.clip == "run"),
                "stable requiere un booleano y el clip run");
        if (m.clip == "run") {
            const bool stable = j["stable"].toBool();
            auto rig = stable ? strideReference(s) : skeleton(s);
            keyRun(m, rig);
            for (int first : {0, 5}) {
                const auto grip = gesture(rig, first, "grip");
                for (int f = 0; f < runFrames; f += strideFrames / 4) {
                    float amount = .89f + (first ? .045f : -.045f) *
                                              std::cos(2 * std::numbers::pi_v<float> * f / strideFrames);
                    for (int k = 0; k < int(grip.size()); ++k)
                        m.keys[fingerJoint(first) + k][f] =
                            QQuaternion::slerp(QQuaternion(), grip[k], amount).toEulerAngles();
                }
            }
            if (stable) {
                settings(m, runPreset());
                m.dualQuaternion = 38;
                m.anime = 15;
                m.rig.autoFit = m.rig.adaptiveFeet = true;
                m.rig.limits = m.rig.twist = true;
                m.rig.muscle = 45;
                m.rig.balance = 30;
            }
        }
    } else if (cmd == "motion.clear")
        m = {};
    else if (cmd == "motion.stats") {
        J result = motionData(m);
        result["ready"] = motionReady(s);
        result["frames"] = duration(m);
        result["fps"] = motionFps;
        result["bones"] = A::fromStringList(boneNames);
        result["name"] = s.clipName;
        result["clips"] = A::fromStringList(s.clips.keys());
        return result;
    } else {
        require(duration(m) > 0 && motionReady(s), "Crea un clip en una base nativa activa");
        if (cmd == "motion.preset") {
            require(j["name"] == "run" && m.clip == "run", "El ajuste run necesita una carrera");
            settings(m, runPreset());
        } else if (cmd == "motion.blend")
            editLayer(s, m, j);
        else if (cmd == "motion.unblend")
            m.layer = {};
        else if (cmd == "motion.rig") {
            auto values = j["values"].toObject();
            require(!values.empty(), "Faltan ajustes del rig");
            configureRig(m.rig, values);
            if (!m.rig.ground)
                m.footLock = m.rootMotion = false;
        } else if (cmd == "motion.pivot")
            editPivot(m.rig, j);
        else if (cmd == "motion.seek")
            m.frame = frameIndex(m, j["frame"]);
        else if (cmd == "motion.tangent")
            editTangent(m, j, true);
        else if (cmd == "motion.key")
            insertKey(m, j, true);
        else if (cmd == "motion.ik")
            insertIK(m, j, true);
        else if (cmd == "motion.removeIK") {
            int end = boneIndex(j);
            require(m.ik[end].remove(frameIndex(m, j["frame"])), "No hay clave IK aquí");
            if (m.ik[end].empty())
                m.ik.remove(end);
        } else if (cmd == "motion.handPose" || cmd == "motion.footPose") {
            const auto side = j["side"].toString(), name = j["pose"].toString();
            int strength = j.value("strength").toInt(-1);
            if (!j.contains("strength"))
                strength = 100;
            const int frame = frameIndex(m, j["frame"]);
            require(side == "left" || side == "right" || side == "both", "Elige un lado o ambos");
            require(strength >= 0 && strength <= 100, "Intensidad fuera de 0–100");
            if (cmd == "motion.footPose") {
                require(footGestures.contains(name), "Gesto de pie desconocido");
                if (side != "right")
                    keyFoot(m, true, name, frame, strength * .01f);
                if (side != "left")
                    keyFoot(m, false, name, frame, strength * .01f);
            } else {
                require(QStringList{"normal", "spread", "grip", "opposition", "pinch"}.contains(name),
                        "Gesto de mano desconocido");

                auto rig = skeleton(s);
                for (int first : {0, 5}) {
                    if ((first && side == "left") || (!first && side == "right"))
                        continue;
                    const auto rotations = gesture(rig, first, name);
                    for (int k = 0; k < int(rotations.size()); ++k) {
                        auto angles = QQuaternion::slerp(QQuaternion(), rotations[k], strength * .01f)
                                          .toEulerAngles();
                        int bone = fingerJoint(first) + k;
                        insertKey(
                            m, {{"bone", boneNames[bone]}, {"frame", frame}, {"rotation", arr(angles)}},
                            true);
                    }
                }
            }
        } else if (cmd == "motion.transfer") {
            const int from = frameIndex(m, j["from"]), to = frameIndex(m, j["to"]);
            require(from != to, "Elige otro fotograma de destino");
            const int bone = j.contains("bone") ? boneIndex(j) : -1;
            require(j["copy"].isBool(), "copy requiere un booleano");
            bool found = false;
            auto layer = j.value("layer").toString(bone < 0 ? "all" : "fk");
            require(!j.contains("layer") ||
                        (j["layer"].isString() && (layer == "fk" || layer == "ik" || layer == "all")),
                    "Capa desconocida");
            auto transfer = [&](auto &tracks) {
                for (auto it = tracks.begin(); it != tracks.end(); ++it) {
                    if ((bone >= 0 && it.key() != bone) || !it->contains(from))
                        continue;
                    require(!it->contains(to),
                            "Ya hay una clave de " + boneNames[it.key()] + " en el destino");
                    it->insert(to, it->value(from));
                    if (!j["copy"].toBool())
                        it->remove(from);
                    found = true;
                }
            };
            if (layer != "ik") {
                transfer(m.keys);
                transfer(m.tangents);
            }
            if (layer != "fk")
                transfer(m.ik);
            require(found, "No hay claves en el origen");
            m.frame = to;
        } else if (cmd == "motion.remove") {
            int bone = boneIndex(j);
            require(m.keys[bone].remove(frameIndex(m, j["frame"])), "No hay clave en este fotograma");
            if (auto it = m.tangents.find(bone); it != m.tangents.end()) {
                it->remove(j["frame"].toInt());
                if (it->empty())
                    m.tangents.erase(it);
            }
            if (m.keys[bone].empty())
                m.keys.remove(bone);
        } else if (cmd == "motion.set") {
            auto values = j["values"].toObject();
            require(!values.empty(), "Faltan ajustes de animación");
            settings(m, values);
        } else
            require(false, "Comando Motion desconocido");
    }
    if (cmd == "motion.create" || cmd == "motion.clear")
        leaveClip(s);
    s.motion = m;
    return {{"clip", m.clip}, {"frame", m.frame}, {"frames", duration(m)}};
}
} // namespace deylam
