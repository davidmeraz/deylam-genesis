#include "appearance/identity.h"
#include "../support/plates.h"
#include "animation/motion.h"
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Body line %1").arg(__LINE__))
int main() {
    try {
        QTemporaryDir dir;
        auto path = dir.filePath("sheet.png");
        CHECK(headSheet().save(path));
        for (QString profile : {"female", "male"}) {
            Scene s;
            execute(s, {{"command", "anatomy.create"}, {"profile", profile}});
            auto plain = bodyStudy(s);
            CHECK(plain.meshes.size() == 1 && currentMaster(plain));
            CHECK(plain.active().points != s.active().points);
            execute(s, {{"command", "identity.create"}});
            execute(
                s, {{"command", "identity.set"}, {"values", J{{"nosePlane", 86}, {"skullWidth", -60}}}});
            execute(s, {{"command", "strands.create"}, {"style", "short"}});
            execute(s, {{"command", "atelier.create"}, {"style", "astral"}});
            execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
            s.meshes.last().visible = false;
            auto hair = s.anatomy.hair;
            auto identity = s.anatomy.identity;
            auto count = s.meshes.size();
            CHECK(bodyStudy(s).meshes.first().points == plain.active().points);
            execute(s, {{"command", "anatomy.set"}, {"values", J{{"height", 185}, {"waist", 86}}}});
            auto before = bodyStudy(s);
            auto original = s.anatomy.rest.first();
            auto center = trace(before, {0, 1.17f, 1}, {0, 0, -1});
            CHECK(center.object == 0);
            auto result = execute(s, {{"command", "anatomy.sculpt"},
                                      {"brush", "inflate"},
                                      {"center", arr(center.point)},
                                      {"radius", .1},
                                      {"strength", .2},
                                      {"symmetry", true}});
            CHECK(result["modified"].toInt() > 0 && currentMaster(s) && motionReady(s));
            CHECK(s.anatomy.rest.first() != original && s.meshes.size() == count);
            CHECK(s.anatomy.identity == identity && s.anatomy.hair == hair && !s.meshes.last().visible);
            auto after = bodyStudy(s);
            CHECK(after.active().points != before.active().points);
            auto file = dir.filePath(profile + ".dgen");
            save(s, file, {});
            auto opened = load(file);
            CHECK(currentMaster(opened) && bodyStudy(opened).active().points == after.active().points);
            execute(opened, {{"command", "identity.set"}, {"values", J{{"useSculptedHead", true}}}});
            CHECK(opened.meshes.first().points == after.active().points);
            auto nose = trace(after, {0, 1.68f, 1}, {0, 0, -1});
            CHECK(nose.object == 0);
            execute(opened, {{"command", "anatomy.sculpt"},
                             {"brush", "inflate"},
                             {"center", arr(nose.point)},
                             {"radius", .025},
                             {"strength", .1},
                             {"symmetry", true}});
            CHECK(opened.meshes.first().points != after.active().points &&
                  opened.meshes.first().points == bodyStudy(opened).active().points &&
                  motionReady(opened) && opened.anatomy.hair == hair);
            execute(s, {{"command", "intelligence.headSheet"}, {"path", path}});
            auto report = execute(s, {{"command", "intelligence.compare"}, {"body", true}});
            CHECK(report["references"] == "head" && report["posed"].toBool());
            CHECK(report["views"].toObject().contains("top"));
            auto front = dir.filePath("front.png"), side = dir.filePath("side.png");
            CHECK(plate().save(front) && plate(true).save(side));
            execute(s, {{"command", "intelligence.load"},
                        {"body", true},
                        {"front", front},
                        {"side", side},
                        {"back", front}});
            CHECK(s.refs.size() == 7 && bodyReferencePrefix(s) == "body_");
            s.refs["top"] = s.refs.value("head_top");
            CHECK(!compareBody(s, true).images.contains("top"));
            s.refs["body_top"] = s.refs.value("head_top");
            CHECK(compareBody(s, true).images.contains("top"));
            s.refs.remove("body_top");
            auto rest = s.anatomy.rest;
            auto fit = execute(s, {{"command", "intelligence.refine"},
                                   {"body", true},
                                   {"iterations", 1},
                                   {"preview", true}});
            CHECK(fit["before"].toObject()["references"] == "body" && s.anatomy.rest == rest);
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << std::endl;
        return 1;
    }
}
