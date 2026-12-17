#include "osteology.h"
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
int main() {
    try {
        for (QString profile : {"male", "female"}) {
            Scene s;
            execute(s, {{"command", "atelier.create"}, {"profile", profile}, {"style", "astral"}});
            execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
            checkLimits(s);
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
