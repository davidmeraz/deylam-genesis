#include "../support/plates.h"
#include "appearance/identity.h"
#include "animation/motion.h"
#include "anatomy/polish.h"
#include "modeling/topology.h"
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
static void fourViews() {
    Scene s;
    execute(s, {{"command", "anatomy.create"}, {"profile", "female"}});
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    for (auto key : {"UpperArm.L", "UpperArm.R"})
        execute(s, {{"command", "motion.key"},
                    {"bone", key},
                    {"frame", 0},
                    {"rotation", A{0, 0, QString(key).endsWith(".L") ? 41 : -41}}});
    // Project a known target with subtly thinner arms than the starting body.
    auto rig = skeleton(s);
    auto pose = sampleClip(rig, s.motion).first();
    const auto &m = s.meshes.first();
    auto skin = bindSkin(rig, m);
    for (auto key : plateNames) {
        QImage drawing(600, 600, QImage::Format_RGB32);
        drawing.fill(Qt::white);
        QPainter p(&drawing);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::black);
        QList<QPointF> projected;
        for (int i = 0; i < m.points.size(); i++) {
            V v;
            for (int k = 0; k < 4; k++)
                v += pose.skin[skin[i].joints[k]].map(m.points[i]) * (skin[i].weights[k] / 255.f);
            if (std::abs(v.x()) > .22f)
                v.setY(1.36f + .82f * (v.y() - 1.36f));
            float horizontal = key == "side" ? -v.z() : key == "back" ? -v.x() : v.x();
            projected.append(QPointF(300 + horizontal * 300, 550 - v.y() * 300));
        }
        for (auto &f : m.faces) {
            QPolygonF poly;
            for (int i : f)
                poly << projected[i];
            p.drawPolygon(poly);
        }
        p.end();
        s.refs[key].image = drawing;
    }
    QImage overhead(484, 200, QImage::Format_RGB32);
    overhead.fill(Qt::white);
    {
        QPainter p(&overhead);
        p.fillRect(31, 80, 422, 14, Qt::black);
    }
    s.refs["top"].image = overhead;
    execute(s, {{"command", "atelier.create"}, {"style", "academy"}});
    auto shoulderStudy = s;
    auto patch = bodyMask(s.meshes.first(), 0, "shoulders");
    auto fit = execute(shoulderStudy,
                       {{"command", "intelligence.refine"}, {"iterations", 1}, {"region", "shoulders"}});
    CHECK(fit["top"] == true && fit["applied"] == true);
    for (int i = 0; i < patch.size(); ++i)
        if (!patch[i])
            CHECK(shoulderStudy.anatomy.rest[0][i] == s.anatomy.rest[0][i]);
    auto noTop = s;
    auto res = execute(s, {{"command", "intelligence.refine"}, {"iterations", 1}});
    CHECK(res["top"] == true && res["applied"] == true);
    CHECK(s.anatomy.outfit == noTop.anatomy.outfit && s.meshes.size() == noTop.meshes.size());
    CHECK(currentMaster(s) && s.refs.size() == 4);
    for (int i = 1; i < s.meshes.size(); i++) {
        CHECK(s.meshes[i].name == noTop.meshes[i].name && s.meshes[i].faces == noTop.meshes[i].faces);
    }
    auto alt = execute(noTop, {{"command", "intelligence.refine"}, {"iterations", 1}, {"top", false}});
    CHECK(alt["top"] == false && alt["applied"] == true);
    CHECK(s.anatomy.rest.first() != noTop.anatomy.rest.first());
    reject(s, {{"motion", false}, {"top", true}});
}
int main() {
    try {
        fourViews();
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
