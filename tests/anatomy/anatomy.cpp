#include "anatomy/master.h"
#include "anatomy/anatomy.h"
#include "modeling/topology.h"
#include <iostream>
#include <QTemporaryDir>
#include <QJsonDocument>
using namespace deylam;
#define CHECK(x) require((x), QString("Anatomy line %1").arg(__LINE__))
int main() {
    try {
        Mesh male = bodyMaster(false), female = bodyMaster(true);
        CHECK(male.faces == female.faces && male.points != female.points);
        for (auto &m : {male, female}) {
            double balance = 0;
            for (auto p : m.points)
                balance += p.x();
            CHECK(std::abs(balance) < .001);
            auto report = topologyStats(m);
            std::cout << QJsonDocument(report).toJson(QJsonDocument::Compact).toStdString() << "\n";
            CHECK(report["boundary"] == 0 && report["nonManifold"] == 0 && report["orientation"] == 0);
            CHECK(report["quads"].toInt() == m.faces.size());
            Mesh copy = m;
            auto validation = copy.update();
            CHECK(validation["isolated"] == 0 && validation["degenerate"] == 0);
            CHECK(m.points.size() - report["edges"].toInt() + m.faces.size() == 2);
        }
        Scene body;
        execute(body, {{"command", "anatomy.create"}, {"profile", "female"}});
        auto savedParams = body.anatomy.params;
        auto expectedRest = body.anatomy.rest[0];
        body.anatomy.rest[0][0].setX(.1f);
        execute(body, {{"command", "anatomy.refine"}});
        CHECK(body.anatomy.params == savedParams && body.anatomy.rest[0] == expectedRest &&
              currentMaster(body));
        auto original = body;
        CHECK(currentMaster(body));
        for (QString profile : {"male", "female"}) {
            Scene arms;
            execute(arms, {{"command", "anatomy.create"}, {"profile", profile}});
            auto base = arms.active().points;
            execute(arms, {{"command", "anatomy.set"}, {"values", J{{"arms", 115}}}});
            int moved = 0;
            for (int i = 0; i < base.size(); i++) {
                float dist = (arms.active().points[i] - base[i]).length();
                auto pt = base[i] / arms.anatomy.height;
                if (pt.y() < .63f && std::abs(pt.x()) < .11f)
                    CHECK(dist < 1e-6);
                if (dist > .01f)
                    moved++;
            }
            CHECK(moved > 100);
        }
        auto shape = J{
            {"command", "anatomy.set"},
            {"values", J{{"height", 182}, {"heads", 7.5}, {"legs", 52}, {"waist", 95}, {"arms", 104}}}};
        execute(body, shape);
        QTemporaryDir tmp;
        CHECK(tmp.isValid());
        auto file = tmp.filePath("master.dgen");
        save(body, file, {});
        body = load(file);
        CHECK(currentMaster(body) && body.anatomy.params["height"] == 182);
        auto edited = body.active().points;
        float lo = 9, hi = -9;
        for (auto pt : edited) {
            lo = std::min(lo, pt.y());
            hi = std::max(hi, pt.y());
        }
        CHECK(std::abs(lo) < 1e-6 && std::abs(hi - 1.82f) < 1e-6);
        execute(body, shape);
        CHECK(body.active().points == edited);
        bool rejected = false;
        try {
            execute(body, {{"command", "anatomy.set"}, {"values", J{{"hips", 400}}}});
        } catch (std::exception &) {
            rejected = true;
        }
        CHECK(rejected && body.active().points == edited);
        execute(body, {{"command", "anatomy.reset"}});
        CHECK(body.active().points == original.active().points);
        body.active().points[0].setZ(.1);
        CHECK(!currentMaster(body));
        save(body, file, {});
        auto sculpt = load(file);
        CHECK(!currentMaster(sculpt) && sculpt.active().points == body.active().points);
        rejected = false;
        try {
            execute(body, shape);
        } catch (std::exception &) {
            rejected = true;
        }
        CHECK(rejected && body.active().points[0].z() == .1f);
        body.append(primitive("cube"));
        body.active().transform.position = {0, 1, 0};
        execute(body, {{"command", "anatomy.bind"}});
        CHECK(currentMaster(body));
        auto before = body;
        execute(body, shape);
        CHECK(body.meshes[0].points != before.meshes[0].points &&
              body.meshes[1].points != before.meshes[1].points);
        execute(body, {{"command", "anatomy.reset"}});
        CHECK(body.meshes[0].points == before.meshes[0].points &&
              body.meshes[1].points == before.meshes[1].points);
    } catch (std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
