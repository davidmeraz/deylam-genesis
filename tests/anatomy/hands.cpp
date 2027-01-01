#include "anatomy/handcomparison.h"
#include "anatomy/anatomy.h"
#include "anatomy/master.h"
#include "anatomy/handvolume.h"
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Hands line %1").arg(__LINE__))
int main() {
    try {
        HandVolume::Surface testSurface;
        testSurface.points = {{-4, 0, 1}, {4, 0, 1}, {4, 10, -1}, {-4, 10, -1}};
        testSurface.triangles = {{0, 1, 2}, {0, 2, 3}};
        auto cut = testSurface.section(5);
        CHECK(cut.lines.size() == 2 && cut.bounds.width() == 8 && cut.bounds.height() == 0);
        CHECK(testSurface.section(12).lines.empty());
        QImage sheet(200, 96, QImage::Format_ARGB32);
        sheet.fill(Qt::black);
        for (int i = 0; i < 4; ++i)
            for (int x = 0; x < 30 - i * 4; ++x)
                sheet.setPixelColor(7 + 50 * i + x, 40, Qt::white);
        auto plates = handPlates(sheet);
        CHECK(plates.size() == 4);
        for (int i = 0; i < 4; i++)
            CHECK(plates[i].width() == 30 - i * 4 && plates[i].height() == 96);
        bool repaired = false;
        for (auto profile : {"male", "female"}) {
            Scene s;
            execute(s, {{"command", "anatomy.create"}, {"profile", profile}});
            auto rig = skeleton(s);
            for (bool left : {true, false}) {
                auto back = handFrame(rig, left, 0), palm = handFrame(rig, left, 1);
                CHECK(back.span > .15f && back.span < .45f);
                CHECK((back.orientation * V(0, 0, 1) + palm.orientation * V(0, 0, 1)).length() < .001f);
                CHECK((back.center.x() > 0) == left);
            }
            J cmd{{"command", "anatomy.handCheck"}, {"side", "left"}};
            auto start = s.anatomy.rest;
            auto clean = execute(s, cmd);
            for (QString side : {"left", "right"}) {
                auto pinch =
                    execute(s, {{"command", "anatomy.handCheck"}, {"side", side}, {"pose", "pinch"}});
                CHECK(pinch.contains("padGapMm") && pinch["padGapMm"].toDouble() < 4);
            }
            CHECK(!clean.contains("padGapMm"));
            CHECK(s.anatomy.rest == start);
            auto study = bodyStudy(s);
            for (bool left : {false, true}) {
                auto volume = handVolume(study, left, 0);
                CHECK(volume.length > 110 && volume.length < 260);
                CHECK(volume.indices.size() == study.active().points.size());
                for (const auto &camera : volume.cameras) {
                    auto dir = camera.orientation * V(0, 0, 1);
                    CHECK(camera.span > 0 && qAbs(dir.length() - 1) < 1e-5);
                }
                CHECK(V::dotProduct(volume.cameras[2].orientation * V(0, 0, 1), volume.reach) > .999f);
                auto level = volume.length * .32f;
                auto section = volume.active.section(level);
                CHECK(!section.lines.empty() && section.bounds.width() > 30 &&
                      section.bounds.height() > 8);
                CHECK(section.lines == volume.rest.section(level).lines);
                auto mirrored = volume.opposite.section(level);
                CHECK(qAbs(mirrored.bounds.width() - section.bounds.width()) < .25);
                CHECK(qAbs(mirrored.bounds.left() - section.bounds.left()) < .25);
                for (const auto &line : section.lines) {
                    auto world = volume.world(line.p1(), level);
                    CHECK(qAbs(1000 * V::dotProduct(world - volume.wrist, volume.reach) - level) <
                          .001f);
                }
                auto posed = handVolume(study, left, armTests.indexOf("grip"));
                CHECK(posed.active.section(volume.length * .75f).lines !=
                      posed.rest.section(volume.length * .75f).lines);
                auto flex = handVolume(study, left, armTests.indexOf("wristFlex"));
                CHECK(V::dotProduct(flex.reach, volume.reach) < .95f);
                CHECK(!flex.active.section(level).lines.empty());
            }
            std::array<Reference, 4> refs;
            for (auto &r : refs) {
                r.image = QImage(110, 256, QImage::Format_ARGB32);
                r.image.fill(QColor("#efbe91"));
            }
            auto comparison = compareHand(study, true, 0, refs);
            CHECK(comparison.images.size() == 4);
            auto scores = comparison.report["views"].toObject();
            for (auto key : handViews) {
                auto row = scores[key].toObject();
                int both = row["intersection"].toInt(), total = row["union"].toInt();
                CHECK(both > 0 && total > both);
                CHECK(row["iou"].toDouble() == qRound(1000. * both / total) / 10.);
                CHECK(total == both + row["modelOnly"].toInt() + row["referenceOnly"].toInt());
            }
            refs[0].x = .33f;
            refs[1].opacity = 0;
            auto shifted = compareHand(study, true, 0, refs);
            CHECK(comparison.images["dorsal"] != shifted.images["dorsal"]);
            CHECK(comparison.images["palm"] == shifted.images["palm"]);
            auto grip = compareHand(study, true, armTests.indexOf("grip"), refs);
            CHECK(grip.images["thumb"] != shifted.images["thumb"]);
            refs[1].image.fill(Qt::transparent);
            auto blank = compareHand(study, false, 0, refs);
            CHECK(!blank.images.contains("palm") && blank.images.contains("dorsal"));
            CHECK(blank.report["side"] == "right" && s.anatomy.rest == start);
            auto old = study.active();
            auto &mesh = study.active();
            const auto &map = fingerMap(mesh);
            auto weights = handMask(mesh, 0, "index", false, false);
            bool found = false;
            for (int i = 0; i < map.size(); ++i)
                if (weights[i]) {
                    CHECK(map[i].digit == 6);
                    found = true;
                }
            CHECK(found);
            auto both = handMask(mesh, 0, "little", false, true);
            for (int i = 0; i < map.size(); ++i)
                if (both[i])
                    CHECK(map[i].digit == 4 || map[i].digit == 9);
            auto direction = (rig[fingerJoint(1, 2)] - rig[fingerJoint(2, 2)]).normalized();
            for (int i = 0; i < map.size(); ++i)
                if (map[i].digit == 2)
                    mesh.points[i] += direction * (.00035f * std::max(0.f, map[i].along - 1));
            mesh.update();
            for (int k = 0; k < 10; ++k) {
                applyBodyStroke(s, old, mesh);
            }
            auto before = execute(s, cmd);
            CHECK(before["crossings"].toInt() > clean["crossings"].toInt());
            CHECK(!before["markers"].toArray().empty());
            auto damaged = s.anatomy.rest;
            cmd["command"] = "anatomy.handRepair";
            auto fixed = execute(s, cmd);
            if (fixed["applied"].toBool()) {
                repaired = true;
                CHECK(fixed["crossings"].toInt() < before["crossings"].toInt());
                for (int i = 0; i < old.points.size(); ++i)
                    if (old.points[i].x() < .4)
                        CHECK(damaged[0][i] == s.anatomy.rest[0][i]);
            } else
                CHECK(s.anatomy.rest == damaged);
            bool rejected = false;
            cmd["pose"] = "invalid";
            try {
                execute(s, cmd);
            } catch (std::exception &) {
                rejected = true;
            }
            CHECK(rejected);
        }
        CHECK(repaired);
        std::cout << "OK Hand plates, frames and local repair guard\n";
    } catch (std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
