#include "plates.h"
#include "identity.h"
#include "motion.h"
#include "topology.h"
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Fitting line %1").arg(__LINE__))
static void reject(Scene &s, J args) {
    args["command"] = "intelligence.refine";
    auto old = s;
    try {
        execute(s, args);
    } catch (std::runtime_error &) {
        CHECK(s.anatomy.rest == old.anatomy.rest && s.anatomy.evaluated == old.anatomy.evaluated);
        return;
    }
    CHECK(false);
}
static Scene example() {
    Scene s;
    for (auto &key : plateNames)
        s.refs[key].image = plate(key == "side");
    execute(s, {{"command", "anatomy.create"}, {"profile", "male"}});
    execute(s, {{"command", "identity.create"}});
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    return s;
}
int main() {
    try {
        Scene empty;
        reject(empty, {});
        auto s = example();
        for (auto v : A{0, -1, 7, .5, "2"})
            reject(s, {{"iterations", v}});
        reject(s, {{"region", "head"}});
        reject(s, {{"preview", 1}});
        reject(s, {{"strength", 110}});
        reject(s, {{"top", true}});
        auto malformed = s;
        malformed.refs["side"].image.fill(Qt::white);
        reject(malformed, {});
        malformed = s;
        malformed.meshes[0].points[0].setX(.4);
        reject(malformed, {});
        auto start = s;
        J cmd{{"command", "intelligence.refine"},
              {"iterations", 2},
              {"region", "legs"},
              {"preview", true}};
        auto dry = execute(s, cmd);
        CHECK(!dry["applied"].toBool() && s.anatomy.rest == start.anatomy.rest);
        CHECK(!dry["steps"].toArray().isEmpty());
        cmd["preview"] = false;
        auto r = execute(s, cmd);
        CHECK(r["applied"].toBool() && r["after"] == dry["after"]);
        CHECK(r["after"] == compareViews(s, false, true).report);
        CHECK(motionReady(s) && motionData(start.motion) == motionData(s.motion));
        CHECK(s.anatomy.params == start.anatomy.params && s.anatomy.identity == start.anatomy.identity);
        CHECK(s.meshes[0].faces == start.meshes[0].faces);
        CHECK(s.anatomy.rest[0] != start.anatomy.rest[0]);
        for (int i = 0; i < s.meshes[0].points.size(); i++)
            if (start.meshes[0].points[i].y() > 1.12f)
                CHECK(start.anatomy.rest[0][i] == s.anatomy.rest[0][i]);
        for (auto key : plateNames) {
            auto score = [&](QString stage) {
                return r[stage].toObject()["views"].toObject()[key].toObject()["iou"].toDouble();
            };
            CHECK(score("before") <= score("after"));
        }
        History history;
        history.record(start, s, "Ajuste");
        history.step(s, -1);
        CHECK(s.anatomy.rest == start.anatomy.rest);
        history.step(s, 1);
        CHECK(currentMaster(s));
        QTemporaryDir dir;
        QString path = dir.filePath("refined.dgen");
        save(s, path, {});
        auto restored = load(path);
        CHECK(restored.anatomy.rest == s.anatomy.rest && motionReady(restored));
        execute(restored, {{"command", "identity.expression"}, {"name", "happy"}});
        CHECK(restored.anatomy.rest[0] == s.anatomy.rest[0]);
        CHECK(topologyStats(restored.meshes[0])["nonManifold"] == 0);
        return 0;
    } catch (std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
