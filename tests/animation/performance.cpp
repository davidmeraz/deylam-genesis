#include "appearance/strands.h"
#include "animation/locomotion.h"
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtEndian>
#include <iostream>
#include <cstring>
using namespace deylam;
#define CHECK(x) require((x), QString("Performance line %1: ").arg(__LINE__) + #x)

namespace {
void reject(Scene &s, J op) {
    const auto before = motionData(s.motion);
    bool caught = false;
    try {
        execute(s, op);
    } catch (const std::runtime_error &) {
        caught = true;
    }
    CHECK(caught && motionData(s.motion) == before);
}
void set(Scene &s, J values) { execute(s, {{"command", "motion.set"}, {"values", values}}); }
void checkDual(Scene s) {
    Pose pose;
    pose.skin[1].rotate(160, 0, 1, 0);
    const SkinPoint p{{.1f, 0, 0}, Skin{{0, 1}, {127, 128}}};
    auto linear = p.position(pose);
    CHECK(linear.length() < .02f);
    pose.dualMix = 1;
    pose.updateDual();
    auto dual = p.position(pose);
    CHECK(std::abs(dual.length() - .1f) < 1.e-6f);
    // Flipping both parts of a quaternion does not change the rotation.
    pose.dual[1].real = -pose.dual[1].real;
    pose.dual[1].dual = -pose.dual[1].dual;
    CHECK((p.position(pose) - dual).length() < 1.e-6f);
    pose.dualMix = .5f;
    CHECK((p.position(pose) - .5f * (linear + dual)).length() < 1.e-6f);
    pose.skin[0].translate(.4f, -.1f, .1f);
    pose.skin[1].translate(.3f, .2f, .1f);
    pose.updateDual();
    CHECK(pose.transform(p.skin).map(p.point).distanceToPoint(p.position(pose)) < 1.e-6f);
    auto moved = p.position(pose);
    QMatrix4x4 translation;
    const V travel(.2f, .5f, .8f);
    translation.translate(travel);
    for (auto &matrix : pose.skin)
        matrix = translation * matrix;
    pose.updateDual();
    CHECK((p.position(pose) - moved - travel).length() < 1.e-6f);
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    set(s, {{"dualQuaternion", 80}, {"footLock", true}});
    auto r = skeleton(s);
    auto clip = sampleClip(r, s.motion);
    for (int f = 0; f < clip.size(); ++f) {
        for (float t : {0.f, .5f}) {
            auto sample = playbackPose(r, clip, f, t);
            CHECK(std::abs(sample.dualMix - .8f) < 1.e-6f);
            auto feet = soleContacts(r, sample);
            CHECK(std::abs(std::min(feet[0].y(), feet[1].y()) - sample.clearance) < .00001f);
        }
    }
    const auto data = motionData(s.motion);
    CHECK(motionData(readMotion(data)) == data);
    reject(s, {{"command", "motion.set"}, {"values", J{{"dualQuaternion", 101}}}});
}
void checkShapes(Scene s) {
    const J amounts{{"shoulderShape", 80},
                    {"elbowShape", 90},
                    {"kneeShape", 100},
                    {"hipShape", 100},
                    {"toeShape", 100}};
    set(s, amounts);
    auto r = skeleton(s);
    auto neutral = sampleClip(r, s.motion).first();
    for (float w : neutral.shapeWeights)
        CHECK(w == 0);
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    const auto keys = s.motion.keys;
    set(s, amounts);
    CHECK(s.motion.keys == keys && readMotion(motionData(s.motion)).correctives == s.motion.correctives);
    reject(s, {{"command", "motion.set"}, {"values", J{{"shoulderShape", -1}}}});
    reject(s, {{"command", "motion.set"}, {"values", J{{"toeShape", 101}}}});
    // The run enables volume preservation, which changes the bind weights.
    r = skeleton(s);
    auto poses = sampleClip(r, s.motion);
    auto weights = bindSkin(r, s.meshes.first());
    std::array<int, shapeCount> touched{};
    const auto mat = s.meshes.first().transform.matrix();
    for (int i = 0; i < weights.size(); ++i) {
        const auto &w = weights[i];
        V p = mat.map(s.meshes.first().points[i]);
        CHECK((SkinPoint{p, w}.position(neutral) - p).length() < 1.e-5f);
        if (w.shape.toVector3D().isNull())
            continue;
        int id = int(w.shape.w());
        // The inner fold of elbows and knees feeds more skin than the other regions.
        const float limit = id >= 2 && id <= 5 ? .035f : .017f;
        CHECK(id >= 0 && id < shapeCount && w.shape.toVector3D().length() < limit);
        ++touched[id];
        CHECK((SkinPoint{p, w}.position(poses[2]) - poses[2].transform(w).map(p)).length() < 1.e-5f);
    }
    for (int id = 0; id < shapeCount; ++id) {
        CHECK(touched[id] > 5);
        float peak = 0;
        for (auto &p : std::as_const(poses))
            peak = std::max(peak, p.shapeWeights[id]);
        CHECK(peak > .1f && peak <= 1);
        float a = poses[0].shapeWeights[id], b = poses[1].shapeWeights[id];
        CHECK(std::abs(playbackPose(r, poses, 0, .5f).shapeWeights[id] - .5f * (a + b)) < 1.e-6f);
    }
    QTemporaryDir dir;
    QFile file(dir.filePath("pose.glb"));
    exportMotion(s, file.fileName());
    CHECK(file.open(QIODevice::ReadOnly));
    auto bytes = file.readAll();
    auto len = qFromLittleEndian<quint32>(bytes.constData() + 12);
    auto doc = QJsonDocument::fromJson(bytes.mid(20, len)).object();
    auto mesh = doc["meshes"].toArray().first().toObject();
    CHECK(mesh["weights"].toArray().size() == shapeCount);
    auto targets = mesh["primitives"].toArray().first().toObject()["targets"].toArray();
    CHECK(targets.size() == shapeCount);
    const auto accessors = doc["accessors"].toArray();
    for (int id = 0; id < shapeCount; ++id) {
        for (const char *attr : {"POSITION", "NORMAL"}) {
            const auto a = accessors[targets[id].toObject()[attr].toInt()].toObject();
            CHECK(a["count"].toInt() == weights.size());
            CHECK(a["sparse"].toObject()["count"] == touched[id]);
        }
    }
    const auto anim = doc["animations"].toArray().first().toObject();
    bool found = false;
    for (auto v : anim["channels"].toArray()) {
        auto c = v.toObject(), target = c["target"].toObject();
        if (target["path"] != "weights" ||
            doc["nodes"].toArray()[target["node"].toInt()].toObject()["mesh"] != 0)
            continue;
        auto sampler = anim["samplers"].toArray()[c["sampler"].toInt()].toObject();
        auto a = accessors[sampler["output"].toInt()].toObject();
        CHECK(a["count"].toInt() == shapeCount * (poses.size() + 1));
        auto view = doc["bufferViews"].toArray()[a["bufferView"].toInt()].toObject();
        auto data = bytes.constData() + 28 + len + view["byteOffset"].toInt();
        for (int i = 0; i <= poses.size(); ++i)
            CHECK(!std::memcmp(data + 4 * shapeCount * i, poses[i % poses.size()].shapeWeights.data(),
                               4 * shapeCount));
        found = true;
    }
    CHECK(found);
}
void checkTravel(const Scene &s, float distance, bool compareContact = false) {
    QTemporaryDir dir;
    QFile file(dir.filePath("stride.glb"));
    exportMotion(s, file.fileName());
    CHECK(file.open(QIODevice::ReadOnly));
    auto bytes = file.readAll();
    auto len = qFromLittleEndian<quint32>(bytes.constData() + 12);
    auto doc = QJsonDocument::fromJson(bytes.mid(20, len)).object();
    auto anim = doc["animations"].toArray().first().toObject();
    bool foundRoot = false, foundKnee = false;
    for (auto v : anim["channels"].toArray()) {
        auto c = v.toObject(), target = c["target"].toObject();
        const bool knee = compareContact && target["node"] == KneeL && target["path"] == "rotation";
        if (!knee && (target["node"] != Hips || target["path"] != "translation"))
            continue;
        auto sampler = anim["samplers"].toArray()[c["sampler"].toInt()].toObject();
        auto a = doc["accessors"].toArray()[sampler["output"].toInt()].toObject();
        auto view = doc["bufferViews"].toArray()[a["bufferView"].toInt()].toObject();
        int count = a["count"].toInt();
        CHECK(count == 4 * duration(s.motion) + 1);
        const char *data = bytes.constData() + 28 + len + view["byteOffset"].toInt();
        if (knee) {
            // A dense root channel alone would put the interpolated foot
            // through the ground in a viewer using the original leg keys.
            const auto rig = skeleton(s);
            const auto poses = sampleClip(rig, s.motion);
            for (int i : {0, 1, 2, 3, 4, count - 1}) {
                float xyzw[4];
                std::memcpy(xyzw, data + 16 * i, sizeof(xyzw));
                const QQuaternion actual(xyzw[3], xyzw[0], xyzw[1], xyzw[2]);
                const auto p = playbackPose(rig, poses, (i / 4) % poses.size(), (i % 4) * .25f);
                CHECK(std::abs(QQuaternion::dotProduct(actual, p.rotations[KneeL])) > .999999f);
            }
            foundKnee = true;
            continue;
        }
        foundRoot = true;
        auto z = [&](int i) {
            float value;
            std::memcpy(&value, data + 12 * i + 8, 4);
            return value;
        };
        for (int i = 1; i < count; ++i)
            CHECK(std::abs(z(i) - z(0) - distance * i / (count - 1)) < 1.e-5f);
    }
    CHECK(foundRoot && (!compareContact || foundKnee));
}
void checkCurves(Scene s) {
    auto key = [&](int frame, float angle) {
        execute(s, {{"command", "motion.key"},
                    {"bone", "Head"},
                    {"frame", frame},
                    {"rotation", A{angle, 0, 0}}});
    };
    key(0, 0);
    key(1, 20);
    key(7, 110);
    key(11, 110);
    CHECK(std::abs(curveAngles(s.motion, Head, 10).x() - 110) < .001f);
    auto legacy = motionData(s.motion);
    legacy.remove("tangents");
    CHECK(readMotion(legacy).tangents.empty());
    J handle{{"command", "motion.tangent"},
             {"bone", "Head"},
             {"frame", 0},
             {"axis", "X"},
             {"mode", "manual"},
             {"in", 0},
             {"out", 32}};
    execute(s, handle);
    const auto &m = s.motion;
    CHECK(std::abs(curveAngles(m, Head, .5f).x() - 14) < 1.e-5f);
    CHECK(curveAngles(m, Head, 60) == V());
    CHECK(curveAngles(m, Head, -1) == curveAngles(m, Head, 59));
    CHECK(motionData(m) == motionData(readMotion(motionData(m))));
    auto rig = skeleton(s);
    auto samples = sampleClip(rig, m);
    CHECK(std::abs(playbackPose(rig, samples, 0, .5f).rotations[Head].toEulerAngles().x() - 14) < .001f);
    for (auto op :
         {J{{"axis", "Q"}}, J{{"mode", "bad"}}, J{{"frame", 12}}, J{{"in", "12"}}, J{{"out", 121}}}) {
        auto bad = handle;
        bad[op.keys().first()] = op.constBegin().value();
        reject(s, bad);
    }
    auto move = [&](int a, int b, bool copy) {
        execute(
            s,
            {{"command", "motion.transfer"}, {"bone", "Head"}, {"from", a}, {"to", b}, {"copy", copy}});
    };
    move(0, 5, true);
    move(5, 8, false);
    CHECK(m.tangents[Head].contains(8) && !m.tangents[Head].contains(5));
    execute(s, {{"command", "motion.remove"}, {"bone", "Head"}, {"frame", 8}});
    CHECK(m.tangents[Head].size() == 1);
    handle["mode"] = "auto";
    execute(s, handle);
    CHECK(m.tangents.empty());
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    handle["mode"] = "flat";
    execute(s, handle);
    set(s, {{"rootMotion", true}});
    checkTravel(s, sampleClip(skeleton(s), m).first().travel * duration(m));
}
void checkInertia(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    execute(s, {{"command", "motion.rig"},
                {"values", J{{"limits", true}, {"autoFit", true}, {"balance", 30}}}});
    set(s, {{"footLock", true}});
    auto rig = skeleton(s);
    auto before = sampleClip(rig, s.motion);
    auto original = s.motion.keys;
    set(s, {{"gazeStability", 100}});
    auto steady = sampleClip(rig, s.motion);
    set(s, {{"inertia", 100}, {"weightShift", 80}});
    CHECK(motionData(s.motion) == motionData(readMotion(motionData(s.motion))));
    CHECK(original == s.motion.keys);
    auto after = sampleClip(rig, s.motion);
    auto energy = [](const auto &clip) {
        double e = 0, head = 0;
        for (int i = 0; i < clip.size(); ++i) {
            auto &a = clip[i], &b = clip[(i + 1) % clip.size()], &c = clip[(i + 2) % clip.size()];
            e += std::pow(c.offset.y() - 2 * b.offset.y() + a.offset.y(), 2);
            auto q = [](const Pose &pose) {
                return QQuaternion::fromRotationMatrix(pose.skin[Head].normalMatrix());
            };
            head += (q(a).conjugated() * q(b)).toEulerAngles().lengthSquared();
        }
        return std::pair{e, head};
    };
    for (int i = 0; i < before.size(); ++i) {
        CHECK((steady[i].offset - before[i].offset).length() < .00001f);
        auto feet = soleContacts(rig, after[i]);
        CHECK(std::abs(std::min(feet[0].y(), feet[1].y()) - after[i].clearance) < .00001f);
        CHECK(before[i].clearance > 0 ? after[i].clearance > 0 : after[i].clearance == 0);
    }
    CHECK(energy(after).first < energy(before).first * .8);
    CHECK(energy(steady).second < energy(before).second * .7);
    CHECK(contactData(s)["peakSlipMm"].toDouble() < .5);
    set(s, {{"rootMotion", true}});
    checkTravel(s, after.first().travel * after.size(), true);
    for (auto name : {"inertia", "weightShift", "gazeStability"})
        reject(s, {{"command", "motion.set"}, {"values", J{{name, -1}}}});
}
void checkSecondary(Scene s) {
    // Without native locks, the legacy HairSwing track drives secondary motion.
    execute(s, {{"command", "strands.clear"}});
    auto old = motionData(s.motion);
    old.remove("secondaryDynamics");
    CHECK(!readMotion(old).secondaryDynamics);
    set(s, {{"wind", 0}, {"secondaryDynamics", true}, {"frames", 12}, {"damping", 0}, {"stiffness", 0}});
    auto r = skeleton(s);
    auto still = sampleClip(r, s.motion);
    for (auto &p : still)
        CHECK(p.rotations[HairTip].isIdentity() && p.rotations[CoatTip].isIdentity());
    set(s, {{"wind", 100}});
    auto shortLoop = sampleClip(r, s.motion);
    auto twice = s.motion;
    twice.frame = 5;
    auto again = sampleClip(r, twice);
    for (int i = 0; i < 12; ++i) {
        CHECK(shortLoop[i].rotations[HairTip] == again[i].rotations[HairTip]);
        auto q = shortLoop[i].rotations[HairTip];
        CHECK(std::abs(q.length() - 1) < 1.e-5f);
        CHECK((q.conjugated() * shortLoop[(i + 1) % 12].rotations[HairTip]).toEulerAngles().length() <
              4);
    }
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    set(s, {{"secondaryDynamics", true},
            {"wind", 0},
            {"footLock", true},
            {"stiffness", 75},
            {"hairSwing", 0},
            {"clothSwing", 0}});
    auto rig = skeleton(s);
    auto plain = sampleClip(rig, s.motion);
    set(s, {{"hairSwing", 90}});
    auto hair = sampleClip(rig, s.motion);
    set(s, {{"clothSwing", 90}});
    auto both = sampleClip(rig, s.motion);
    CHECK(motionData(readMotion(motionData(s.motion))) == motionData(s.motion));
    double hairMotion = 0, clothMotion = 0;
    for (int i = 0; i < plain.size(); ++i) {
        CHECK(hair[i].rotations[CoatTip] == plain[i].rotations[CoatTip]);
        CHECK(both[i].rotations[HairTip] == hair[i].rotations[HairTip]);
        CHECK(both[i].skin[Head] == plain[i].skin[Head]);
        CHECK(both[i].skin[FootL] == plain[i].skin[FootL]);
        hairMotion += (plain[i].rotations[HairTip].conjugated() * both[i].rotations[HairTip])
                          .toEulerAngles()
                          .length();
        clothMotion += (plain[i].rotations[CoatTip].conjugated() * both[i].rotations[CoatTip])
                           .toEulerAngles()
                           .length();
    }
    CHECK(hairMotion > 20 && clothMotion > 5);
    set(s, {{"physics", false}});
    auto off = sampleClip(rig, s.motion);
    CHECK(off.first().rotations == plain.first().rotations);
    reject(s, {{"command", "motion.set"}, {"values", J{{"secondaryDynamics", 1}}}});
    reject(s, {{"command", "motion.set"}, {"values", J{{"stiffness", 100.5}}}});
}
void checkHair(Scene s) {
    CHECK(s.anatomy.hair.style == "vivo");
    set(s, {{"physics", true}, {"secondaryDynamics", true}, {"wind", 60}, {"hairSwing", 90}});
    auto rig = skeleton(s);
    CHECK(rig.hairChains.size() == maxChains && rig.clothStart() == hairPaletteEnd);
    CHECK(rig.cloth && rig.jointCount() == maxPalette);
    auto poses = sampleClip(rig, s.motion);
    QSet<int> groups;
    for (int j = firstLock(s); j < s.meshes.size(); ++j) {
        const auto &mesh = s.meshes.at(j);
        auto weights = bindSkin(rig, mesh);
        CHECK(weights.size() == mesh.points.size());
        const int root = weights.size() - 2;
        CHECK(weights[root].joints[0] == Head && weights[root].weights[0] == 255);
        const int channel = weights.last().joints[1];
        CHECK(channel >= bodyPalette && channel < hairPaletteEnd && weights.last().weights[1] == 255);
        groups.insert(channel);
        for (const auto &skin : weights)
            CHECK(skin.weights[0] + skin.weights[1] + skin.weights[2] == 255);
    }
    CHECK(groups.size() == maxChains);
    for (int c = 0; c < maxChains; ++c) {
        const auto &path = rig.hairChains.at(c);
        for (int k = 0; k < hairLinks; ++k) {
            const int j = bodyPalette + hairLinks * c + k;
            CHECK(rig.driverParent(j) == (k ? j - 1 : int(HairTip)));
            for (const auto &pose : poses) {
                const V start = pose.skin[rig.driverParent(j)].map(path[k]);
                const V end = pose.skin[j].map(path[k + 1]);
                CHECK(std::abs((end - start).length() - (path[k + 1] - path[k]).length()) < .00001f);
            }
        }
    }
    CHECK(poses.first().rotations[bodyPalette] != poses.first().rotations[hairPaletteEnd - 1]);
    for (int j : groups) {
        const auto seam = playbackPose(rig, poses, poses.size() - 1, .5f);
        CHECK(std::abs(seam.rotations[j].length() - 1) < .0001f);
    }
    set(s, {{"hairSwing", 0}});
    s.motion.keys[HairTip][0] = V(0, 5, 0);
    for (const auto &p : sampleClip(rig, s.motion))
        for (int j : groups)
            CHECK(p.rotations[j].isIdentity() &&
                  (p.skin[j].map(V()) - p.skin[HairTip].map(V())).length() < .00001f);
    set(s, {{"secondaryDynamics", false}});
    CHECK(skeleton(s).hairChains.empty());
}
void checkStyle(Scene s) {
    set(s, {{"anime", 100}, {"physics", false}});
    auto rig = skeleton(s);
    auto rest = sampleClip(rig, s.motion);
    CHECK(rest.first().rotations[Head].isIdentity());
    CHECK(rest.first().rotations[ArmR].isIdentity());
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    set(s, {{"footLock", true}, {"inertia", 100}, {"gazeStability", 60}, {"secondaryDynamics", true}});
    rig = skeleton(s);
    const auto keyCopy = s.motion.keys;
    const auto base = sampleClip(rig, s.motion);
    set(s, {{"anime", 80}, {"silhouette", 85}, {"overlap", 60}, {"anticipation", 50}});
    CHECK(motionData(readMotion(motionData(s.motion))) == motionData(s.motion));
    auto styled = sampleClip(rig, s.motion);
    CHECK(s.motion.keys == keyCopy);
    float maxDiff = 0, handChange = 0;
    int contacts = 0;
    for (int f = 0; f < styled.size(); ++f) {
        auto b = soleContacts(rig, styled[f]);
        CHECK(std::min(b[0].y(), b[1].y()) >= -.00001f);
        // Coplanar heel and toe can swap which is lowest due to rounding.
        // Follow each point on the original contact patch by identity.
        for (const auto &point : rig.soles) {
            const V a = point.position(base[f]);
            if (a.y() <= .006f) {
                maxDiff = std::max(maxDiff, a.distanceToPoint(point.position(styled[f])));
                ++contacts;
            }
        }
        handChange = std::max(
            handChange,
            styled[f].skin[HandR].map(rig[HandR]).distanceToPoint(base[f].skin[HandR].map(rig[HandR])));
        for (int j = 0; j < JointCount; ++j)
            CHECK(std::abs(styled[f].rotations[j].length() - 1) < .0001f);
    }
    CHECK(handChange > .02f);
    CHECK(contacts > 0 && maxDiff < .003f);
    CHECK(styled[10].rotations[KneeL] != base[10].rotations[KneeL]);
    CHECK(contactData(s)["peakSlipMm"].toDouble() < .5);
    set(s, {{"anime", 0}});
    auto off = sampleClip(rig, s.motion);
    for (int f = 0; f < base.size(); ++f) {
        CHECK(off[f].rotations == base[f].rotations);
        CHECK(off[f].offset == base[f].offset);
    }
    for (QString name : {"anime", "silhouette", "overlap", "anticipation"})
        reject(s, {{"command", "motion.set"}, {"values", J{{name, 101}}}});
}
void checkGait(Scene s, QString gait) {
    execute(s, {{"command", "motion.create"}, {"clip", gait}});
    execute(s, {{"command", "motion.rig"},
                {"values", J{{"limits", true}, {"autoFit", true}, {"balance", 30}}}});
    auto legacy = motionData(s.motion);
    legacy.remove("footLock");
    legacy.remove("rootMotion");
    CHECK(!readMotion(legacy).footLock && !readMotion(legacy).rootMotion);
    set(s, {{"rootMotion", true}});
    CHECK(s.motion.rig.ground);
    auto before = contactData(s);
    const auto keys = s.motion.keys;
    set(s, {{"footLock", true}});
    auto data = motionData(s.motion);
    CHECK(motionData(readMotion(data)) == data);
    auto after = execute(s, {{"command", "motion.contacts"}});
    CHECK(motionData(s.motion) == data && s.motion.keys == keys);
    CHECK(after["meanSlipMm"].toDouble() < before["meanSlipMm"].toDouble() * .5);
    CHECK(after["intervals"].toInt() >= 30);
    auto rig = skeleton(s);
    auto clip = sampleClip(rig, s.motion);
    CHECK(clip.first().travel > .01f && clip.first().travel < .18f);
    checkTravel(s, clip.first().travel * clip.size());
    set(s, {{"rootMotion", false}});
    checkTravel(s, 0);
    double error = 0;
    int n = 0;
    for (int i = 0; i < clip.size(); ++i) {
        const Pose &a = clip[i], &b = clip[(i + 1) % clip.size()];
        auto mid = playbackPose(rig, clip, i, .5f);
        const auto contact = soleContacts(rig, mid);
        CHECK(std::min(contact[0].y(), contact[1].y()) > -.00001f);
        for (const auto &v : rig.soles) {
            auto p = v.position(a), q = v.position(b), h = v.position(mid);
            if (std::max({p.y(), q.y(), h.y()}) > .006f)
                continue;
            auto delta = h - p + V(0, 0, .5f * a.travel);
            delta.setY(0);
            error += delta.lengthSquared();
            ++n;
        }
    }
    CHECK(n > 0 && std::sqrt(error / n) < .003);
    // A manually keyed target wins over automatic foot stabilization.
    auto goal = matchIK(rig, clip[2], FootL);
    goal.target.setZ(goal.target.z() - .01f);
    s.motion.ik[FootL][2] = goal;
    auto keyed = sampleClip(rig, s.motion);
    CHECK(std::abs(keyed[2].skin[FootL].map(rig[FootL]).z() - goal.target.z()) < .0001f);
    set(s, {{"inertia", 100}});
    const auto controlled = sampleClip(rig, s.motion);
    CHECK(controlled[1].supportInertia == 0 && controlled[2].supportInertia == 0);
    CHECK(std::abs(controlled[2].skin[FootL].map(rig[FootL]).z() - goal.target.z()) < .0001f);
    execute(s, {{"command", "motion.rig"}, {"values", J{{"ground", false}}}});
    CHECK(!s.motion.footLock && !s.motion.rootMotion);
}
} // namespace

int main() {
    try {
        Scene s;
        execute(s, {{"command", "atelier.create"}, {"style", "astral"}, {"profile", "male"}});
        execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
        reject(s, {{"command", "motion.set"}, {"values", J{{"footLock", true}}}});
        reject(s, {{"command", "motion.set"}, {"values", J{{"rootMotion", 0}}}});
        checkStyle(s);
        checkSecondary(s);
        checkHair(s);
        checkInertia(s);
        checkCurves(s);
        checkDual(s);
        checkShapes(s);
        checkGait(s, "run");
        checkGait(s, "walk");
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
