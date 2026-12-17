#include "quality.h"
#include "motion.h"
#include "strain.h"
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Review line %1: ").arg(__LINE__) + #x)

namespace {
const J preset{{"command", "motion.preset"}, {"name", "run"}};
const J scan{{"command", "motion.quality"}};
void reject(Scene &s, J op) {
    auto data = motionData(s.motion);
    bool caught = false;
    try {
        execute(s, op);
    } catch (const std::runtime_error &) {
        caught = true;
    }
    CHECK(caught && data == motionData(s.motion));
}
double peak(const J &q, const QString &metric) {
    return q["peaks"].toObject()[metric].toObject()["value"].toDouble(-1);
}
void loopSeam(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    execute(s, {{"command", "motion.set"},
                {"values", J{{"frames", 12}, {"physics", false}, {"interpolation", "linear"}}}});
    reject(s, preset);
    reject(s, {{"command", "motion.quality"}, {"full", 1}});
    reject(s, {{"command", "motion.quality"}, {"summary", "true"}});
    const auto neutral = execute(s, scan);
    CHECK(neutral["loop"] == true && neutral["sampleCount"] == 24);
    CHECK(neutral["rmsSlipMm"].isNull() && neutral["points"] == 0);
    CHECK(!neutral["peaks"].toObject().contains("penetrationMm"));
    CHECK(peak(neutral, "strainPct") == 0 && neutral["alertFrames"] == 0);
    for (auto key : {"kneeDriftPct", "elbowDriftPct"})
        CHECK(peak(neutral, key) >= 0 && peak(neutral, key) < .01);
    CHECK(neutral["frames"].toArray().first().toObject()["support"] == "off");
    for (int f : {0, 11})
        execute(s, {{"command", "motion.key"},
                    {"bone", "Head"},
                    {"frame", f},
                    {"rotation", A{f ? 33 : -33, 0, 0}}});
    const auto jump = execute(s, scan);
    auto last = jump["frames"].toArray().last().toObject();
    CHECK(last["turnBone"] == "Head");
    CHECK(last["alerts"].toArray().contains("turnDegS"));
    CHECK(std::abs(peak(jump, "turnDegS") - 1980) < 1);
    CHECK(jump["alertFrames"] == 1);
    CHECK(jump["peaks"].toObject()["turnDegS"].toObject()["frame"] == 11);
    auto summary = execute(s, {{"command", "motion.quality"}, {"summary", true}});
    CHECK(!summary.contains("frames") && summary["peaks"] == jump["peaks"]);
    int calls = 0;
    CHECK(motionQuality(s, false, [&](int i, int n) {
              CHECK(n == 12 && i == calls++);
              return i < 2;
          }).empty());
    CHECK(calls == 3 && execute(s, scan) == jump);
}
void checkHip(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    auto legacy = motionData(s.motion);
    legacy.remove("hipShape");
    CHECK(readMotion(legacy).correctives[3] == 0);
    reject(s, {{"command", "motion.set"}, {"values", J{{"hipShape", 101}}}});
    execute(s, {{"command", "motion.set"}, {"values", J{{"hipShape", 100}}}});
    auto r = skeleton(s);
    Pose p;
    driveCorrectives(r, p);
    CHECK(p.shapeWeights[6] == 0 && p.shapeWeights[7] == 0);
    const V thigh = (r[KneeL] - r[ThighL]).normalized();
    p.rotations[ThighL] = QQuaternion::fromAxisAndAngle(thigh, 60);
    p.rotations[ThighR] = QQuaternion::fromAxisAndAngle(1, 0, 0, 35);
    driveCorrectives(r, p);
    CHECK(p.shapeWeights[6] == 0 && p.shapeWeights[7] == 0);
    p.rotations[ThighL] = QQuaternion::fromAxisAndAngle(1, 0, 0, -65);
    driveCorrectives(r, p);
    CHECK(p.shapeWeights[6] == 1 && p.shapeWeights[7] == 0);
    // Returning to the neutral position must release the shape.
    p.rotations[ThighL] = {};
    driveCorrectives(r, p);
    CHECK(p.shapeWeights[6] == 0);
}
void stableRun(Scene s) {
    const J create{{"command", "motion.create"}, {"clip", "run"}, {"stable", true}};
    reject(s, {{"command", "motion.create"}, {"clip", "walk"}, {"stable", true}});
    reject(s, {{"command", "motion.create"}, {"clip", "run"}, {"stable", 1}});
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    auto stride = s.motion.keys;
    execute(s, {{"command", "motion.rig"}, {"values", J{{"autoFit", true}, {"ground", true}}}});
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    const auto raw = motionQuality(s, true);
    execute(s, create);
    CHECK(s.motion.keys == stride && s.motion.footLock && s.motion.rig.autoFit);
    CHECK(s.motion.rig.adaptiveFeet && s.motion.rig.limits && s.motion.rig.twist);
    const auto stable = motionQuality(s, true);
    CHECK(stable["sampleCount"] == 240 && peak(stable, "slipMm") < 2);
    CHECK(peak(stable, "accelerationMps2") < peak(raw, "accelerationMps2"));
    for (auto key : {"kneeDriftPct", "elbowDriftPct"}) {
        CHECK(peak(stable, key) > 0 && peak(stable, key) < peak(raw, key));
        CHECK(!stable["peaks"].toObject()[key].toObject()["bone"].toString().isEmpty());
    }
    for (auto zone : {"knees", "hips", "elbows"}) {
        auto percent = [&](const J &report) {
            return report["regions"].toObject()[zone].toObject()["percent"].toDouble();
        };
        CHECK(percent(stable) < percent(raw));
    }
    const auto data = motionData(s.motion);
    execute(s, create);
    CHECK(motionData(s.motion) == data && motionData(readMotion(data)) == data);
    execute(s, {{"command", "motion.pivot"}, {"bone", "Shin.L"}, {"offset", A{0, 0, 5}}});
    auto pivots = s.motion.rig.pivots;
    execute(s, create);
    CHECK(s.motion.rig.pivots == pivots && s.motion.keys[KneeL] != stride[KneeL]);
}
void run(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    execute(s, {{"command", "motion.rig"},
                {"values", J{{"ground", true}, {"limits", true}, {"autoFit", true}, {"balance", 30}}}});
    execute(s, {{"command", "motion.seek"}, {"frame", 13}});
    reject(s, {{"command", "motion.preset"}, {"name", "bad"}});
    const auto before = execute(s, scan);
    CHECK(before["travel"] == "estimated" && before["points"].toInt() > 0);
    auto keys = s.motion.keys;
    execute(s, preset);
    auto applied = motionData(s.motion);
    CHECK(s.motion.keys == keys && s.motion.frame == 13 && !s.motion.rootMotion && s.motion.footLock);
    CHECK(s.motion.correctives[4] == 100);
    CHECK(s.motion.correctives[3] == 100 && readMotion(applied).correctives == s.motion.correctives);
    execute(s, preset);
    CHECK(motionData(s.motion) == applied);
    const auto after = motionQuality(s, true);
    CHECK(motionData(s.motion) == applied);
    CHECK(after["travel"] == "track" && after["distanceM"].toDouble() > 1);
    CHECK(after["sampleHz"] == 120 && after["sampleCount"] == 240 &&
          after["frames"].toArray().size() == 60);
    CHECK(after["rmsSlipMm"].isDouble() &&
          after["rmsSlipMm"].toDouble() < before["rmsSlipMm"].toDouble() * .35);
    CHECK(peak(after, "boneErrorMm") >= 0 && peak(after, "boneErrorMm") < .01);
    CHECK(peak(after, "penetrationMm") >= 0 && peak(after, "penetrationMm") < .01);
    CHECK(peak(after, "slipMm") >= 0 && peak(after, "slipMm") < 2);
    // Measure at the subframe cadence exported by the ground solver. An
    // apparently smooth set of integer keys can conceal a bounce at 30 Hz.
    CHECK(before["sampleHz"] == after["sampleHz"]);
    CHECK(peak(after, "accelerationMps2") > 0 && peak(after, "accelerationMps2") < 25);
    CHECK(peak(after, "accelerationMps2") < peak(before, "accelerationMps2") * .35);
    CHECK(peak(after, "turnDegS") < 950);
    CHECK(peak(after, "excursionMm") < 2);
    const auto frames = after["frames"].toArray();
    CHECK(frames[0].toObject()["support"] == "left" && frames[10].toObject()["support"] == "right");
    CHECK(frames[7].toObject()["support"] == "flight" && frames[7].toObject()["slipMm"].isNull());
    CHECK(frames.first().toObject().value("frameAccelerationMps2").isDouble());
    double sum = 0;
    int points = 0;
    for (auto entry : frames) {
        auto f = entry.toObject();
        int n = f["points"].toInt();
        CHECK(f["slipMm"].isDouble() == bool(n));
        points += n;
        sum += n * std::pow(f["slipMm"].toDouble(), 2);
    }
    CHECK(points > 0 && points == after["points"].toInt());
    CHECK(std::abs(after["rmsSlipMm"].toDouble() - std::sqrt(sum / points)) < 1.e-6);
    for (auto key : strainRegions) {
        auto stats = after["regions"].toObject()[key].toObject();
        CHECK(stats["samples"].toInt() > 0);
        CHECK(stats["compressed"].toInt() >= stats["collapsed"].toInt());
        CHECK(stats["percent"].toDouble() >= 0 && stats["percent"].toDouble() <= 100);
    }
    // The complete scan uses the same skinning and measures more triangles.
    auto fast = execute(s, scan);
    CHECK(fast["rmsSlipMm"] == after["rmsSlipMm"]);
    CHECK(fast["regions"].toObject()["hips"].toObject()["samples"].toInt() <
          after["regions"].toObject()["hips"].toObject()["samples"].toInt());
    execute(s, {{"command", "motion.set"}, {"values", J{{"hipShape", 0}, {"rootMotion", true}}}});
    const auto hipsOff = motionQuality(s, true);
    CHECK(after["regions"].toObject()["hips"].toObject()["percent"].toDouble() <
          hipsOff["regions"].toObject()["hips"].toObject()["percent"].toDouble());
    CHECK(hipsOff["rmsSlipMm"] == after["rmsSlipMm"]);
    execute(s, preset);
    CHECK(s.motion.rootMotion);
}
} // namespace
int main() {
    try {
        Scene empty;
        reject(empty, scan);
        for (const auto profile : {"male", "female"}) {
            Scene s;
            execute(s, {{"command", "anatomy.create"}, {"profile", profile}});
            checkHip(s);
            run(s);
            stableRun(s);
            if (QString(profile) == "male")
                loopSeam(s);
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
