#include "capture.h"
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtEndian>
#include <iostream>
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
} // namespace
int main() {
    try {
        Scene s;
        QTemporaryDir dir;
        CHECK(dir.isValid());
        execute(s, {{"command", "atelier.create"}, {"style", "astral"}, {"profile", "male"}});
        execute(s, {{"command", "motion.create"}, {"clip", "idle"}});
        checkCapture(s, dir);
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
