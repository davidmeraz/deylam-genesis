#include "animation/motion.h"
#include "anatomy/anatomy.h"
#include "anatomy/master.h"
#include "appearance/identity.h"
#include "project/cover.h"
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtEndian>
#include <iostream>
#include <numeric>
using namespace deylam;
#define CHECK(x) require((x), QString("Motion line %1").arg(__LINE__))
static void reject(Scene &s, J j) {
    auto before = motionData(s.motion);
    bool failed = false;
    try {
        execute(s, j);
    } catch (std::runtime_error &) {
        failed = true;
    }
    CHECK(failed && before == motionData(s.motion));
}
// Pictures of a clip that is not the active one, in one window and without touching the scene.
static void checkPictures(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    const auto run = s.motion;
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    const auto before = motionData(s.motion);
    const auto images = clipImages(s, run, 4, {60, 70});
    CHECK(images.size() == 4 && images[0].size() == QSize(60, 70) && images[0] != images[1] && images[1] != images[2]);
    CHECK(motionData(s.motion) == before && clipImages(s, run, 4, {60, 70}) == images);
    CHECK(clipImages(s, run, 4, {60, 70}, [] { return true; }).empty());
    bool refused = false;
    try {
        clipImages(s, Motion{}, 4, {60, 70});
    } catch (const std::runtime_error &) {
        refused = true;
    }
    CHECK(refused);
}
// A scene keeps several named clips. Choosing one never loses the edits of another.
static void checkLibrary(Scene s, const QString &path) {
    reject(s, {{"command", "motion.store"}, {"name", "Run"}});
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    execute(s, {{"command", "motion.key"}, {"bone", "Head"}, {"frame", 4}, {"rotation", A{0, 9, 0}}});
    for (const J &name : {J{{"name", "  "}}, J{{"name", QString(61, 'a')}}, J{{"name", "a\nb"}}, J{{"name", 3}}, J{}}) {
        J op = name;
        op["command"] = "motion.store";
        reject(s, op);
    }
    CHECK(s.clips.empty() && s.clipName.isEmpty());
    execute(s, {{"command", "motion.store"}, {"name", " Run "}});
    CHECK(s.clipName == "Run" && s.clips.keys() == QStringList{"Run"});

    // A new clip leaves the library before it gets its own name.
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    CHECK(s.clipName.isEmpty() && s.clips["Run"].keys[Head].contains(4));
    reject(s, {{"command", "motion.store"}, {"name", "Run"}});
    execute(s, {{"command", "motion.set"}, {"values", J{{"frames", 90}}}});
    execute(s, {{"command", "motion.store"}, {"name", "Hands"}});
    execute(s, {{"command", "motion.handPose"}, {"side", "both"}, {"pose", "grip"}, {"frame", 20}});

    // Joints belong to the character. They stay where the active clip has them.
    execute(s, {{"command", "motion.pivot"}, {"bone", "UpperArm.L"}, {"offset", A{3, 0, 0}}});
    const auto hands = motionData(s.motion);
    execute(s, {{"command", "motion.recall"}, {"name", "Run"}});
    CHECK(s.motion.clip == "run" && s.clipName == "Run" && s.motion.keys[Head][4].y() == 9);
    CHECK(s.motion.rig.pivots[ArmL].x() == 3 && s.clips["Hands"].keys[fingerJoint(0)].contains(20));
    reject(s, {{"command", "motion.recall"}, {"name", "Missing"}});
    execute(s, {{"command", "motion.key"}, {"bone", "Head"}, {"frame", 8}, {"rotation", A{0, 5, 0}}});

    save(s, path, {});
    auto t = load(path);
    CHECK(t.clipName == "Run" && t.clips.keys() == QStringList({"Hands", "Run"}));
    CHECK(motionData(t.motion) == motionData(s.motion) && motionData(t.clips["Hands"]) == hands);
    CHECK(motionData(t.clips["Run"]) == motionData(s.motion));
    CHECK(execute(t, {{"command", "motion.stats"}})["clips"].toArray() == A({"Hands", "Run"}));
    execute(t, {{"command", "motion.recall"}, {"name", "Hands"}});
    CHECK(t.clips["Run"].keys[Head].contains(8) && motionData(t.motion) == hands);

    // The clip on screen survives when its library entry goes away.
    execute(t, {{"command", "motion.forget"}, {"name", "Hands"}});
    CHECK(t.clipName.isEmpty() && duration(t.motion) == 90 && t.clips.keys() == QStringList{"Run"});
    reject(t, {{"command", "motion.forget"}, {"name", "Hands"}});
    execute(t, {{"command", "motion.recall"}, {"name", "Run"}});
    execute(t, {{"command", "motion.clear"}});
    CHECK(t.clipName.isEmpty() && t.clips.contains("Run"));
    save(t, path, {});
    t = load(path);
    CHECK(t.motion.clip.isEmpty() && t.clipName.isEmpty() && t.clips["Run"].keys[Head].contains(8));
}
static void checkExport(const Scene &s, QString file) {
    exportMotion(s, file);
    QFile f(file);
    CHECK(f.open(QIODevice::ReadOnly));
    const auto bytes = f.readAll();
    CHECK(bytes.startsWith("glTF") && bytes.size() > 20);
    auto len = qFromLittleEndian<quint32>(bytes.constData() + 12);
    auto doc = QJsonDocument::fromJson(bytes.mid(20, len)).object();
    auto anim = doc["animations"].toArray().at(0).toObject();
    const auto rig = skeleton(s);
    const int count = rig.jointCount();
    const int translations = 1 + (count >= bodyPalette ? int(muscleDrivers.size()) : 0) +
                             (rig.cloth ? clothCount : 0);
    CHECK(anim["name"] == s.motion.clip && anim["channels"].toArray().size() == count + translations);
    auto skin = doc["skins"].toArray().at(0).toObject();
    CHECK(skin["joints"].toArray().size() == count);
    auto nodes = doc["nodes"].toArray();
    for (int j = bodyPalette; j < count; ++j) {
        const bool cloth = j >= rig.clothStart();
        int parent = cloth ? int(Hips) : (j - bodyPalette) % hairLinks ? j - 1 : int(HairTip);
        CHECK(nodes[parent].toObject()["children"].toArray().contains(j));
        const auto name = nodes[j].toObject()["name"].toString();
        CHECK(cloth ? name.startsWith("Cloth.") : name == paletteName(j));
        auto offset = vec(nodes[j].toObject()["translation"]);
        CHECK((offset - (rig.jointPosition(j) - rig.jointPosition(parent))).length() < .00001f);
    }
    for (int j = JointCount; j < std::min(count, int(paletteSize)); ++j) {
        int driver = supports[j - JointCount];
        auto node = nodes[j].toObject();
        CHECK(node["name"] == "Volume." + boneNames[driver]);
        CHECK(node["translation"] == nodes[driver].toObject()["translation"]);
        CHECK(nodes[parentJoint[driver]].toObject()["children"].toArray().contains(j));
    }
    for (int digit = 0; digit < 20; ++digit) {
        int parent = tipParent(digit);
        int child = nodes[parent].toObject()["children"].toArray().first().toInt();
        CHECK(child == count + digit);
        CHECK(nodes[child].toObject()["name"] == boneNames[parent] + ".Tip");
        CHECK(vec(nodes[child].toObject()["translation"]).length() > .005f);
    }
    const auto accessors = doc["accessors"].toArray();
    auto prim = doc["meshes"].toArray().first().toObject()["primitives"].toArray().first().toObject();
    int positions = prim["attributes"].toObject()["POSITION"].toInt();
    CHECK(accessors[positions].toObject()["count"] == characterPreview(s).meshes.first().points.size());
    auto data = [&](int id) {
        auto a = accessors.at(id).toObject();
        CHECK(a["count"] == duration(s.motion) + 1);
        auto view = doc["bufferViews"].toArray().at(a["bufferView"].toInt()).toObject();
        return bytes.mid(28 + len + view["byteOffset"].toInt(), view["byteLength"].toInt());
    };
    for (auto sampler : anim["samplers"].toArray()) {
        int id = sampler.toObject()["output"].toInt();
        auto track = data(id);
        int stride = accessors.at(id).toObject()["type"] == "VEC4" ? 16 : 12;
        CHECK(track.size() == stride * (duration(s.motion) + 1));
        CHECK(track.left(stride) == track.right(stride));
    }
    bool animated = false;
    auto read = loadModel(file, animated);
    CHECK(animated && read.size() == s.meshes.size());
}
// Every saved clip travels on the skeleton of the active one.
static void checkClips(Scene s, const QString &file) {
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    execute(s, {{"command", "motion.store"}, {"name", "Run"}});
    execute(s, {{"command", "motion.create"}, {"clip", "wave"}});
    execute(s, {{"command", "motion.store"}, {"name", "Hello"}});
    const auto before = motionData(s.motion);
    struct Glb {
        QByteArray bytes;
        J doc;
        QByteArray data(int accessor) const {
            const auto a = doc["accessors"].toArray().at(accessor).toObject();
            const auto view = doc["bufferViews"].toArray().at(a["bufferView"].toInt()).toObject();
            const auto json = qFromLittleEndian<quint32>(bytes.constData() + 12);
            return bytes.mid(28 + json + view["byteOffset"].toInt(), view["byteLength"].toInt());
        }
    };
    const auto read = [&](J options) {
        options["command"] = "motion.export";
        options["path"] = file;
        const auto report = execute(s, options);
        QFile f(file);
        CHECK(f.open(QIODevice::ReadOnly));
        Glb glb{f.readAll(), {}};
        const auto json = qFromLittleEndian<quint32>(glb.bytes.constData() + 12);
        glb.doc = QJsonDocument::fromJson(glb.bytes.mid(20, json)).object();
        CHECK(report["clips"].toArray().size() == glb.doc["animations"].toArray().size());
        return glb;
    };
    const auto single = read({});
    CHECK(single.doc["animations"].toArray().size() == 1);
    CHECK(single.doc["animations"].toArray().at(0)["name"] == "Hello");
    const auto all = read({{"allClips", true}});
    CHECK(motionData(s.motion) == before && s.clipName == "Hello");
    const auto takes = all.doc["animations"].toArray();
    CHECK(takes.size() == 2 && takes.at(0)["name"] == "Hello" && takes.at(1)["name"] == "Run");
    CHECK(all.doc["skins"].toArray().size() == 1 && all.doc["nodes"] == single.doc["nodes"]);
    CHECK(all.doc["meshes"].toArray().size() == single.doc["meshes"].toArray().size());
    // The second take holds the poses of its own clip.
    const auto rig = skeleton(s);
    const auto poses = sampleClip(rig, s.clips["Run"]);
    const auto run = takes.at(1).toObject();
    int checked = 0;
    for (const auto &item : run["channels"].toArray()) {
        const auto channel = item.toObject();
        const auto target = channel["target"].toObject();
        const auto sampler = run["samplers"].toArray().at(channel["sampler"].toInt()).toObject();
        if (target["path"] != "rotation" || (target["node"] != ThighL && target["node"] != ArmR))
            continue;
        const auto bytes = all.data(sampler["output"].toInt());
        CHECK(bytes.size() >= 16 * poses.size());
        const auto step = bytes.size() / 16 / poses.size();
        const auto *q = reinterpret_cast<const float *>(bytes.constData()) + 4 * 7 * step;
        const auto expected = poses[7].rotations[target["node"].toInt()].normalized();
        CHECK(std::abs(QQuaternion::dotProduct(expected, QQuaternion(q[3], q[0], q[1], q[2]))) > .99999f);
        ++checked;
    }
    CHECK(checked == 2);
    // Without a name the active clip is exported too, and names never repeat.
    execute(s, {{"command", "motion.create"}, {"clip", "idle"}});
    CHECK(read({{"allClips", true}}).doc["animations"].toArray().size() == 3);
}
static void checkControls(Scene s, QString path) {
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    auto r = skeleton(s);
    auto original = s.motion;
    auto baseline = sampleClip(r, original);
    auto legacy = motionData(original);
    legacy.remove("ik");
    CHECK(readMotion(legacy).ik.empty());
    for (int end : effectors) {
        const auto &p = baseline[2];
        auto goal = matchIK(r, p, end);
        V a = p.skin[end - 2].map(r[end - 2]);
        goal.target = a + .76f * (goal.target - a) + V(.02f, 0, 0);
        J key{{"command", "motion.ik"},     {"bone", boneNames[end]}, {"frame", 2}, {"weight", 1},
              {"target", arr(goal.target)}, {"pole", arr(goal.pole)}, {"radius", 5}};
        execute(s, key);
        auto m = readMotion(motionData(s.motion));
        CHECK(m.ik == s.motion.ik && m.keys == original.keys);
        CHECK(m.ik[end].size() == 3 && controlAt(m, end, 57).weight == 0 &&
              controlAt(m, end, 59).weight > 0);
        auto poses = sampleClip(r, m);
        // The body and hair return exactly to the baseline outside the IK
        // window. The cloth can still carry momentum from the step.
        for (int j = 0; j < r.clothStart(); ++j)
            CHECK(poses[12].skin[j] == baseline[12].skin[j]);
        const auto &q = poses[2];
        CHECK(q.skin[end].map(r[end]).distanceToPoint(goal.target) < 1e-4f);
        CHECK((q.skin[end].mapVector(V(0, 0, 1)) - p.skin[end].mapVector(V(0, 0, 1))).length() < 1e-4f);
        for (auto &pose : poses)
            for (int j : {end - 1, end}) {
                CHECK(std::abs(pose.skin[j].determinant() - 1) < .0001);
                CHECK((pose.skin[j].map(r[j]) - pose.skin[j - 1].map(r[j])).length() < 1e-5f);
            }
        // Singular poles and goals at or beyond the pivot stay finite.
        for (auto dest : {a, a + V(0, 3, 0)}) {
            m.ik[end][2] = {dest, a, 1};
            auto q = sampleClip(r, m).at(2);
            float len = (q.skin[end].map(r[end]) - a).length();
            float u = (r[end - 1] - r[end - 2]).length(), v = (r[end] - r[end - 1]).length();
            CHECK(std::abs(len - (dest == a ? std::abs(u - v) : u + v)) < .0003);
        }
        key["weight"] = 1.1;
        reject(s, key);
        key["weight"] = .5;
        key["bone"] = "Head";
        reject(s, key);
    }
    CHECK(s.motion.keys == original.keys);
    save(s, path + ".dgen", {});
    CHECK(load(path + ".dgen").motion.ik == s.motion.ik);
    checkExport(s, path + ".glb");
    J op{{"command", "motion.transfer"},
         {"bone", "Hand.R"},
         {"layer", "ik"},
         {"from", 2},
         {"to", 5},
         {"copy", true}};
    execute(s, op);
    reject(s, op);
    CHECK(s.motion.keys == original.keys);
    execute(s, {{"command", "motion.removeIK"}, {"bone", "Hand.R"}, {"frame", 5}});
    CHECK(!s.motion.ik[HandR].contains(5));
    s.motion.keys.clear();
    reject(s, {{"command", "motion.set"}, {"values", J{{"frames", 50}}}});
}
static void checkRun(Scene scene, const Rig &rig, const QString &path) {
    execute(scene, {{"command", "motion.create"}, {"clip", "run"}});
    const auto &m = scene.motion;
    CHECK(duration(m) == 60 && m.interpolation == "flow");
    CHECK(motionData(m)["keys"].toArray().size() > 1800);
    CHECK(m.keys[ThighL].size() == 60 && m.keys[HandR].size() == 60);
    CHECK(m.keys.contains(toeJoint(0)) && m.keys.contains(fingerJoint(5)));
    const auto poses = sampleClip(rig, readMotion(motionData(m)));
    auto pos = [&](int f, int j) { return poses.at(f).skin[j].map(rig[j]); };
    for (int f = 0; f < 60; f += 10) {
        const bool left = f % 20 == 0;
        int support = left ? FootL : FootR, swing = left ? FootR : FootL;
        CHECK(std::abs(pos(f + 2, support).y() - rig[support].y()) < .005f);
        CHECK(pos(f + 2, swing).y() > rig[swing].y() + .20f);
        CHECK(pos(f + 8, support).y() > rig[support].y() + .15f);
        CHECK(pos(f + 8, swing).y() > rig[swing].y() + .05f);
        CHECK(pos(f, left ? HandR : HandL).z() > pos(f, left ? HandL : HandR).z());
        CHECK(pos(f + 8, Hips).y() > pos(f + 2, Hips).y() + .05f);
    }
    for (int i = 0; i < poses.size(); ++i)
        for (int j = 0; j < JointCount; ++j) {
            const auto &a = poses.at(i).rotations[j];
            const auto &b = poses.at((i + 1) % poses.size()).rotations[j];
            CHECK(std::abs(QQuaternion::dotProduct(a, b)) > .95f);
        }
    CHECK(m.preserveVolume);
    checkExport(scene, path);
    auto legacy = motionData(m);
    legacy.remove("preserveVolume");
    CHECK(!readMotion(legacy).preserveVolume);
    reject(scene, {{"command", "motion.set"}, {"values", J{{"preserveVolume", 2}}}});
    execute(scene, {{"command", "motion.set"}, {"values", J{{"preserveVolume", false}}}});
    CHECK(!skeleton(scene).preserveVolume && motionData(m)["keys"] == legacy["keys"]);
    checkExport(scene, path);
    execute(scene, {{"command", "motion.create"}, {"clip", "rest"}});
    CHECK(!m.preserveVolume);
    execute(scene, {{"command", "motion.set"}, {"values", J{{"preserveVolume", true}}}});
    CHECK(skeleton(scene).preserveVolume);
}
static void checkSupports(Scene scene) {
    execute(scene, {{"command", "motion.create"}, {"clip", "run"}});
    auto rig = skeleton(scene);
    const auto &body = scene.meshes.first();
    auto weights = bindSkin(rig, body);
    auto clip = sampleClip(rig, scene.motion);
    std::array<int, paletteSize> hits{};
    for (auto w : weights) {
        CHECK(std::accumulate(w.weights.begin(), w.weights.end(), 0) == 255);
        for (int i = 0; i < 4; ++i) {
            CHECK(w.joints[i] < paletteSize);
            if (w.weights[i])
                ++hits[w.joints[i]];
        }
    }
    for (int j : supports) {
        int aux = supportIndex(j);
        CHECK(hits[aux] > 0);
        for (const auto &pose : clip) {
            CHECK(pose.skin[aux].map(rig[j]).distanceToPoint(pose.skin[j].map(rig[j])) < .00001f);
            CHECK(std::abs(pose.skin[aux].determinant() - 1) < .0001f);
            auto half = pose.rotations[aux];
            CHECK(std::abs(QQuaternion::dotProduct(half * half, pose.rotations[j])) > .9999f);
        }
    }
    // Preserve the kneecap radius in flexion without changing the foot path.
    auto sample = body;
    sample.points = {rig[KneeL] + V(0, 0, .06f)};
    sample.faces.clear();
    auto radius = [&](const Rig &r) {
        auto w = bindSkin(r, sample).first();
        V p;
        for (int k = 0; k < 4; k++)
            p += clip[12].skin[w.joints[k]].map(sample.points.first()) * (w.weights[k] / 255.f);
        return (p - clip[12].skin[KneeL].map(r[KneeL])).length();
    };
    auto classic = rig;
    classic.preserveVolume = false;
    CHECK(radius(rig) > radius(classic) + .005f);
    CHECK(radius(rig) <= .0601f);
    // The heel pad belongs to the foot, never to the shin. Check the ankle
    // pivot between every pair of poses, including the loop transition.
    for (int foot : {FootL, FootR}) {
        int heel = foot == FootL ? HeelL : HeelR;
        int fore = foot == FootL ? ForefootL : ForefootR;
        int ankle = supportIndex(foot);
        int pads = 0, bends = 0;
        for (int i = 0; i < weights.size(); ++i) {
            auto p = body.points.at(i);
            if ((p.x() > 0) != (foot == FootL) || p.y() > rig[foot].y() * 1.9f)
                continue;
            bool pad = p.y() < .50f * rig[foot].y() && p.z() < 0;
            pads += pad;
            auto w = weights.at(i);
            for (int k = 0; k < 4; ++k) {
                if (!w.weights[k])
                    continue;
                int j = w.joints[k];
                if (pad)
                    CHECK(j == foot || j == heel);
                if (j == ankle)
                    ++bends;
                if (p.z() > 1.3f * rig[fore].z() && p.y() < .45f * rig[foot].y())
                    CHECK(j == fore ||
                          (j >= FirstToe && j < HeelL && (j < toeJoint(5)) == (foot == FootL)));
            }
        }
        CHECK(pads > 0 && bends > 0);
        for (int f = 0; f < clip.size(); ++f) {
            auto mid = playbackPose(rig, clip, f, .5f);
            CHECK(mid.skin[ankle].map(rig[foot]).distanceToPoint(mid.skin[foot].map(rig[foot])) <
                  1.e-5f);
        }
    }
}
static void checkTimeline(Scene scene, const Rig &rig) {
    auto &m = scene.motion;
    auto legacy = motionData(m);
    legacy.remove("frames");
    legacy.remove("interpolation");
    CHECK(motionData(readMotion(legacy)) == motionData(m));
    auto set = [&](J values) { execute(scene, {{"command", "motion.set"}, {"values", values}}); };
    set({{"frames", 120}, {"interpolation", "linear"}});
    m.frame = 5;
    CHECK(std::abs(keyAngles(m, Head).y() - 5) < .001);
    CHECK(duration(m) == 120 && motionData(readMotion(motionData(m))) == motionData(m));
    m.keys[Head][10] = V(0, 10, 0);
    set({{"interpolation", "flow"}});
    auto clip = sampleClip(rig, m);
    auto yaw = [&](int f) { return clip[f].rotations[Head].toEulerAngles().y(); };
    CHECK(std::abs(yaw(10) - 10) < .001);
    CHECK(yaw(10) - yaw(9) > .9 && yaw(11) - yaw(10) > .9);
    for (int i = 0; i < clip.size(); ++i) {
        m.frame = i;
        CHECK(std::abs(yaw(i) - keyAngles(m, Head).y()) < .001);
        CHECK(yaw(i) >= -.001 && yaw(i) < 30.001);
    }
    auto mid = playbackPose(rig, clip, 10, .5f);
    CHECK(std::abs(mid.rotations[Head].toEulerAngles().y() - (yaw(10) + yaw(11)) / 2) < .001);
    CHECK(playbackPose(rig, clip, 119, 1).skin == clip[0].skin);
    CHECK(playbackPose(rig, clip, 10, 0).skin == clip[10].skin);
    set({{"frames", 60}});
    CHECK(m.frame == 59);
    reject(scene, {{"command", "motion.set"}, {"values", J{{"frames", 30}}}});
    reject(scene, {{"command", "motion.set"}, {"values", J{{"frames", 601}}}});
    reject(scene, {{"command", "motion.set"}, {"values", J{{"interpolation", "bad"}}}});
    m.keys[Neck][0] = V(2, 3, 4);
    J op{{"command", "motion.transfer"}, {"from", 0}, {"to", 30}, {"copy", false}};
    reject(scene, op); // Head collides, Neck must remain at zero.
    op["bone"] = "Neck";
    execute(scene, op);
    CHECK(m.frame == 30 && !m.keys[Neck].contains(0) && m.keys[Head].contains(0));
    op.remove("bone");
    op["from"] = 30;
    op["to"] = 40;
    op["copy"] = true;
    execute(scene, op);
    CHECK(m.frame == 40 && m.keys[Neck][40] == V(2, 3, 4) && m.keys[Head][40] == V(0, 30, 0));
    CHECK(m.keys[Neck].contains(30) && m.keys[Head].contains(30));
    op["copy"] = false;
    op["to"] = 50;
    execute(scene, op);
    CHECK(!m.keys[Head].contains(30) && m.keys[Neck].contains(50));
    reject(scene, op);
    op["from"] = 50;
    op["to"] = 60;
    reject(scene, op);
    op["to"] = 51;
    op.remove("copy");
    reject(scene, op);
}
static void checkShoulders(const Rig &rig) {
    CHECK(parentJoint[ArmL] == ClavicleL && parentJoint[ArmR] == ClavicleR);
    Motion m;
    m.clip = "rest";
    m.physics = false;
    m.keys[ArmL][0] = V(0, 0, 41);
    auto horizontal = sampleClip(rig, m).first();
    CHECK(horizontal.rotations[ClavicleL].isIdentity());
    m.keys[ArmL][0] = V(0, 0, 85);
    auto high = sampleClip(rig, readMotion(motionData(m))).first();
    CHECK(high.skin[ArmL].map(rig[ArmL]).y() > rig[ArmL].y() + .02f);
    CHECK(high.skin[ArmR].isIdentity() && high.skin[Neck].isIdentity());
    auto direction = rig[ElbowL] - rig[ArmL];
    auto expected = QQuaternion::fromEulerAngles(0, 0, 85).rotatedVector(direction);
    CHECK(high.skin[ArmL].mapVector(direction).distanceToPoint(expected) < 1e-5f);
    m.keys[ClavicleR][0] = V(0, 0, -9);
    CHECK(motionData(readMotion(motionData(m))) == motionData(m));
    auto keyed = sampleClip(rig, m).first();
    CHECK(keyed.skin[ArmR].map(rig[ArmR]).y() > rig[ArmR].y());
    CHECK(keyed.skin[ArmL] == high.skin[ArmL]);
}
static void checkFingers(const Scene &s, const Rig &rig) {
    CHECK(boneNames.size() == JointCount && boneNames[FirstFinger] == "Thumb.1.L");
    const auto &body = s.meshes.first();
    auto weights = bindSkin(rig, body);
    auto &map = fingerMap(body);
    CHECK(map.size() == weights.size());
    std::array<int, JointCount> influenced{};
    // A sleeve sampled at the same vertices has the unmodified wrist weights.
    Mesh sleeve = body;
    sleeve.name = "Wear.Cuffs";
    auto reference = bindSkin(rig, sleeve);
    std::array<int, 2> pads{};
    for (int i = 0; i < map.size(); ++i) {
        for (int k = 0; k < 4; ++k) {
            if (!weights[i].weights[k])
                continue;
            int j = weights[i].joints[k];
            if (j >= HeelL) {
                CHECK(j == (body.points[i].x() > 0 ? HeelL : HeelR));
                CHECK(body.points[i].z() < .02f && body.points[i].y() < .10f);
            } else if (j >= ForefootL) {
                bool left = body.points[i].x() > 0;
                CHECK(body.points[i].y() < .12f && body.points[i].z() > 0);
                CHECK(j == (left ? ForefootL : ForefootR) ||
                      (j >= FirstToe && (j < toeJoint(5)) == left));
            } else if (j >= FirstFinger && map[i].digit < 0) {
                int hand = body.points[i].x() > 0 ? 0 : 1;
                CHECK(j == fingerJoint(hand * 5));
                CHECK(body.points[i].distanceToPoint(rig[j]) < .11f);
                CHECK(weights[i].joints[0] == (hand ? ElbowR : ElbowL));
                CHECK(weights[i].weights[0] == reference[i].weights[0]);
                ++pads[hand];
            } else if (j >= FirstFinger)
                CHECK(map[i].digit == (j - FirstFinger) / 3);
            ++influenced[j];
        }
    }
    CHECK(pads[0] && pads[1]);
    for (int j = FirstFinger; j < JointCount; ++j)
        CHECK(influenced[j] > 0);
    auto pinch = armTestPose(rig, armTests.indexOf("pinch"));
    for (int d : {0, 5}) {
        int base = fingerJoint(d);
        CHECK(rig[base].distanceToPoint(rig[d ? HandR : HandL]) < .055f);
        CHECK(rig[base].distanceToPoint(rig[base + 1]) > .025f);
        CHECK(rig[base + 1].distanceToPoint(rig[base + 2]) > .018f);
        auto tip = [&](int digit) { return pinch.skin[fingerJoint(digit, 2)].map(rig.tips[digit]); };
        CHECK(tip(d).distanceToPoint(tip(d + 1)) < .012f);
        CHECK(rig.tips[d].distanceToPoint(rig[base + 2]) > .012f);
    }
    Motion m;
    m.clip = "rest";
    m.physics = false;
    m.keys[fingerJoint(1, 1)][0] = V(20, 5, 3);
    auto clip = sampleClip(rig, readMotion(motionData(m)));
    auto &pose = clip.first();
    CHECK(!pose.skin[fingerJoint(1, 2)].isIdentity());
    CHECK(pose.skin[fingerJoint(1)].isIdentity() && pose.skin[fingerJoint(2)].isIdentity());
    CHECK(pose.skin[fingerJoint(6, 2)].isIdentity());
    for (int k = 5; k < armTests.indexOf("elbowBend"); k++) {
        auto trial = armTestPose(rig, k);
        for (int j : {fingerJoint(1, 2), fingerJoint(6, 2)})
            CHECK(trial.skin[j].map(rig[j]).distanceToPoint(rig[j]) > .003f);
        CHECK(trial.skin[ElbowL].isIdentity() && trial.skin[FootR].isIdentity());
    }
}
static void checkToes(const Scene &s, const Rig &r) {
    CHECK(ForefootL == 51 && JointCount == 83 && boneNames.size() == JointCount);
    CHECK(boneNames[toeJoint(0)] == "Toe1.1.L" && boneNames[toeJoint(9, 2)] == "Toe5.3.R");
    for (int d = 0; d < 10; d++) {
        CHECK(parentJoint[toeJoint(d)] == (d < 5 ? ForefootL : ForefootR));
        CHECK(r.tips[10 + d].z() > r[tipParent(10 + d)].z());
        for (int k = 1; k < toeSegments(d); k++)
            CHECK(parentJoint[toeJoint(d, k)] == toeJoint(d, k - 1));
    }
    auto scene = s;
    execute(scene, {{"command", "motion.create"}, {"clip", "rest"}});
    auto key = [&](QString bone) {
        execute(scene,
                {{"command", "motion.key"}, {"bone", bone}, {"frame", 9}, {"rotation", A{10, 0, 0}}});
    };
    key("Toe1.2.L");
    auto one = sampleClip(r, scene.motion).at(9);
    CHECK(one.skin[toeJoint(0, 1)].map(r.tips[10]).distanceToPoint(r.tips[10]) > .002f);
    CHECK(one.skin[toeJoint(0)].isIdentity() && one.skin[toeJoint(1)].isIdentity());
    CHECK(one.skin[toeJoint(5, 1)].isIdentity());
    key("Foot.R");
    J gesture{{"command", "motion.footPose"}, {"frame", 9}, {"side", "left"}, {"pose", "toeCurl"}};
    execute(scene, gesture);
    CHECK(scene.motion.keys.size() == 16 && scene.motion.keys[FootR][9].x() == 10);
    auto pose = sampleClip(r, readMotion(motionData(scene.motion))).at(9);
    auto preview = legTestPose(r, legTests.indexOf("toeCurl"));
    CHECK(pose.skin[FootL].isIdentity() && pose.skin[ForefootL] == preview.skin[ForefootL]);
    for (int i = FirstToe; i < toeJoint(5); i++)
        CHECK(pose.skin[i] == preview.skin[i] && !pose.skin[i].isIdentity());
    gesture["side"] = "both";
    gesture["strength"] = 0;
    execute(scene, gesture);
    CHECK(scene.motion.keys.size() == 31 && scene.motion.keys[FootR][9].x() == 10);
    CHECK(scene.motion.keys[toeJoint(9, 2)][9].isNull());
    gesture["strength"] = 101;
    reject(scene, gesture);
    gesture["strength"] = 50;
    gesture["pose"] = "pinch";
    reject(scene, gesture);
}
static void checkHeels(const Scene &s, const Rig &rig) {
    CHECK(HeelL == 81 && HeelR == 82 && boneNames.at(HeelL) == "Heel.L" &&
          boneNames.at(HeelR) == "Heel.R");
    const auto &mesh = s.meshes.first();
    const auto weights = bindSkin(rig, mesh);
    auto test = legTestPose(rig, legTests.indexOf("heelIn"));
    CHECK(test.rotations[HeelL].z() * test.rotations[HeelR].z() < 0);
    for (bool left : {false, true}) {
        int foot = left ? FootL : FootR, heel = left ? HeelL : HeelR;
        CHECK(parentJoint[heel] == foot && rig[heel].z() < 0 && rig[heel].y() < rig[foot].y());
        auto scene = s;
        execute(scene, {{"command", "motion.create"}, {"clip", "rest"}});
        J key{{"command", "motion.footPose"},
              {"frame", 7},
              {"pose", "heelIn"},
              {"side", left ? "left" : "right"}};
        execute(scene, key);
        CHECK(scene.motion.keys.size() == 1 && scene.motion.keys.contains(heel));
        auto pose = sampleClip(rig, readMotion(motionData(scene.motion))).at(7);
        CHECK(pose.skin[heel] == test.skin[heel] && pose.skin[foot].isIdentity());
        CHECK(pose.skin[left ? HeelR : HeelL].isIdentity());
        float displacement = 0;
        for (int i = 0; i < mesh.points.size(); ++i) {
            const auto &w = weights.at(i);
            V point = mesh.points.at(i), moved;
            for (int j = 0; j < 4; j++)
                moved += pose.skin[w.joints[j]].map(point) * (w.weights[j] / 255.f);
            float delta = moved.distanceToPoint(point);
            if ((point.x() > 0) != left || point.z() > .02f || point.y() >= rig[foot].y())
                CHECK(delta < 1e-6f);
            else
                displacement = std::max(displacement, delta);
        }
        CHECK(displacement > .001f);
        key["pose"] = "toeSpread";
        execute(scene, key);
        CHECK(!scene.motion.keys[heel][7].isNull());
        key["pose"] = "normal";
        execute(scene, key);
        CHECK(scene.motion.keys[heel][7].isNull());
    }
}
static void checkLegs(const Scene &s, const Rig &rig) {
    const auto &body = s.meshes.first();
    const auto weights = bindSkin(rig, body);
    for (int k = 1; k < legTests.size(); ++k) {
        auto pose = legTestPose(rig, k);
        if (k == 3 || k == 4) {
            int foot = k == 3 ? FootL : FootR;
            CHECK(pose.skin[foot].map(rig[foot]).y() > rig[foot].y() + .1f);
            CHECK(pose.skin[foot == FootL ? FootR : FootL].isIdentity());
        }
        if (k == 5) {
            CHECK(pose.offset.y() < -.1f);
            for (int foot : {FootL, FootR})
                CHECK(pose.skin[foot].map(rig[foot]).distanceToPoint(rig[foot]) < 1e-5f);
        }
        // Check the compressed side of every knee under the same skin
        // matrices used for export, including both sides of each quad.
        auto posed = [&](int i) {
            V p;
            const auto &w = weights.at(i);
            for (int j = 0; j < 4; ++j)
                p += pose.skin[w.joints[j]].map(body.points[i]) * (w.weights[j] / 255.f);
            return p;
        };
        for (const auto &face : body.faces) {
            auto first = body.points[face[0]];
            if (first.y() < .22f || first.y() > .64f)
                continue;
            for (int i = 2; i < face.size(); ++i) {
                int a = face[0], b = face[i - 1], c = face[i];
                auto area = V::crossProduct(body.points[b] - first, body.points[c] - first).length();
                CHECK(V::crossProduct(posed(b) - posed(a), posed(c) - posed(a)).length() > .10f * area);
            }
        }
    }
}
int main() {
    try {
        Scene s;
        reject(s, {{"command", "motion.create"}});
        QTemporaryDir dir;
        for (QString profile : {"male", "female"}) {
            s = {};
            execute(s, {{"command", "atelier.create"}, {"profile", profile}, {"style", "astral"}});
            auto original = s.meshes.first().points;
            auto rig = skeleton(s);
            checkControls(s, dir.filePath("control"));
            checkClips(s, dir.filePath("clips.glb"));
            checkPictures(s);
            checkRun(s, rig, dir.filePath("run.glb"));
            checkSupports(s);
            checkShoulders(rig);
            checkLegs(s, rig);
            auto supported = rig;
            supported.preserveVolume = true;
            checkLegs(s, supported);
            checkToes(s, rig);
            checkHeels(s, rig);
            checkFingers(s, rig);
            {
                Scene animated = s;
                execute(animated, {{"command", "motion.create"}, {"clip", "rest"}});
                J pose{
                    {"command", "motion.handPose"}, {"side", "left"}, {"frame", 17}, {"pose", "pinch"}};
                execute(animated, pose);
                CHECK(animated.motion.keys.size() == 15);
                auto keyed = sampleClip(rig, readMotion(motionData(animated.motion))).at(17);
                auto preview = armTestPose(rig, armTests.indexOf("pinch"));
                for (int k = 0; k < 15; ++k) {
                    CHECK(keyed.skin[FirstFinger + k] == preview.skin[FirstFinger + k]);
                    CHECK(keyed.skin[FirstFinger + 15 + k].isIdentity());
                }
                CHECK(keyed.skin[HandL].isIdentity() && animated.meshes.first().points == original);
                pose["side"] = "both";
                pose["strength"] = 50;
                execute(animated, pose);
                CHECK(animated.motion.keys.size() == 30);
                CHECK(animated.motion.keys[fingerJoint(5)][17].length() > 0);
                pose["strength"] = 101;
                reject(animated, pose);
                pose["strength"] = 100;
                pose["pose"] = "bad";
                reject(animated, pose);
            }
            for (int i = 0; i < JointCount; i++) {
                CHECK(parentJoint[i] < i);
                if (i > 0)
                    CHECK(rig[i].distanceToPoint(rig[parentJoint[i]]) > (i >= FirstToe ? .005 : .01));
            }
            for (const auto &mesh : std::as_const(s.meshes)) {
                auto weights = bindSkin(rig, mesh);
                CHECK(weights.size() == mesh.points.size());
                for (auto &w : weights) {
                    CHECK(std::accumulate(w.weights.begin(), w.weights.end(), 0) == 255);
                    for (auto j : w.joints)
                        CHECK(j < JointCount);
                }
            }
            for (QString name : {"idle", "wave", "walk", "rest"}) {
                execute(s, {{"command", "motion.create"}, {"clip", name}});
                auto a = sampleClip(rig, s.motion);
                auto b = sampleClip(rig, s.motion);
                CHECK(a.size() == duration(s.motion));
                auto mid = playbackPose(rig, a, a.size() - 1, .5f);
                CHECK(mid.offset.distanceToPoint((a.last().offset + a.first().offset) * .5f) < 1e-5);
                for (int j = 1; j < JointCount; ++j) {
                    CHECK(std::abs(mid.skin[j].determinant() - 1) < .0001);
                    CHECK(mid.skin[j].map(rig[j]).distanceToPoint(mid.skin[parentJoint[j]].map(rig[j])) <
                          1e-5);
                }
                for (int i = 0; i < a.size(); i++)
                    for (int j = 0; j < JointCount; j++) {
                        auto &mat = a[i].skin[j];
                        CHECK(mat == b[i].skin[j] && std::abs(mat.determinant() - 1) < .0001);
                        if (j != Hips)
                            CHECK(mat.map(rig[j]).distanceToPoint(
                                      a[i].skin[parentJoint[j]].map(rig[j])) < 1e-5);
                    }
                if (name == "wave")
                    CHECK(a[0].skin[HandR].map(rig[HandR]).y() > rig[ArmR].y());
                if (name == "rest")
                    CHECK(a[15].skin[HairTip] != a[0].skin[HairTip]);
            }
            execute(s, {{"command", "motion.set"}, {"values", J{{"physics", false}}}});
            auto rest = sampleClip(rig, s.motion);
            for (auto &mat : rest.at(0).skin)
                CHECK(mat.isIdentity());
            CHECK(currentMaster(s) && original == s.meshes.first().points);
            reject(s, {{"command", "motion.create"}, {"clip", "invalid"}});
            reject(s, {{"command", "motion.seek"}, {"frame", 60}});
            reject(s, {{"command", "motion.set"}, {"values", J{{"wind", 43}, {"physics", 1}}}});
            reject(s, {{"command", "motion.key"},
                       {"frame", 2},
                       {"bone", "Missing"},
                       {"rotation", A{0, 0, 0}}});
            reject(
                s,
                {{"command", "motion.key"}, {"frame", 0}, {"bone", "Head"}, {"rotation", A{0, 0, 121}}});
            for (int f : {0, 30})
                execute(s, {{"command", "motion.key"},
                            {"frame", f},
                            {"bone", "Head"},
                            {"rotation", A{0, f, 0}}});
            checkTimeline(s, rig);
            auto poses = sampleClip(rig, s.motion);
            for (int f : {15, 45})
                CHECK(std::abs(poses[f].rotations[Head].toEulerAngles().y() - 15) < .01);
            execute(s, {{"command", "motion.seek"}, {"frame", 15}});
            auto path = dir.filePath("pose.dgen");
            save(s, path, {});
            auto t = load(path);
            CHECK(motionData(t.motion) == motionData(s.motion) && motionReady(t));
            execute(t, {{"command", "motion.remove"}, {"frame", 30}, {"bone", "Head"}});
            CHECK(t.motion.keys[Head].size() == 1);
            execute(t, {{"command", "anatomy.set"}, {"values", J{{"height", 154}, {"arms", 111}}}});
            CHECK(skeleton(t)[Head] != rig[Head] && t.motion.keys[Head].size() == 1);
            if (profile == "female") {
                execute(t, {{"command", "motion.create"}, {"clip", "wave"}});
                execute(t, {{"command", "anatomy.detail"}, {"level", 1}});
                execute(t, {{"command", "motion.footPose"},
                            {"side", "both"},
                            {"pose", "toeLift"},
                            {"frame", 10}});
                checkExport(t, dir.filePath("wave.glb"));
            }
            execute(t, {{"command", "motion.clear"}});
            CHECK(t.motion.clip.isEmpty() && t.motion.keys.empty());
            if (profile == "female")
                checkLibrary(t, dir.filePath("library.dgen"));
        }
        return 0;
    } catch (std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
