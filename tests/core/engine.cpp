#include "scene.h"
#include "appearance/celestial.h"
#include "modeling/potion.h"
#include "modeling/staff.h"
#include "project/projectsize.h"
#include <QTemporaryDir>
#include <QFile>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Falló en línea %1").arg(__LINE__))
static void staff(const QTemporaryDir &dir) {
    Scene s;
    execute(s, {{"command", "staff.create"}});
    const auto count = s.meshes.size();
    CHECK(count > 20 && s.materials.size() == count);
    CHECK(surface(s,s.meshes.last()).role == orbRole && s.meshes.last().color.name() == "#ffad12");
    for (auto &m : s.meshes) {
        const auto report = m.update();
        CHECK(report["boundary"] == 0 && report["nonManifold"] == 0);
        CHECK(report["degenerate"] == 0 && report["isolated"] == 0);
        for (auto n : std::as_const(m.normals))
            CHECK(std::abs(n.length() - 1.f) < 1.e-4f);
    }
    const auto file = dir.filePath("staff.dgen");
    save(s,file,{});
    CHECK(load(file).materials == s.materials);
    const auto glb = dir.filePath("staff.glb");
    exportModel(s,glb);
    bool rig = false;
    CHECK(loadModel(glb,rig).size() == count && !rig);
    execute(s, {{"command","staff.create"},{"element","ice"}});
    CHECK(s.meshes.size() == 2*count && s.meshes.last().color.name() == "#32eaff");
    CHECK(s.meshes.last().parent != s.meshes.first().parent);
}

static void collection(const QTemporaryDir &dir) {
    Scene s;
    float right = -1.f;
    for (int i = 0; i < 6; ++i) {
        const auto &recipe = potionPresets.at(i);
        J cmd{{"command", "potion.create"}};
        if (i)
            cmd["preset"] = recipe.id;
        execute(s, cmd);
        const int start = 9 * i;
        CHECK(s.meshes.size() == start + 9 && s.materials.size() == s.meshes.size());
        CHECK(s.selection.object == start + 1 && surface(s, s.active()).role == essenceRole);
        CHECK(s.active().color.name() == recipe.color && s.meshes.last().color == s.active().color);
        CHECK(surface(s, s.meshes[start]).role == glassRole);
        float next = right, height = 0.f;
        for (int j = start; j < start + 9; ++j) {
            auto &part = s.meshes[j];
            CHECK(part.parent == recipe.name);
            CHECK(!part.name.startsWith("Espiral") && !part.name.startsWith("Burbujas") &&
                  !part.name.startsWith("Resplandor") && !part.name.startsWith("Destellos"));
            const auto report = part.update();
            CHECK(report["boundary"] == 0 && report["nonManifold"] == 0);
            CHECK(report["degenerate"] == 0 && report["isolated"] == 0);
            auto transform = part.transform.matrix();
            for (auto p : std::as_const(part.points)) {
                const auto v = transform.map(p);
                CHECK(v.x() > right && v.y() >= -1.e-6f);
                next = std::max(next, v.x());
                height = std::max(height, v.y());
            }
        }
        CHECK(std::abs(height - .2f) < 1.e-6f);
        right = next;
    }
    const auto project = dir.filePath("collection.dgen");
    save(s, project, {});
    auto back = load(project);
    CHECK(back.stats() == s.stats() && back.materials == s.materials);
    CHECK(back.active().parent == "Aguamarina");
    execute(s, {{"command", "potion.create"}, {"color", "#101010"}, {"fill", 25}});
    CHECK(s.active().parent == "Carmesí 2" && s.meshes.last().color.name() == "#101010");
    CHECK(s.active().transform.position.y() < .04f);
    Scene custom;
    execute(custom, {{"command", "potion.create"}, {"preset", "emerald"}, {"fill", 90}});
    CHECK(custom.active().transform.position.y() > .068f);
    const auto glb = dir.filePath("vial.glb");
    exportModel(custom, glb);
    bool rig = false;
    CHECK(loadModel(glb, rig).size() == 9 && !rig);
}
static void potion(const QTemporaryDir &dir) {
    Scene s;
    const J recipe{{"command", "potion.create"}, {"preset", "lunar"}, {"fill", 78}, {"color", "#9a61ed"}};
    execute(s, recipe);
    CHECK(s.meshes.size() == 25 && s.materials.size() == s.meshes.size());
    CHECK(s.active().name == "Elixir" && s.active().color == QColor("#9a61ed"));
    CHECK(surface(s, s.active()).role == elixirRole && surface(s, s.meshes.first()).role == glassRole);
    CHECK(s.celestial["enabled"].toBool() && !s.grid && !s.axes);
    for (auto &m : s.meshes) {
        const auto report = m.update();
        CHECK(!m.points.empty() && !m.parent.isEmpty());
        CHECK(report["boundary"] == 0 && report["degenerate"] == 0);
        CHECK(report["isolated"] == 0 && report["nonManifold"] == 0);
        for (auto n : std::as_const(m.normals))
            CHECK(std::abs(n.length() - 1.f) < 1.e-4f);
    }
    const auto file = dir.filePath("potion.dgen");
    save(s, file, {});
    const auto restored = load(file);
    CHECK(s.stats() == restored.stats() && s.materials == restored.materials);
    CHECK(s.selection.object == restored.selection.object && s.cam.target == restored.cam.target);
    const auto glb = dir.filePath("potion.glb");
    exportModel(s, glb);
    bool rig = false;
    CHECK(loadModel(glb, rig).size() == s.meshes.size() && !rig);
    for (const J &bad : {J{{"command", "potion.create"}, {"fill", 91}},
                         J{{"command", "potion.create"}, {"preset", "other"}},
                         J{{"command", "potion.create"}, {"preset", true}},
                         J{{"command", "potion.create"}, {"color", "invalid"}}}) {
        bool caught = false;
        try {
            execute(s, bad);
        } catch (const std::runtime_error &) {
            caught = true;
        }
        CHECK(caught && s.stats() == restored.stats());
    }
    execute(s, recipe);
    CHECK(s.meshes.size() == 50 && s.materials.size() == 50);
    CHECK(s.active().transform.position.x() > .15f);
}
static void pieces(const QTemporaryDir &dir) {
    Scene s;
    execute(s, {{"command", "mesh.create"}, {"type", "cube"}});
    CHECK(s.active().name == "cube" && s.active().transform.position.isNull());
    CHECK(s.active().points.first().x() == -.5f);
    s.active().transform.rotation.setY(45);
    s.active().transform.scale.setX(-2);
    const J shape{{"command", "mesh.create"}, {"type", "cylinder"}, {"size", .12},
                  {"name", "Base"}, {"beside", true}};
    execute(s, shape);
    CHECK(s.active().name == "Base" && s.active().transform.position.x() > 1.12f);
    CHECK(qAbs(s.active().transform.position.y() - .06f) < 1.e-6f);
    execute(s, {{"command", "celestial.material"}, {"enable", true},
                {"values", J{{"role", "metal"}, {"color", "#ffca6b"}}}});
    CHECK(lighting(s)["enabled"].toBool());
    const auto finish = surface(s, s.active()).settings();
    const auto center = s.active().transform.position;
    execute(s, {{"command", "object.duplicate"}});
    CHECK(s.active().name == "Base.1" && s.active().transform.position.x() > center.x() + .12);
    CHECK(surface(s, s.active()).settings() == finish);
    CHECK(!s.edit && s.selection.vertices.empty());
    const auto file = dir.filePath("pieces.dgen");
    save(s, file, {});
    s = load(file);
    CHECK(s.active().name == "Base.1" && surface(s, s.active()).settings() == finish);
    execute(s, {{"command", "object.delete"}, {"object", "Base"}});
    CHECK(s.meshes.size() == 2 && s.selection.object == -1);
    CHECK(!s.materials.contains("Base") && s.materials.contains("Base.1"));
    auto rejected = [&](const J &cmd) {
        try {
            execute(s, cmd);
            return false;
        } catch (const std::runtime_error &) {
            return true;
        }
    };
    for (double size : {0., -1., 101.})
        CHECK(rejected({{"command", "mesh.create"}, {"type", "cube"}, {"size", size}}));
    s.meshes[1].source = "cube";
    CHECK(rejected({{"command", "object.delete"}, {"object", "cube"}}));
    s.anatomy.profile = "male";
    CHECK(rejected({{"command", "object.delete"}, {"object", "Base.1"}}));
    CHECK(rejected({{"command", "object.duplicate"}, {"object", "cube"}}));
    CHECK(s.meshes.size() == 2);
}
int main() {
    try {
        QTemporaryDir dir;
        CHECK(dir.isValid());
        staff(dir);
        potion(dir);
        collection(dir);
        pieces(dir);
        // Exercise the exact archive limits without allocating half a GiB.
        ProjectSize size;
        constexpr qint64 limit = 256 * 1024 * 1024;
        auto rejects = [&](qint64 bytes) {
            try {
                size.add(bytes);
                return false;
            } catch (const std::runtime_error &) {
                return true;
            }
        };
        CHECK(rejects(-1));
        CHECK(rejects(limit + 1));
        size.add(limit);
        size.add(limit);
        CHECK(rejects(1));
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
