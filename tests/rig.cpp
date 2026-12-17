#include "osteology.h"
#include <numeric>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Rig line %1").arg(__LINE__))
int main() {
    try {
        for (QString profile : {"male", "female"}) {
            Scene s;
            execute(s, {{"command", "atelier.create"}, {"profile", profile}, {"style", "astral"}});
            execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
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
