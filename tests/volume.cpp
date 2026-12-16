#include "volume.h"
#include "anatomy.h"
#include "polish.h"
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Volume line %1").arg(__LINE__))
int main() {
    try {
        Mesh sphere = primitive("sculpt_sphere");
        sphere.update();
        auto c = curvature(sphere);
        CHECK(std::abs(c[39 * 160 + 40] - 2) < .1);
        auto cut = sectionXZ(sphere, 0);
        CHECK(!cut.empty() && sectionXZ(sphere, 2).empty());
        for (auto l : cut)
            CHECK(std::abs(std::hypot(l.x1(), l.y1()) - .5) < .001);
        for (QString profile : {"male", "female"}) {
            Scene s;
            execute(s, {{"command", "anatomy.create"}, {"profile", profile}});
            auto old = bodyStudy(s);
            auto sec = execute(s, {{"command", "anatomy.section"}, {"heightMm", 1450}});
            CHECK(sec["widthMm"].toDouble() > 0 && sec["depthMm"].toDouble() > 0);
            J args{{"command", "anatomy.volume"}, {"strength", 40}};
            Scene candidate;
            auto r = volumeBody(s, args, &candidate);
            CHECK(!r["applied"].toBool() && bodyStudy(s).active().points == old.active().points);
            CHECK(r["before"].toObject()["angles"].toArray().size() == 8);
            auto poses = r["after"].toObject()["neckPoses"].toArray();
            CHECK(poses.size() == 6);
            for (auto pose : poses)
                CHECK(pose.toObject()["atRisk"] == 0);
            CHECK(std::abs(r["driftMl"].toDouble()) < .05 &&
                  candidate.active().faces == old.active().faces);
            auto mask = bodyMask(old.active(), 0, "neckBase");
            for (int i = 0; i < mask.size(); ++i)
                if (!mask[i])
                    CHECK(candidate.active().points[i] == old.active().points[i]);
            args["preview"] = false;
            auto result = execute(s, args);
            CHECK(result["applied"] == r["accepted"]);
            CHECK(bodyStudy(s).active().points ==
                  (r["accepted"].toBool() ? candidate : old).active().points);
            auto smooth =
                execute(s, {{"command", "anatomy.volume"}, {"region", "neck"}, {"preview", false}});
            CHECK(smooth["fusionMl"].toDouble() == 0 && std::abs(smooth["driftMl"].toDouble()) < .05);
            CHECK(smooth["applied"].toBool() && currentMaster(s));
            for (auto bad : {J{{"strength", 0}}, J{{"iterations", 9}}, J{{"preview", 1}},
                             J{{"region", "head"}, {"fuse", true}}, J{{"region", "?"}}}) {
                bool rejected = false;
                try {
                    volumeBody(s, bad);
                } catch (const std::exception &) {
                    rejected = true;
                }
                CHECK(rejected);
            }
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
