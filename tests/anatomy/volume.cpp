#include "anatomy/volume.h"
#include "anatomy/anatomy.h"
#include "anatomy/polish.h"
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
            {
                Scene face = s;
                execute(face, {{"command", "identity.create"}});
                execute(face, {{"command", "identity.set"}, {"values", J{{"useSculptedHead", true}}}});
                execute(face, {{"command", "anatomy.set"}, {"values", J{{"heads", 7.6}}}});
                J cmd{{"command", "anatomy.volume"},
                      {"region", "jaw"},
                      {"fuse", true},
                      {"strength", 45},
                      {"jawAngle", 80},
                      {"chinTaper", 65},
                      {"underChin", 82}};
                auto original = bodyStudy(face).active();
                auto mask = bodyMask(original, 0, "jaw");
                Scene trial;
                auto report = volumeBody(face, cmd, &trial);
                CHECK(report["accepted"].toBool() && !report["applied"].toBool());
                CHECK(bodyStudy(face).active().points == original.points);
                CHECK(trial.active().points != original.points &&
                      trial.active().faces == original.faces);
                CHECK(report["after"].toObject()["neckPoses"].toArray().size() == 6 &&
                      std::abs(report["driftMl"].toDouble()) < .05);
                for (int i = 0; i < mask.size(); ++i)
                    if (!mask[i])
                        CHECK(trial.active().points[i] == original.points[i]);
                cmd["preview"] = false;
                CHECK(execute(face, cmd)["applied"].toBool());
                CHECK(characterPreview(face).meshes.first().points == trial.active().points);
            }
            {
                auto profileCut = execute(s, {{"command", "anatomy.section"}, {"offsetMm", 0}});
                CHECK(profileCut["submentalDepthMm"].isDouble() &&
                      !profileCut["segmentsMm"].toArray().empty());
                J op{{"command", "anatomy.volume"}, {"region", "jaw"}, {"separate", true}};
                Scene copy = s, preview;
                auto report = volumeBody(copy, op, &preview);
                CHECK(report["accepted"].toBool() && !report["applied"].toBool());
                CHECK(report["before"].toObject()["submentalDepthMm"] == profileCut["submentalDepthMm"]);
                CHECK(report["after"].toObject()["submentalDepthMm"].toDouble() >
                      profileCut["submentalDepthMm"].toDouble());
                CHECK(report["after"].toObject()["neckPoses"].toArray().size() == 6);
                CHECK(bodyStudy(copy).active().points == old.active().points);
                CHECK(preview.active().faces == old.active().faces);
                const auto scale = s.anatomy.height / 1.8f;
                for (int i = 0; i < old.active().points.size(); ++i) {
                    auto p = old.active().points[i] / scale;
                    if (p.z() > .100f || p.y() < 1.45f || p.y() > 1.65f || p.z() < -.04f)
                        CHECK(preview.active().points[i] == old.active().points[i]);
                }
                op["preview"] = false;
                CHECK(execute(copy, op)["applied"].toBool());
                CHECK(bodyStudy(copy).active().points == preview.active().points);
            }
            {
                J op{{"command", "anatomy.volume"}, {"region", "chin"}, {"fuse", true}};
                Scene copy = s, candidate;
                const auto &base = old.active();
                const auto mask = bodyMask(base, 0, "chin");
                auto report = volumeBody(copy, op, &candidate);
                CHECK(report["accepted"].toBool() && !report["applied"].toBool());
                CHECK(bodyStudy(copy).active().points == base.points);
                CHECK(candidate.active().points != base.points &&
                      candidate.active().faces == base.faces);
                CHECK(report["after"].toObject()["neckPoses"].toArray().size() == 6);
                CHECK(std::abs(report["driftMl"].toDouble()) < .05);
                const auto &a = old.anatomy;
                float unit = a.params["height"].toDouble() * .01 / a.params["heads"].toDouble() / 225;
                V origin = bodyLandmark(a, {0, 1800, 0}) - V(0, 225 * unit, 0);
                for (int i = 0; i < mask.size(); ++i) {
                    auto p = (base.points[i] - origin) / unit;
                    if (!mask[i] || p.y() > 33 || p.y() < -26 || p.z() < 55 || std::abs(p.x()) > 36)
                        CHECK(candidate.active().points[i] == base.points[i]);
                }
                op["preview"] = false;
                CHECK(execute(copy, op)["applied"].toBool());
                CHECK(bodyStudy(copy).active().points == candidate.active().points);

                op["preview"] = true;
                for (auto key : {"chinProjection", "chinHeight", "chinRoundness", "chinDefinition"}) {
                    op[key] = -60;
                    Scene alternate;
                    volumeBody(s, op, &alternate);
                    CHECK(alternate.active().points != candidate.active().points);
                    op.remove(key);
                }
            }
            {
                J op{{"command", "anatomy.volume"}, {"region", "headNeck"}, {"fuse", true}};
                Scene copy = s, candidate;
                const auto &base = old.active();
                auto report = volumeBody(copy, op, &candidate);
                CHECK(report["accepted"].toBool() && !report["applied"].toBool());
                CHECK(bodyStudy(copy).active().points == base.points);
                CHECK(candidate.active().faces == base.faces);
                auto before = report["before"].toObject(), after = report["after"].toObject();
                CHECK(after["neckPoses"].toArray().size() == 6);
                CHECK(std::abs(report["driftMl"].toDouble()) < .05);
                for (bool cheeks : {false, true}) {
                    auto key = cheeks ? "cheekWidthMm" : "jawWidthMm";
                    CHECK(before[key].isDouble() && after[key].isDouble());
                    CHECK(before[key] == faceSection(base, old.anatomy, cheeks).widthMm());
                    CHECK(cheeks ? after[key].toDouble() > before[key].toDouble()
                                 : after[key].toDouble() < before[key].toDouble());
                }
                const auto &a = old.anatomy;
                float unit = a.params["height"].toDouble() * .01 / a.params["heads"].toDouble() / 225;
                V origin = bodyLandmark(a, {0, 1800, 0}) - V(0, 225 * unit, 0);
                for (int i = 0; i < base.points.size(); ++i) {
                    auto p = (base.points[i] - origin) / unit;
                    if (p.y() >= 81 || p.y() <= -5 || p.z() <= 14 || p.z() >= 119 ||
                        std::abs(p.x()) <= 17)
                        CHECK(candidate.active().points[i] == base.points[i]);
                }
                for (auto key : {"jawBlend", "jawUnderside", "cheekProjection", "cheekPlane"}) {
                    op[key] = -50;
                    Scene alternate;
                    volumeBody(copy, op, &alternate);
                    CHECK(alternate.active().points != candidate.active().points);
                    op.remove(key);
                }
                op["preview"] = false;
                CHECK(execute(copy, op)["applied"].toBool());
                CHECK(bodyStudy(copy).active().points == candidate.active().points);
            }
            {
                J op{{"command", "anatomy.volume"},
                     {"region", "jaw"},
                     {"structure", true},
                     {"jawShadow", 58}};
                Scene copy = s, candidate;
                const auto &base = old.active();
                auto fields = jawLayerMap(base, old.anatomy);
                CHECK(fields.size() == base.points.size());
                auto report = volumeBody(copy, op, &candidate);
                CHECK(report["accepted"].toBool() && !report["applied"].toBool());
                CHECK(copy.celestial == s.celestial && bodyStudy(copy).active().points == base.points);
                const auto after = report["after"].toObject();
                CHECK(after["neckPoses"].toArray().size() == 6 && after["jawWidthMm"].isDouble() &&
                      after["submentalDepthMm"].isDouble());
                CHECK(candidate.active().faces == base.faces &&
                      std::abs(report["driftMl"].toDouble()) < .05);
                JawLayers peak{};
                for (int i = 0; i < fields.size(); ++i) {
                    const auto &layer = fields.at(i);
                    for (size_t k = 0; k < layer.size(); ++k) {
                        CHECK(layer[k] >= 0 && layer[k] <= 1);
                        peak[k] = std::max(peak[k], layer[k]);
                    }
                    if (std::abs(base.points[i].x() - old.anatomy.origin.x()) < .002f)
                        CHECK(layer == JawLayers{});
                    if (layer == JawLayers{})
                        CHECK(candidate.active().points[i] == base.points[i]);
                }
                for (int k = 0; k < jawControls.size(); ++k) {
                    CHECK(peak[k] > .01f);
                    op[jawControls[k]] = -60;
                    Scene other;
                    volumeBody(copy, op, &other);
                    CHECK(other.active().points != candidate.active().points);
                    op.remove(jawControls[k]);
                }
                op["preview"] = false;
                CHECK(execute(copy, op)["applied"].toBool());
                CHECK(copy.celestial["jawShadow"] == 58 &&
                      bodyStudy(copy).active().points == candidate.active().points);
            }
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
            for (auto bad : {J{{"strength", 0}},
                             J{{"iterations", 9}},
                             J{{"preview", 1}},
                             J{{"region", "head"}, {"fuse", true}},
                             J{{"region", "?"}},
                             J{{"region", "headNeck"}, {"fuse", true}, {"jawBlend", 101}},
                             J{{"region", "headNeck"}, {"fuse", true}, {"cheekPlane", -101}},
                             J{{"region", "headNeck"}, {"cheekProjection", 20}},
                             J{{"region", "jaw"}, {"fuse", true}, {"jawUnderside", 12}},
                             J{{"region", "chin"}, {"chinHeight", 15}},
                             J{{"region", "chin"}, {"fuse", true}, {"chinProjection", -101}},
                             J{{"region", "chin"}, {"fuse", true}, {"chinDefinition", 101}},
                             J{{"region", "chin"}, {"fuse", true}, {"chinRoundness", "high"}},
                             J{{"region", "chin"}, {"fuse", true}, {"separate", true}},
                             J{{"region", "jaw"}, {"structure", true}, {"separate", true}},
                             J{{"region", "jaw"}, {"structure", true}, {"fuse", true}},
                             J{{"region", "neck"}, {"structure", true}},
                             J{{"region", "jaw"}, {"masseter", 50}},
                             J{{"region", "jaw"}, {"structure", true}, {"neckClearance", -101}},
                             J{{"region", "jaw"}, {"structure", true}, {"jawThickness", 101}},
                             J{{"region", "jaw"}, {"structure", true}, {"jawShadow", -1}},
                             J{{"region", "jaw"}, {"jawEdge", 10}},
                             J{{"region", "jaw"}, {"separate", true}, {"fuse", true}},
                             J{{"region", "jaw"}, {"separate", true}, {"throat", 101}},
                             J{{"region", "jaw"}, {"muscle", 40}},
                             J{{"region", "neck"}, {"separate", true}},
                             J{{"region", "jaw"}, {"fuse", true}, {"chinTaper", 101}},
                             J{{"region", "jaw"}, {"fuse", true}, {"underChin", -1}}}) {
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
