#include "animation/capture.h"
#include "animation/blend.h"
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtEndian>
#include <iostream>
#include <cstring>
using namespace deylam;
#define CHECK(x) require((x), QString("Take line %1: ").arg(__LINE__) + #x)
namespace {
void invalid(Scene &s, J op) {
    const auto before = motionData(s.motion);
    bool caught = false;
    try {
        execute(s, op);
    } catch (const std::runtime_error &) {
        caught = true;
    }
    CHECK(caught && before == motionData(s.motion));
}
void write(const QString &fileName, const QByteArray &bytes) {
    QFile file(fileName);
    CHECK(file.open(QIODevice::WriteOnly));
    CHECK(file.write(bytes) == bytes.size());
}
QByteArray bvh() {
    QByteArray data = R"(HIERARCHY
ROOT mixamorig:Hips {
 OFFSET 0 90 0
 CHANNELS 6 Xposition Yposition Zposition Zrotation Xrotation Yrotation
 JOINT LeftArm {
  OFFSET 17 52 0
  CHANNELS 3 Zrotation Xrotation Yrotation
  JOINT LeftForeArm {
   OFFSET 30 0 0
   CHANNELS 3 Xrotation Zrotation Yrotation
   JOINT LeftHand {
    OFFSET 24 0 0
    CHANNELS 3 Xrotation Yrotation Zrotation
    End Site { OFFSET 13 0 0 }
   }
  }
 }
 JOINT Crab { OFFSET 0 59 0 CHANNELS 3 Zrotation Yrotation Xrotation }
}
MOTION
Frames: 13
Frame Time: 0.06666666666666667
)";
    for (int i = 0; i < 13; ++i) {
        data += QByteArray::number(7 + i) + " 91 " + QByteArray::number(20 + i * 2) + " 0 0 0 ";
        data += QByteArray::number(i * 2) + " " + QByteArray::number(i) + " 0 0 0 0 0 0 0 0 0 10\n";
    }
    return data;
}
J glb(const Scene &s, QString path) {
    exportMotion(s, path);
    QFile file(path);
    CHECK(file.open(QIODevice::ReadOnly));
    auto bytes = file.readAll();
    CHECK(bytes.startsWith("glTF") && bytes.size() >= 28);
    auto size = qFromLittleEndian<quint32>(bytes.constData() + 12);
    auto doc = QJsonDocument::fromJson(bytes.mid(20, size)).object();
    CHECK(!doc.isEmpty());
    return doc;
}
void checkCapture(Scene s, const QTemporaryDir &dir) {
    QString path = dir.filePath("test.bvh");
    write(path, bvh());
    J op{{"command", "motion.import"}, {"path", path}, {"mapping", J{{"Head", "Crab"}}}};
    J report = execute(s, op);
    CHECK(report["frames"] == 25 && report["sourceFps"] == 15);
    CHECK(report["mapping"].toObject()["Forearm.L"] == "LeftForeArm");
    CHECK(s.motion.capture.rotations.size() == 5 && s.motion.capture.inPlace);
    auto r = skeleton(s);
    auto clip = sampleClip(r, s.motion);
    CHECK(clip.first().offset.isNull() && clip.last().offset.isNull());
    auto direction = [&](const Pose &p) {
        return (p.skin[ElbowL].map(r[ElbowL]) - p.skin[ArmL].map(r[ArmL])).normalized();
    };
    CHECK((direction(clip.first()) - V(1, 0, 0)).length() < 1.e-4f);
    const auto rotation =
        QQuaternion::fromAxisAndAngle(0, 0, 1, 24) * QQuaternion::fromAxisAndAngle(1, 0, 0, 12);
    CHECK((direction(clip.last()) - rotation.rotatedVector({1, 0, 0})).length() < 1.e-4f);
    CHECK(std::abs(clip[4].rotations[Head].toEulerAngles().x() - 10) < .001f);
    CHECK(clip.last().hold);
    CHECK(playbackPose(r, clip, 24, .8f).rotations == clip.last().rotations);
    const auto review = execute(s, {{"command", "motion.quality"}});
    CHECK(review["loop"] == false && review["sampleCount"] == 49);
    const auto rows = review["frames"].toArray();
    // No acceleration through the restart. The first valid second
    // difference belongs to the first subframe inside the take.
    CHECK(rows.first().toObject().value("frameAccelerationMps2").isNull());
    CHECK(rows.first().toObject()["fractions"].toObject()["accelerationMps2"].toDouble() > 0);
    CHECK(rows.last().toObject()["turnDegS"].isNull() && rows.last().toObject()["accelerationMps2"].isNull());
    CHECK(rows.last().toObject().value("frameAccelerationMps2").isNull());
    CHECK(rows[12].toObject()["accelerationMps2"].isDouble());
    auto take = s.motion.capture;
    execute(s, {{"command", "motion.set"}, {"values", J{{"inPlace", false}}}});
    execute(s, {{"command", "motion.key"}, {"bone", "Head"}, {"frame", 4}, {"rotation", A{5, 0, 0}}});
    execute(s, {{"command", "motion.key"}, {"bone", "Head"}, {"frame", 20}, {"rotation", A{-5, 0, 0}}});
    auto walk = sampleClip(r, s.motion);
    CHECK(std::abs(walk.first().rotations[Head].toEulerAngles().x() - 15) < .001f);
    CHECK(std::abs(walk.last().rotations[Head].toEulerAngles().x() - 5) < .001f);
    CHECK(s.motion.capture.rotations == take.rotations);
    float scale = report["scale"].toDouble();
    CHECK(scale > .005f && scale < .02f);
    CHECK((walk[1].offset - V(.5f, 0, 1) * scale).length() < 1.e-5f);
    CHECK((walk.last().offset - V(12, 0, 24) * scale).length() < 1.e-5f);
    auto scenePath = dir.filePath("take.dgen");
    save(s, scenePath, QImage(1, 1, QImage::Format_RGB32));
    CHECK(QFile::remove(path));
    auto reopened = load(scenePath);
    CHECK(motionData(s.motion) == motionData(reopened.motion));
    auto doc = glb(reopened, dir.filePath("take.glb"));
    auto sampler = doc["animations"].toArray()[0].toObject()["samplers"].toArray()[0].toObject();
    auto times = doc["accessors"].toArray()[sampler["input"].toInt()].toObject();
    CHECK(times["count"] == 25 && std::abs(times["max"].toArray().first().toDouble() - .8) < 1.e-6);
    invalid(s, op);
    write(path, bvh());
    op["first"] = 3;
    op["last"] = 10;
    op["inPlace"] = false;
    op["scale"] = .01;
    execute(s, op);
    CHECK(duration(s.motion) == 15);
    CHECK((s.motion.capture.root.last() - V(.07f, 0, .14f)).length() < .0001f);
    op["up"] = "Z";
    execute(s, op);
    CHECK((s.motion.capture.root.last() - V(.07f, .14f, 0)).length() < .0001f);
    for (auto k : {J{{"up", "X"}}, J{{"last", 17}}, J{{"first", -1}}, J{{"scale", 0}},
                   J{{"mapping", J{{"Spine", "unknown"}}}}, J{{"inPlace", 1}}}) {
        J bad = op;
        bad.insert(k.keys().first(), k.constBegin().value());
        invalid(s, bad);
    }
    for (const auto &bad : {bvh().chopped(18), bvh() + " 22", bvh().replace("0.06666666666666667", "0"),
                            bvh().replace("Xposition", "Yposition"), bvh().replace("91", "nan")}) {
        write(path, bad);
        invalid(s, op);
    }
    auto malformed = captureData(s.motion.capture);
    malformed["rotations"] = J{};
    bool caught = false;
    try {
        readCapture(malformed);
    } catch (const std::runtime_error &) {
        caught = true;
    }
    CHECK(caught);
}
void checkLayerSampling(Scene s, const QTemporaryDir &dir) {
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    for (int f : {0, 1})
        execute(
            s,
            {{"command", "motion.key"}, {"bone", "Head"}, {"frame", f}, {"rotation", A{f * 20, 0, 0}}});
    execute(s, {{"command", "motion.tangent"},
                {"bone", "Head"},
                {"axis", "X"},
                {"frame", 0},
                {"mode", "manual"},
                {"in", 0},
                {"out", 32}});
    QString source = dir.filePath("head.dga");
    execute(s, {{"command", "piece.save"}, {"kind", "clip"}, {"name", "Head"}, {"path", source}});
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    execute(s, {{"command", "motion.blend"}, {"path", source}, {"scope", "upper"}, {"amount", 50}});
    const auto r = skeleton(s);
    const auto poses = sampleClip(r, s.motion);
    auto mid = playbackPose(r, poses, 0, .5f);
    CHECK(std::abs(mid.rotations[Head].toEulerAngles().x() - 7) < .002f);
    const auto review = execute(s, {{"command", "motion.quality"}});
    CHECK(review["sampleHz"] == 120 && review["sampleCount"] == 240);
    auto doc = glb(s, dir.filePath("head.glb"));
    auto clock =
        doc["animations"].toArray()[0].toObject()["samplers"].toArray()[0].toObject()["input"].toInt();
    CHECK(doc["accessors"].toArray()[clock].toObject()["count"] == 241);
}
void checkBlend(Scene s, const QTemporaryDir &dir) {
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    execute(s, {{"command", "motion.set"}, {"values", J{{"footLock", true}, {"rootMotion", true}}}});
    const auto base = motionData(s.motion);
    const auto rig = skeleton(s);
    const auto run = sampleClip(rig, s.motion);
    execute(s, {{"command", "motion.blend"},
                {"clip", "wave"},
                {"scope", "arms"},
                {"amount", 85},
                {"mode", "window"},
                {"start", 6},
                {"end", 46},
                {"offset", 3}});
    auto mixed = sampleClip(rig, s.motion);
    CHECK(layerWeight(s.motion.layer, 6) == 0 && layerWeight(s.motion.layer, 46) == 0);
    CHECK(std::abs(layerWeight(s.motion.layer, 11) - .425f) < .00001f);
    CHECK(mixed[6].rotations == run[6].rotations && mixed[47].rotations == run[47].rotations);
    CHECK(mixed[21].skin[HandR] != run[21].skin[HandR]);
    for (int i = 0; i < mixed.size(); ++i) {
        CHECK(run[i].offset == mixed[i].offset);
        CHECK(run[i].skin[FootL] == mixed[i].skin[FootL]);
        CHECK(run[i].skin[FootR] == mixed[i].skin[FootR]);
        CHECK(run[i].skin[Head] == mixed[i].skin[Head]);
        CHECK(run[i].travel == mixed[i].travel);
    }
    CHECK(motionData(s.motion) == motionData(readMotion(motionData(s.motion))));
    invalid(s, {{"command", "motion.blend"}, {"amount", 105}});
    invalid(s, {{"command", "motion.blend"}, {"scope", "legs"}});
    invalid(s, {{"command", "motion.blend"}, {"sync", 2}});
    invalid(s, {{"command", "motion.blend"}, {"start", 47}});
    invalid(s, {{"command", "motion.set"}, {"values", J{{"frames", 20}}}});
    auto nested = motionData(s.motion);
    nested["blend"] = J{{"source", motionData(s.motion)}};
    bool caught = false;
    try {
        readMotion(nested);
    } catch (const std::runtime_error &) {
        caught = true;
    }
    CHECK(caught);
    execute(s, {{"command", "motion.blend"}, {"amount", 0}});
    CHECK(sampleClip(rig, s.motion).at(21).rotations == run[21].rotations);
    execute(s, {{"command", "motion.unblend"}});
    CHECK(motionData(s.motion) == base);
    execute(s, {{"command", "motion.blend"},
                {"clip", "idle"},
                {"scope", "full"},
                {"mode", "transition"},
                {"start", 10},
                {"end", 48}});
    auto transition = sampleClip(rig, s.motion);
    CHECK(transition.last().hold && transition[0].travel > .05f && transition[50].travel == 0.f);
    CHECK(std::abs(transition[49].distance - transition[59].distance) < 1.e-5f);
    const auto review = execute(s, {{"command", "motion.quality"}});
    CHECK(review["sampleCount"] == 237 && review["loop"] == false);
    CHECK(std::abs(review["distanceM"].toDouble() - transition.last().distance) < .0001);
    CHECK(review["frames"].toArray().last().toObject()["slipMm"].isNull());
    for (int i = 1; i < transition.size(); ++i) {
        const auto &a = transition[i - 1], &b = transition[i];
        CHECK(std::abs(a.distance + a.travel - b.distance) < .00001f);
        auto soles = soleContacts(rig, b);
        CHECK(std::abs(std::min(soles[0].y(), soles[1].y()) - b.clearance) < .00002f);
    }
    auto path = dir.filePath("brake.glb");
    const auto doc = glb(s, path);
    QFile braking(path);
    CHECK(braking.open(QIODevice::ReadOnly));
    const auto bytes = braking.readAll();
    const auto binary = bytes.constData() + 28 + qFromLittleEndian<quint32>(bytes.constData() + 12);
    const auto anim = doc["animations"].toArray().first().toObject();
    bool checked = false;
    for (auto channel : anim["channels"].toArray()) {
        const auto entry = channel.toObject(), target = entry["target"].toObject();
        if (target["node"] != Hips || target["path"] != "translation")
            continue;
        auto sampler = anim["samplers"].toArray()[entry["sampler"].toInt()].toObject();
        auto a = doc["accessors"].toArray()[sampler["output"].toInt()].toObject();
        auto view = doc["bufferViews"].toArray()[a["bufferView"].toInt()].toObject();
        const char *data = binary + view["byteOffset"].toInt();
        CHECK(a["count"] == 237);
        for (int i = 0; i < 60; ++i) {
            float z;
            std::memcpy(&z, data + 48 * i + 8, sizeof(float));
            CHECK(std::abs(z - rig[Hips].z() - transition[i].offset.z() - transition[i].distance) <
                  .00001f);
        }
        checked = true;
    }
    CHECK(checked);
    auto source = dir.filePath("take.dgen");
    execute(s, {{"command", "motion.blend"}, {"path", source}, {"scope", "upper"}, {"sync", false}});
    CHECK(s.motion.layer.source->clip == "capture");
    CHECK(QFile::remove(source));
    auto data = motionData(s.motion);
    CHECK(motionData(readMotion(data)) == data);
    CHECK(sampleClip(rig, s.motion)[57].rotations[Head] ==
          sampleClip(rig, s.motion)[58].rotations[Head]);
    invalid(s, {{"command", "motion.blend"}, {"path", source}});
}
} // namespace
int main() {
    try {
        Scene s;
        QTemporaryDir dir;
        CHECK(dir.isValid());
        execute(s, {{"command", "atelier.create"}, {"style", "astral"}, {"profile", "male"}});
        execute(s, {{"command", "motion.create"}, {"clip", "idle"}});
        checkCapture(s, dir);
        checkBlend(s, dir);
        checkLayerSampling(s, dir);
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
