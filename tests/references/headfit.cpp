#include "../support/plates.h"
#include "appearance/identity.h"
#include "appearance/strands.h"
#include "animation/motion.h"
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Head fitting line %1").arg(__LINE__))
int main() {
    try {
        QTemporaryDir dir;
        QString path = dir.filePath("sheet.png");
        CHECK(headSheet().save(path));
        Scene s;
        execute(s, {{"command", "identity.create"}, {"profile", "male"}});
        execute(s, {{"command", "strands.create"}, {"style", "short"}});
        execute(s, {{"command", "identity.set"}, {"values", J{{"skullWidth", 80}, {"skullDepth", 60}}}});
        execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
        s.refs["front"].image = plate();
        auto before = s;
        J loadSheet{{"command", "intelligence.headSheet"}, {"path", path}};
        CHECK(execute(s, loadSheet)["views"] == 4);
        CHECK(s.refs.size() == 5 && s.refs["front"].image == before.refs["front"].image);
        CHECK(s.refs["head_side"].image == headSheet().copy(0, 440, 420, 440));
        auto broken = headSheet();
        {
            QPainter p(&broken);
            p.fillRect(420, 440, 420, 440, Qt::white);
        }
        CHECK(broken.save(path));
        bool failed = false;
        try {
            execute(s, loadSheet);
        } catch (std::exception &) {
            failed = true;
        }
        CHECK(failed && s.refs["head_top"].image == headSheet().copy(420, 440, 420, 440));
        auto score = compareHead(s, true);
        CHECK(score.images.contains("top"));
        auto without = s;
        without.refs["top"] = without.refs.take("head_top");
        CHECK(!compareHead(without, true).images.contains("top"));
        auto hidden = s;
        for (auto &mesh : hidden.meshes)
            if (mesh.name.startsWith("Hair."))
                mesh.visible = false;
        CHECK(compareHead(hidden, true).report == score.report);
        CHECK(s.meshes.last().visible && currentMaster(s));
        CHECK(execute(s, {{"command", "intelligence.compare"}, {"head", true}}) == score.report);
        J refine{{"command", "intelligence.refine"},
                 {"region", "head"},
                 {"iterations", 4},
                 {"strength", 100},
                 {"preview", true}};
        auto dry = execute(s, refine);
        CHECK(dry["before"] == score.report && !dry["applied"].toBool() &&
              s.anatomy.evaluated == before.anatomy.evaluated);
        refine["preview"] = false;
        auto out = execute(s, refine);
        CHECK(out["applied"].toBool() && out["after"] == dry["after"] &&
              out["after"] == compareHead(s, true).report);
        for (auto key : plateNames) {
            auto value = [&](QString phase) {
                return out[phase].toObject()["views"].toObject()[key].toObject()["headIoU"].toDouble();
            };
            CHECK(value("after") >= value("before"));
        }
        CHECK(s.anatomy.rest[0] == before.anatomy.rest[0] && s.anatomy.hair == before.anatomy.hair &&
              motionReady(s));
        CHECK(motionData(s.motion) == motionData(before.motion));
        for (int i = 0; i < s.meshes[0].points.size(); i++)
            if (before.meshes[0].points[i].y() < 1.54f)
                CHECK(before.meshes[0].points[i] == s.meshes[0].points[i]);
        auto file = dir.filePath("head.dgen");
        save(s, file, {});
        auto opened = load(file);
        CHECK(opened.anatomy.evaluated == s.anatomy.evaluated &&
              compareHead(opened, true).report == out["after"]);
        auto p = s.anatomy.identity;
        execute(opened, {{"command", "identity.expression"}, {"name", "happy"}});
        CHECK(opened.anatomy.identity["skullWidth"] == p["skullWidth"]);
        execute(opened, {{"command", "identity.set"}, {"values", J{{"useSculptedHead", true}}}});
        CHECK(compareHead(opened, true).report.contains("views"));
        auto linked = opened.anatomy.evaluated;
        failed = false;
        try {
            execute(opened, refine);
        } catch (std::exception &) {
            failed = true;
        }
        CHECK(failed && opened.anatomy.evaluated == linked);
        return 0;
    } catch (std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
