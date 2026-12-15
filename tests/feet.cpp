#include "feet.h"
#include "handvolume.h"
#include "anatomy.h"
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Feet line %1").arg(__LINE__))
int main() {
    try {
        for (auto profile : {"male", "female"}) {
            Scene s;
            execute(s, {{"command", "anatomy.create"}, {"profile", profile}});
            auto original = s.anatomy.rest;
            auto rig = skeleton(s);
            for (bool left : {false, true}) {
                auto f = footFrame(rig, left, 0);
                CHECK((f.center.x() > 0) == left && f.span > .2f && f.span < .5f);
                CHECK((f.orientation * V(0, 0, 1) - V(0, 1, 0)).length() < .0001);
                auto study = bodyStudy(s);
                auto &mesh = study.active();
                for (auto zone : footZones) {
                    auto mask = footMask(mesh, 0, zone, left, false);
                    CHECK(*std::max_element(mask.begin(), mask.end()) > .25);
                    for (int i = 0; i < mask.size(); i++)
                        if (mask[i])
                            CHECK((mesh.points[i].x() > 0) == left && mesh.points[i].y() < .22);
                }
                auto volume = handVolume(study, left, 0, true);
                CHECK(volume.length > 150 && volume.length < 400);
                for (float pct : {.15f, .42f, .67f, .88f}) {
                    auto cut = volume.active.section(volume.length * pct);
                    CHECK(!cut.lines.empty() && cut.bounds.width() > 10 && cut.bounds.height() > 5);
                    CHECK(cut.bounds == volume.rest.section(volume.length * pct).bounds);
                }
                // The other foot uses its own neutral heel, even when this pose
                // bends the ankle. Switching sides must reproduce the same plot.
                auto bent = handVolume(study, left, 6, true);
                auto reverse = handVolume(study, !left, 6, true);
                CHECK(bent.opposite.points == reverse.active.points);
                for (auto test : legTests) {
                    J cmd{{"command", "anatomy.footCheck"},
                          {"side", left ? "left" : "right"},
                          {"pose", test}};
                    auto report = execute(s, cmd);
                    CHECK(!report["applied"].toBool() && report["pose"] == test &&
                          report["crossings"].isDouble());
                    if (!report["crossings"].toInt()) {
                        cmd["command"] = "anatomy.footRepair";
                        CHECK(!execute(s, cmd)["applied"].toBool());
                    }
                }
            }
            CHECK(original == s.anatomy.rest);
        }
        std::cout << "OK Foot cameras, masks, sections and pose checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
