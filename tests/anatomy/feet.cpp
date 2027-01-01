#include "anatomy/feet.h"
#include "anatomy/handvolume.h"
#include "anatomy/anatomy.h"
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Feet line %1").arg(__LINE__))
int main() {
    try {
        QImage sheet(240, 160, QImage::Format_ARGB32);
        sheet.fill(Qt::transparent);
        auto draw = [&](QRect box) {
            for (int y = box.top(); y <= box.bottom(); ++y)
                for (int x = box.left(); x <= box.right(); ++x)
                    sheet.setPixelColor(x, y, Qt::white);
            sheet.setPixelColor(box.topLeft(), Qt::red);
        };
        draw({15, 5, 30, 60});
        draw({65, 5, 70, 60});
        draw({150, 5, 82, 60});
        draw({52, 78, 35, 76});
        draw({135, 78, 37, 76});
        auto ref = footPlates(sheet);
        CHECK(ref.views.size() == 4 && ref.front.width() == 30);
        CHECK(ref.front.pixelColor(29, 0) == Qt::red);
        CHECK(ref.views[0].pixelColor(0, 75) == Qt::red && ref.views[0].width() == 35);
        CHECK(ref.views[1].pixelColor(0, 0) == Qt::red && ref.views[1].width() == 37);
        CHECK(ref.views[2].pixelColor(0, 0) == Qt::red && ref.views[2].width() == 70);
        CHECK(ref.views[3].pixelColor(81, 0) == Qt::red);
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
