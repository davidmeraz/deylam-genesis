#include "motion.h"
#include <numbers>
namespace deylam {
int duration(const Motion &m) {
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
        if (key == "physics") {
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
void insertKey(Motion &m, const J &key, bool replace) {
    int frame = frameIndex(m, key["frame"]), bone = boneIndex(key);
    V rotation = vec(key["rotation"]);
    for (int i = 0; i < 3; i++)
        require(std::abs(rotation[i]) <= 120, "Giro fuera de ±120 grados");
    require(replace || !m.keys[bone].contains(frame), "Clave repetida");
    m.keys[bone][frame] = rotation;
}
QQuaternion interpolate(const QMap<int, V> &keys, int frame, int length) {
    auto next = keys.upperBound(frame);
    auto prev = next == keys.begin() ? std::prev(keys.end()) : std::prev(next);
    if (next == keys.end())
        next = keys.begin();
    int elapsed = (frame - prev.key() + length) % length;
    int span = (next.key() - prev.key() + length) % length;
    float t = span ? float(elapsed) / span : 0;
    return QQuaternion::slerp(QQuaternion::fromEulerAngles(*prev), QQuaternion::fromEulerAngles(*next),
                              t * t * (3 - 2 * t));
}
// Split elevation above horizontal between the clavicle and humerus.
// Measure the rotated bone axis so axial twist never drives shoulder lift.
// User keys on the clavicle remain an independent local rotation.
void liftShoulders(Pose &pose, const Rig &rig) {
    for (int side : {-1, 1}) {
        int arm = side > 0 ? ArmL : ArmR, clavicle = side > 0 ? ClavicleL : ClavicleR;
        const auto axis = (rig[arm + 1] - rig[arm]).normalized();
        float up = pose.rotations[arm].rotatedVector(axis).y();
        float elevation = std::asin(std::clamp(up, -1.f, 1.f)) * 180 / std::numbers::pi_v<float>;
        if (elevation <= 4)
            continue;
        float lift = std::min(24.f, (elevation - 4) * .4f);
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
    return pose;
}
V keyAngles(const Motion &m, int joint) {
    auto keys = m.keys.value(joint);
    if (keys.empty() || keys.contains(m.frame))
        return keys.value(m.frame);
    return interpolate(keys, m.frame, duration(m)).toEulerAngles();
}
QList<Pose> sampleClip(const Rig &rig, const Motion &m) {
    int count = duration(m);
    require(count > 0, "Falta un clip Motion");
    QList<Pose> result(count);
    for (int i = 0; i < count; i++) {
        auto &p = result[i];
        animate(p, m, 2 * std::numbers::pi_v<float> * i / count, rig[Head].y());
        for (auto it = m.keys.constBegin(); it != m.keys.constEnd(); ++it)
            p.rotations[it.key()] *= interpolate(it.value(), i, count);
    }
    if (m.physics) {
        secondary(result, m, HairTip);
        secondary(result, m, CoatTip);
    }
    for (auto &p : result) {
        liftShoulders(p, rig);
        for (int j = 0; j < JointCount; j++) {
            auto &mat = p.skin[j];
            if (parentJoint[j] >= 0)
                mat = p.skin[parentJoint[j]];
            else
                mat.translate(p.offset);
            mat.translate(rig[j]);
            mat.rotate(p.rotations[j]);
            mat.translate(-rig[j]);
        }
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
        }
    }
    return result;
}
J motionData(const Motion &m) {
    A keys;
    for (auto it = m.keys.constBegin(); it != m.keys.constEnd(); ++it)
        for (auto k = it->constBegin(); k != it->constEnd(); ++k)
            keys.append(
                J{{"bone", boneNames.at(it.key())}, {"frame", k.key()}, {"rotation", arr(k.value())}});
    return {{"clip", m.clip}, {"frame", m.frame},     {"physics", m.physics},
            {"wind", m.wind}, {"damping", m.damping}, {"keys", keys}};
}
Motion readMotion(const J &j) {
    Motion m;
    m.clip = j["clip"].toString();
    m.frame = frameIndex(m, j["frame"]);
    settings(m, {{"physics", j["physics"]}, {"wind", j["wind"]}, {"damping", j["damping"]}});
    require(j["keys"].isArray() && j["keys"].toArray().size() <= duration(m) * JointCount,
            "Claves inválidas");
    for (auto key : j["keys"].toArray())
        insertKey(m, key.toObject(), false);
    return m;
}
J motionCommand(Scene &s, const J &j) {
    auto cmd = j["command"].toString();
    auto m = s.motion;
    if (cmd == "motion.export") {
        exportMotion(s, j["path"].toString());
        return {{"clip", m.clip}, {"frames", duration(m)}};
    }
    if (cmd == "motion.create") {
        require(motionReady(s), "Motion requiere una base nativa activa");
        m = {};
        m.clip = j.contains("clip") ? j["clip"].toString() : QString("idle");
        require(duration(m) > 0, "Clip desconocido");
    } else if (cmd == "motion.clear")
        m = {};
    else if (cmd == "motion.stats") {
        J result = motionData(m);
        result["ready"] = motionReady(s);
        result["frames"] = duration(m);
        result["fps"] = motionFps;
        result["bones"] = A::fromStringList(boneNames);
        return result;
    } else {
        require(duration(m) > 0 && motionReady(s), "Crea un clip en una base nativa activa");
        if (cmd == "motion.seek")
            m.frame = frameIndex(m, j["frame"]);
        else if (cmd == "motion.key")
            insertKey(m, j, true);
        else if (cmd == "motion.handPose" || cmd == "motion.footPose") {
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
        } else if (cmd == "motion.remove") {
            int bone = boneIndex(j);
            require(m.keys[bone].remove(frameIndex(m, j["frame"])), "No hay clave en este fotograma");
            if (m.keys[bone].empty())
                m.keys.remove(bone);
        } else if (cmd == "motion.set") {
            auto values = j["values"].toObject();
            require(!values.empty(), "Faltan ajustes de física");
            settings(m, values);
        } else
            require(false, "Comando Motion desconocido");
    }
    s.motion = m;
    return {{"clip", m.clip}, {"frame", m.frame}, {"frames", duration(m)}};
}
} // namespace deylam
