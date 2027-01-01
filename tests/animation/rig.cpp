#include <QTemporaryDir>
#include <QFile>
#include <QJsonDocument>
#include <QtEndian>
#include "anatomy/osteology.h"
#include <numeric>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Rig line %1").arg(__LINE__))
static void checkLimits(Scene s) {
    auto base = skeleton(s);
    execute(s,
            {{"command", "motion.pivot"}, {"bone", "Shin.L"}, {"offset", A{6, 2, 3}}, {"mirror", true}});
    auto rig = skeleton(s);
    CHECK((rig[KneeR] - base[KneeR] - V(-.006f, .002f, .003f)).length() < 1.e-6f);
    CHECK((rig[KneeL] - base[KneeL] - V(.006f, .002f, .003f)).length() < 1.e-6f);
    execute(s,
            {{"command", "motion.key"}, {"bone", "Shin.L"}, {"rotation", A{-40, 0, 0}}, {"frame", 0}});
    auto keys = s.motion.keys;
    execute(s, {{"command", "motion.rig"}, {"values", J{{"limits", true}}}});
    auto pose = sampleClip(rig, s.motion).first();
    CHECK(std::abs(pose.rotations[KneeL].toEulerAngles().x() + 4) < .01f);
    CHECK(s.motion.keys == keys);
    auto saved = motionData(s.motion);
    CHECK(motionData(readMotion(saved)) == saved);
    bool rejected = false;
    try {
        execute(s, {{"command", "motion.pivot"}, {"bone", "Shin.R"}, {"offset", A{0, 1000, 0}}});
    } catch (const std::runtime_error &) {
        rejected = true;
    }
    CHECK(rejected && motionData(s.motion) == saved);
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    CHECK(s.motion.rig.limits && s.motion.rig.pivots.size() == 2);
}
static void checkInfluences(const Skin &skin) {
    CHECK(std::accumulate(skin.weights.begin(), skin.weights.end(), 0) == 255);
    for (int a = 0; a < 4; ++a)
        for (int b = a + 1; b < 4; ++b)
            CHECK(!skin.weights[a] || !skin.weights[b] || skin.joints[a] != skin.joints[b]);
}
static void checkTwist(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    auto legacy = sampleClip(skeleton(s), s.motion);
    execute(s, {{"command", "motion.rig"}, {"values", J{{"twist", true}}}});
    auto r = skeleton(s);
    auto poses = sampleClip(r, s.motion);
    CHECK(r.jointCount() == 103);
    // Chest and clavicle can both transfer mass to the same scapula. glTF
    // readers may discard the second entry even when all bytes sum to 255.
    for (int side : {0, 1}) {
        const auto p = r[side ? ArmR : ArmL] + V(side ? .13f : -.13f, -.042f, -.068f);
        Skin seam{{Chest, quint8(side ? ClavicleR : ClavicleL)}, {122, 133}};
        bindHelpers(r, p, seam);
        checkInfluences(seam);
        CHECK(seam.weights[0] < 122 && seam.weights[1] < 133);
        CHECK(seam.joints[2] == paletteSize + side && seam.weights[2] && !seam.weights[3]);
    }
    auto weights = bindSkin(r, s.meshes.first());
    std::array<int, maxPalette> used{};
    for (const auto &w : weights) {
        checkInfluences(w);
        for (int i = 0; i < 4; ++i)
            used.at(w.joints[i]) += w.weights[i];
    }
    for (int j = paletteSize; j < r.jointCount(); ++j)
        CHECK(used[j] > 0);
    for (int f = 0; f < poses.size(); ++f) {
        auto &p = poses.at(f);
        for (int j = 0; j < JointCount; ++j)
            CHECK(p.skin[j] == legacy.at(f).skin[j]);
        for (int j = paletteSize; j < r.jointCount(); ++j) {
            auto d = pivot(j);
            CHECK((p.skin[j].map(r[d]) - p.skin[d].map(r[d])).length() < 1.e-5f);
        }
    }
    CHECK(poses.first().rotations[paletteSize] != poses.first().rotations[ClavicleL]);
    CHECK(poses.first().rotations[paletteSize + 4] != poses.first().rotations[ElbowL]);
    QTemporaryDir dir;
    QFile file(dir.filePath("twist.glb"));
    exportMotion(s, file.fileName());
    CHECK(file.open(QIODevice::ReadOnly));
    auto bytes = file.readAll();
    auto json =
        QJsonDocument::fromJson(bytes.mid(20, qFromLittleEndian<quint32>(bytes.constData() + 12)))
            .object();
    auto nodes = json["nodes"].toArray();
    for (int i = paletteSize; i < r.jointCount(); ++i) {
        CHECK(nodes[i].toObject()["name"] == paletteName(i));
        CHECK(nodes[parentJoint[pivot(i)]].toObject()["children"].toArray().contains(i));
    }
}
static void checkMuscle(Scene s) {
    execute(s, {{"command", "motion.rig"}, {"values", J{{"twist", true}, {"muscle", 80}}}});
    auto r = skeleton(s);
    auto rest = sampleClip(r, s.motion).first();
    CHECK(r.jointCount() == 113);
    for (int j = muscleStart; j < bodyPalette; ++j) {
        CHECK(rest.translation(j).isNull());
        CHECK(rest.skin[j].isIdentity());
    }
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    r = skeleton(s);
    auto poses = sampleClip(r, s.motion);
    auto mid = playbackPose(r, poses, 0, .5f);
    std::array<int, maxPalette> used{};
    for (auto &w : std::as_const(s.meshes)) {
        if (w.name != "Body")
            continue;
        for (auto skin : bindSkin(r, w)) {
            checkInfluences(skin);
            for (int k = 0; k < 4; ++k)
                used.at(skin.joints[k]) += skin.weights[k];
        }
    }
    for (int j = muscleStart; j < bodyPalette; ++j) {
        CHECK(used[j] > 0);
        CHECK(std::any_of(poses.begin(), poses.end(),
                          [&](const Pose &p) { return p.translation(j).length() > .00005f; }));
        CHECK((mid.translation(j) - .5f * (poses[0].translation(j) + poses[1].translation(j))).length() <
              1.e-6f);
    }
    QTemporaryDir dir;
    QFile file(dir.filePath("muscle.glb"));
    exportMotion(s, file.fileName());
    CHECK(file.open(QIODevice::ReadOnly));
    auto bytes = file.readAll();
    auto json =
        QJsonDocument::fromJson(bytes.mid(20, qFromLittleEndian<quint32>(bytes.constData() + 12)))
            .object();
    auto channels = json["animations"].toArray().first().toObject()["channels"].toArray();
    CHECK(channels.size() == bodyPalette + 1 + int(muscleDrivers.size()));
    CHECK(motionData(readMotion(motionData(s.motion))) == motionData(s.motion));
}
static void checkDynamicResponse(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    execute(s, {{"command", "motion.rig"}, {"values", J{{"muscle", 80}}}});
    auto rig = skeleton(s);
    const auto keys = s.motion.keys;
    const auto pose = sampleClip(rig, s.motion).at(6);
    CHECK(keys == s.motion.keys);
    for (int j : {ElbowL, ElbowR, KneeL, KneeR}) {
        int helper = muscleStart;
        while (helper < bodyPalette && pivot(helper) != j)
            ++helper;
        CHECK(helper < bodyPalette);
        V local = pose.rotations[helper].conjugated().rotatedVector(pose.translation(helper));
        CHECK((j == ElbowL || j == ElbowR) ? local.z() < 0 : local.z() > 0);
        CHECK(local.length() < .02f);
    }
    for (int digit : {0, 1}) {
        int root = toeJoint(digit);
        QQuaternion rotation;
        for (int i = 0; i < toeSegments(digit); ++i)
            rotation *= pose.rotations[root + i];
        CHECK(!pose.rotations[root + 1].isIdentity());
        auto authored = QQuaternion::fromEulerAngles(keys[root][6]);
        CHECK(std::abs(QQuaternion::dotProduct(rotation, authored)) > .99999f);
        s.motion.keys[root + 1][6] = V(9, 0, 0);
        auto manual = sampleClip(rig, s.motion).at(6);
        CHECK(std::abs(QQuaternion::dotProduct(manual.rotations[root], authored)) > .99999f);
        CHECK(std::abs(manual.rotations[root + 1].toEulerAngles().x() - 9) < .001f);
    }
}
static void checkGround(Scene s) {
    execute(s, {{"command", "motion.rig"}, {"values", J{{"pelvis", A{12, 20, 0}}}}});
    CHECK((sampleClip(skeleton(s), s.motion).first().offset - V(.012f, .020f, 0)).length() < .00001f);
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    execute(s, {{"command", "motion.rig"},
                {"values", J{{"ground", true}, {"balance", 60}, {"muscle", 50}, {"twist", true}}}});
    auto r = skeleton(s);
    CHECK(!r.soles.empty());
    auto poses = sampleClip(r, s.motion);
    for (int i = 0; i < poses.size(); ++i) {
        auto feet = soleContacts(r, poses.at(i));
        float low = std::min(feet[0].y(), feet[1].y());
        CHECK(std::isfinite(centerOfMass(r, poses.at(i)).x()));
        if (i % 10 <= 6)
            CHECK(std::abs(low) < .0001f);
        else {
            // A freely retracting foot may rise higher than the ballistic arc.
            int launch = i - i % 10 + 6;
            float t = (i - launch) / 4.f;
            auto height = [&](int f) { return centerOfMass(r, poses[f % poses.size()]).y(); };
            float rise = 4.905f * t * (1 - t) * 16 / (motionFps * motionFps);
            CHECK(low >= rise - .0001f && low < .12f);
            CHECK(height(i) >= std::lerp(height(launch), height(launch + 4), t) + rise - .0001f);
        }
        for (float t : {.25f, .5f, .75f}) {
            auto sub = playbackPose(r, poses, i, t);
            auto points = soleContacts(r, sub);
            CHECK(std::abs(std::min(points[0].y(), points[1].y()) - sub.clearance) < .00001f);
        }
    }
    QTemporaryDir dir;
    QFile file(dir.filePath("support.glb"));
    exportMotion(s, file.fileName());
    CHECK(file.open(QIODevice::ReadOnly));
    auto bytes = file.readAll();
    auto json =
        QJsonDocument::fromJson(bytes.mid(20, qFromLittleEndian<quint32>(bytes.constData() + 12)))
            .object();
    auto anim = json["animations"].toArray().first().toObject();
    auto accessors = json["accessors"].toArray();
    int roots = 0;
    for (auto c : anim["channels"].toArray()) {
        auto target = c.toObject()["target"].toObject();
        bool root = target["node"].toInt() == Hips && target["path"] == "translation";
        roots += root;
        auto sampler = anim["samplers"].toArray()[c.toObject()["sampler"].toInt()].toObject();
        for (auto name : {"input", "output"})
            CHECK(accessors[sampler[name].toInt()].toObject()["count"].toInt() ==
                  poses.size() * (root ? 4 : 1) + 1);
        if (root) {
            const int binStart = 28 + qFromLittleEndian<quint32>(bytes.constData() + 12);
            auto output = accessors[sampler["output"].toInt()].toObject();
            auto view = json["bufferViews"].toArray()[output["bufferView"].toInt()].toObject();
            int start = binStart + view["byteOffset"].toInt();
            for (int tick = 0; tick <= poses.size() * 4; ++tick) {
                float xyz[3];
                int at = start + tick * int(sizeof(xyz));
                CHECK(at + int(sizeof(xyz)) <= bytes.size());
                memcpy(xyz, bytes.constData() + at, sizeof(xyz));
                auto pose = playbackPose(r, poses, (tick / 4) % poses.size(), .25f * (tick % 4));
                CHECK((V(xyz[0], xyz[1], xyz[2]) - r[Hips] - pose.offset).length() < 1.e-6f);
            }
        }
    }
    CHECK(roots == 1);
    auto saved = motionData(s.motion);
    CHECK(motionData(readMotion(saved)) == saved);
}
static void checkKneeGuides(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    execute(s, {{"command", "motion.rig"}, {"values", J{{"autoFit", true}, {"muscle", 100}}}});
    execute(
        s, {{"command", "motion.pivot"}, {"bone", "Shin.L"}, {"offset", A{3, -2, 4}}, {"mirror", true}});
    auto r = skeleton(s);
    const auto bones = anatomyBones(r);
    auto part = [&](const QString &name) {
        auto it = std::ranges::find(bones, name, &BoneShape::name);
        CHECK(it != bones.end());
        return *it;
    };
    const auto poses = sampleClip(r, s.motion);
    for (int j : {KneeL, KneeR}) {
        const QString side = j == KneeL ? ".L" : ".R";
        const auto thigh = part(boneNames[j]), shin = part(boneNames[j + 1]);
        const auto cap = part("Patella" + side), groove = part("Trochlea" + side);
        CHECK(thigh.end == r[j] && shin.start == r[j]);
        CHECK(thigh.ringCenter(8) == shin.ringCenter(0));
        CHECK(part("DistalFemur" + side).driver == j - 1);
        CHECK(part("TibialPlateau" + side).driver == j);
        CHECK(part("MedialCondyle" + side).driver == j - 1);
        CHECK(part("LateralCondyle" + side).driver == j - 1);
        CHECK(cap.driver == supportIndex(j));
        for (int tick = 0; tick < 4 * poses.size(); ++tick) {
            const auto p = playbackPose(r, poses, tick / 4, .25f * (tick % 4));
            const V hinge = p.skin[thigh.driver].map(thigh.end);
            CHECK(hinge.distanceToPoint(p.skin[shin.driver].map(shin.start)) < 1.e-5f);
            // The cap rides against the joint even with maximum muscle response.
            const V at = p.skin[cap.driver].map((cap.start + cap.end) * .5f);
            float distance = at.distanceToPoint(hinge);
            CHECK(distance > groove.radius && distance < groove.radius + cap.radius);
            CHECK(std::abs(distance - (.5f * (cap.start + cap.end) - r[j]).length()) < 1.e-5f);
        }
    }
}
static void checkRunningSkin(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    execute(s, {{"command", "motion.rig"},
                {"values", J{{"autoFit", true},
                             {"ground", true},
                             {"limits", true},
                             {"twist", true},
                             {"muscle", 55},
                             {"balance", 30}}}});
    auto r = skeleton(s);
    const auto &body = s.meshes.first();
    const auto weights = bindSkin(r, body);
    const auto poses = sampleClip(r, s.motion);
    // Track the skinned triangle area against rest, not the bone lengths:
    // a perfectly rigid chain can still pinch the skin at a joint.
    auto transform = body.transform.matrix();
    QList<V> rest;
    for (auto p : body.points)
        rest << transform.map(p);
    QList<V> moved(rest.size());
    for (const auto &pose : poses) {
        for (int i = 0; i < rest.size(); ++i) {
            if (rest[i].y() > .65f)
                continue;
            V p;
            const auto &w = weights.at(i);
            for (int k = 0; k < 4; ++k)
                p += pose.skin[w.joints[k]].map(rest[i]) * (w.weights[k] / 255.f);
            moved[i] = p;
        }
        for (const auto &face : body.faces) {
            for (int i = 2; i < face.size(); ++i) {
                int a = face[0], b = face[i - 1], c = face[i];
                float y = std::max({rest[a].y(), rest[b].y(), rest[c].y()});
                if (y > .65f)
                    continue;
                auto area = [&](const QList<V> &p) {
                    return V::crossProduct(p[b] - p[a], p[c] - p[a]).length();
                };
                float original = area(rest);
                if (original < 1.e-10f)
                    continue;
                float ratio = area(moved) / original;
                CHECK(ratio > .25f && ratio < 2.6f);
                if (y < .20f)
                    CHECK(ratio > .32f && ratio < 1.85f);
            }
        }
    }
}
static void checkStrain(Scene s) {
    const auto rest = execute(s, {{"command", "motion.strain"}})["regions"].toObject();
    CHECK(rest.size() == 6 && rest.contains("hips"));
    for (const auto &region : rest) {
        auto stats = region.toObject();
        CHECK(stats["samples"].toInt() > 0);
        CHECK(stats["compressed"].toInt(-1) == 0 && stats["stretched"].toInt(-1) == 0);
    }
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    const auto before = motionData(s.motion);
    J query{{"command", "motion.strain"}, {"frame", 12}};
    auto report = execute(s, query);
    CHECK(report["frame"] == 12 && report == execute(s, query));
    const auto knee = report["regions"].toObject()["knees"].toObject();
    CHECK(knee["compressed"].toInt() + knee["stretched"].toInt() > 0);
    CHECK(motionData(s.motion) == before);
    bool rejected = false;
    try {
        execute(s, {{"command", "motion.strain"}, {"frame", 60}});
    } catch (const std::runtime_error &) {
        rejected = true;
    }
    CHECK(rejected);
}
static void checkFit(Scene s) {
    auto legacy = motionData(s.motion);
    legacy.remove("rig");
    CHECK(!readMotion(legacy).rig.autoFit);
    auto base = skeleton(s);
    auto &body = s.meshes[0];
    for (auto &v : body.points)
        if ((v - base[ElbowL]).length() < .115f)
            v += V(0, 0, .018f);
    s.anatomy.evaluated[0] = body.points;
    execute(s, {{"command", "motion.rig"}, {"values", J{{"autoFit", true}}}});
    auto r = skeleton(s);
    CHECK((r[ElbowL] - base[ElbowL]).z() > .014f);
    CHECK((r[ElbowR] - base[ElbowR]).length() < .001f);
    execute(s, {{"command", "motion.pivot"}, {"bone", "Forearm.L"}, {"offset", A{1, 0, 0}}});
    CHECK((skeleton(s)[ElbowL] - r[ElbowL] - V(.001f, 0, 0)).length() < 1.e-6f);
    execute(s,
            {{"command", "motion.rig"},
             {"values",
              J{{"limits", true}, {"ground", true}, {"balance", 30}, {"twist", true}, {"muscle", 65}}}});
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    QTemporaryDir dir;
    auto file = dir.filePath("anatomy.dgen");
    QImage thumb(32, 32, QImage::Format_RGB32);
    thumb.fill(Qt::black);
    save(s, file, thumb);
    auto restored = load(file);
    CHECK(motionData(restored.motion) == motionData(s.motion));
    CHECK((skeleton(restored)[ElbowL] - skeleton(s)[ElbowL]).length() < 1.e-5f);
    for (int height : {145, 205}) {
        execute(s, {{"command", "anatomy.set"}, {"values", J{{"height", height}, {"arms", 110}}}});
        auto fit = skeleton(s);
        CHECK(fit[Head].y() > height * .008f && fit[Head].y() < height * .01f);
        for (int j = 1; j < JointCount; ++j)
            CHECK((fit[j] - fit[parentJoint[j]]).length() > 1.e-5f);
    }
}
int main() {
    try {
        for (QString profile : {"male", "female"}) {
            Scene s;
            execute(s, {{"command", "atelier.create"}, {"profile", profile}, {"style", "astral"}});
            // This suite checks the exact body-only palette and its GLB layout.
            // The combined body, hair and fabric palette is checked in Atelier.
            execute(s, {{"command", "strands.clear"}});
            execute(s, {{"command", "atelier.set"}, {"values", J{{"simulate", false}}}});
            execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
            checkLimits(s);
            checkTwist(s);
            checkMuscle(s);
            checkDynamicResponse(s);
            checkGround(s);
            checkRunningSkin(s);
            checkKneeGuides(s);
            checkStrain(s);
            checkFit(s);
            auto r = skeleton(s);
            auto data = execute(s, {{"command", "motion.skeleton"}});
            CHECK(data["joints"].toArray().size() == 83);
            CHECK(data["shapes"].toArray().size() > 110);
            for (auto b : anatomyBones(r)) {
                CHECK(b.driver >= 0 && b.driver < JointCount);
                CHECK(b.radius > 0 && (b.start - b.end).length() > 0);
            }
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
