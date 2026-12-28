#include "scene.h"
#include "projectsize.h"
#include <QTemporaryDir>
#include <QFile>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Falló en línea %1").arg(__LINE__))
int main() {
    try {
        QTemporaryDir dir;
        CHECK(dir.isValid());
        Scene rayScene;
        rayScene.append(primitive("sculpt_sphere"));
        CHECK(rayScene.active().points.size() == 12642);
        CHECK(rayScene.active().update()["boundary"] == 0);
        rayScene.append(primitive("cube"));
        auto &near = rayScene.active();
        near.transform.position = {0, 0, 2};
        near.transform.scale = {1, 2, .25};
        auto hit = trace(rayScene, {0, 0, 4}, {0, 0, -1});
        CHECK(hit.object == 1 && hit.point.z() == .5f && hit.normal.z() > .99f);
        near.visible = false;
        CHECK(trace(rayScene, {0, 0, 4}, {0, 0, -1}).object == 0);
        CHECK(trace(rayScene, {1, 1, 4}, {0, 0, -1}).object == -1);
        Scene s;
        for (QString kind : QStringList{"cube", "plane", "sphere", "cylinder"}) {
            s.append(primitive(kind));
            auto j = s.active().update();
            CHECK(j["degenerate"] == 0);
            CHECK(j["nonManifold"] == 0);
            CHECK(j["isolated"] == 0);
            CHECK(j["boundary"].toInt() == (kind == "plane" ? 4 : 0));
        }
        Mesh broken;
        broken.points = {{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {0, 1, 0}, {0, 0, 1}, {9, 9, 9}};
        broken.faces = {{0, 1, 2}, {0, 1, 3}, {0, 1, 4}};
        auto report = broken.update();
        CHECK(report["isolated"] == 1 && report["nonManifold"] == 1 && report["degenerate"] == 1);
        History history;
        Scene old = s;
        J move = {{"command", "mesh.move_vertices"},
                  {"object", "cube"},
                  {"vertices", A{0}},
                  {"offset", A{-.25, .1, 0}},
                  {"symmetry", true}};
        auto result = execute(s, move);
        CHECK(result["unmatched"].toArray().isEmpty());
        CHECK(s.active().points[1].x() == .75f);
        history.record(old, s, "move");
        history.step(s, -1);
        CHECK(s.meshes[0].points == old.meshes[0].points);
        history.step(s, 1);
        CHECK(s.active().points[0].x() == -.75f);
        s.append(broken);
        move["object"] = "Mesh";
        move["vertices"] = A{0, 1};
        result = execute(s, move);
        CHECK(s.active().points[0].x() == 0);
        CHECK(result["unmatched"].toArray().size() == 1);
        s.meshes.removeLast();
        s.selection = {0, {}};
        bool rejected = false;
        try {
            execute(s, {{"command", "scene.select"}, {"vertices", A{-1}}});
        } catch (...) {
            rejected = true;
        }
        CHECK(rejected);
        s.frame();
        s.quad = true;
        s.active().transform.position = {1, 2, 3};
        QImage img(16, 16, QImage::Format_RGBA8888);
        img.fill(Qt::green);
        s.refs["front"].image = img;
        QString file = dir.filePath("demo.dgen");
        save(s, file, img);
        // A failure after writing some entries must leave the previous project intact.
        Scene invalid = s;
        invalid.refs["front"].image = {};
        rejected = false;
        try {
            save(invalid, file, {});
        } catch (const std::runtime_error &) {
            rejected = true;
        }
        CHECK(rejected);
        auto restored = load(file);
        CHECK(s.stats() == restored.stats());
        CHECK(restored.quad && restored.refs["front"].image.pixelColor(0, 0) == Qt::green);
        CHECK(restored.active().transform.position == V(1, 2, 3));
        for (int i = 0; i < s.meshes.size(); i++) {
            CHECK(restored.meshes[i].points == s.meshes[i].points);
            CHECK(restored.meshes[i].faces == s.meshes[i].faces);
        }
        for (QString ext : {".glb", ".obj"}) {
            auto path = dir.filePath("demo" + ext);
            exportModel(s, path);
            bool rig = false;
            auto list = loadModel(path, rig);
            CHECK(!list.empty() && !rig);
            int triangles = 0;
            for (auto &m : list)
                for (auto &f : m.faces)
                    triangles += f.size() - 2;
            CHECK(triangles == 12 + 2 + 960 + 124);
        }
        QFile bad(file);
        CHECK(bad.open(QFile::WriteOnly));
        bad.write("invalid");
        bad.close();
        rejected = false;
        try {
            load(file);
        } catch (...) {
            rejected = true;
        }
        CHECK(rejected);
        std::cout << "OK geometry, topology, symmetry, history, DGEN, GLB, OBJ, malformed input\n";
    } catch (std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
