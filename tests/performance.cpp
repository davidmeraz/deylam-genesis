#include "locomotion.h"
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
void checkTravel(const Scene &s, float distance) {
    QTemporaryDir dir;
    QFile file(dir.filePath("stride.glb"));
    exportMotion(s, file.fileName());
    CHECK(file.open(QIODevice::ReadOnly));
    auto bytes = file.readAll();
    auto len = qFromLittleEndian<quint32>(bytes.constData() + 12);
    auto doc = QJsonDocument::fromJson(bytes.mid(20, len)).object();
    auto anim = doc["animations"].toArray().first().toObject();
    for (auto v : anim["channels"].toArray()) {
        auto c = v.toObject(), target = c["target"].toObject();
        if (target["node"] != Hips || target["path"] != "translation")
            continue;
        auto sampler = anim["samplers"].toArray()[c["sampler"].toInt()].toObject();
        auto a = doc["accessors"].toArray()[sampler["output"].toInt()].toObject();
        auto view = doc["bufferViews"].toArray()[a["bufferView"].toInt()].toObject();
        int count = a["count"].toInt();
        CHECK(count == 4 * duration(s.motion) + 1);
        const char *data = bytes.constData() + 28 + len + view["byteOffset"].toInt();
        auto z = [&](int i) {
            float value;
            std::memcpy(&value, data + 12 * i + 8, 4);
            return value;
        };
        for (int i = 1; i < count; ++i)
            CHECK(std::abs(z(i) - z(0) - distance * i / (count - 1)) < 1.e-5f);
        return;
    }
    CHECK(false);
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
        checkDual(s);
        checkGait(s, "run");
        checkGait(s, "walk");
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
