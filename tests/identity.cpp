#include "identity.h"
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Identity line %1").arg(__LINE__))
static void rejects(Scene &s, J cmd) {
    auto before = s.anatomy.identity;
    auto points = s.anatomy.evaluated;
    bool failed = false;
    try {
        execute(s, cmd);
    } catch (std::exception &) {
        failed = true;
    }
    CHECK(failed && s.anatomy.identity == before && points == s.anatomy.evaluated);
}
static bool has(const Scene &s, QString key) {
    return std::ranges::any_of(s.meshes, [&](auto &m) { return m.name == key; });
}
static void validate(Scene &s) {
    CHECK(currentMaster(s));
    QSet<QString> unique;
    for (auto &m : s.meshes) {
        CHECK(!unique.contains(m.name));
        unique.insert(m.name);
        auto report = m.update();
        CHECK(report["isolated"] == 0 && report["degenerate"] == 0 && report["nonManifold"] == 0);
        if (m.name == "Face.Ears" || m.name == "Body")
            CHECK(report["boundary"] == 0);
        for (auto pt : m.points) {
            CHECK(std::isfinite(pt.lengthSquared()));
            if (m.name.startsWith("Face.") && m.name != "Face.Ears")
                CHECK(pt.z() > .015f);
        }
    }
}
int main() {
    try {
        QTemporaryDir dir;
        CHECK(dir.isValid());
        Scene s;
        execute(s, {{"command", "anatomy.create"}, {"profile", "female"}});
        const auto original = s.active().points;
        auto file = dir.filePath("face.dgen");
        save(s, file, {});
        s = load(file);
        execute(s, {{"command", "identity.create"}});
        CHECK(s.cam.ortho && s.cam.span < .35 && s.active().points != original);
        CHECK(s.anatomy.rest[0] == original && s.active().points[0] == original[0]);
        validate(s);
        rejects(s, {{"command", "identity.create"}});
        for (J invalid :
             {J{{"width", 116}}, J{{"irisColor", "#efg000"}}, J{{"bad", true}}, J{{"open", 2.4}}})
            rejects(s, {{"command", "identity.set"}, {"values", invalid}});
        rejects(s, {{"command", "identity.expression"}, {"name", "sad"}, {"intensity", -1}});
        rejects(s, {{"command", "identity.expression"}, {"name", "unknown"}});
        CHECK(has(s, "Face.UpperLid") && has(s, "Face.LowerLid"));
        for (QString key : {"jawAngle", "cheeks", "chinWidth", "chinLength", "chinDepth", "upperLid",
                            "lowerLid", "lash"}) {
            Scene changed = s;
            execute(changed, {{"command", "identity.set"}, {"values", J{{key, 80}}}});
            CHECK(changed.anatomy.evaluated != s.anatomy.evaluated);
            bool surface = key.endsWith("Lid") || key == "lash";
            CHECK((changed.meshes.first().points == s.meshes.first().points) == surface);
            rejects(changed, {{"command", "identity.set"}, {"values", J{{key, 161}}}});
        }
        const auto initial = s.anatomy.evaluated;
        execute(s, {{"command", "identity.set"},
                    {"values", J{{"ears", 100}, {"gazeX", 60}, {"jaw", 99}, {"irisColor", "#ffc833"}}}});
        const auto custom = s.anatomy.evaluated;
        CHECK(initial != custom);
        for (QString name : {"angry", "happy", "sad", "surprised", "closed", "neutral"}) {
            execute(s, {{"command", "identity.expression"}, {"name", name}});
            CHECK(has(s, "Face.Iris") == (name != "closed"));
            CHECK(s.anatomy.identity["ears"] == 100 && s.anatomy.identity["gazeX"] == 60);
            validate(s);
        }
        CHECK(s.anatomy.evaluated == custom);
        execute(s, {{"command", "identity.expression"}, {"name", "happy"}, {"intensity", .5}});
        CHECK(s.anatomy.identity["smile"] == 46);
        execute(s, {{"command", "anatomy.set"}, {"values", J{{"height", 207}, {"heads", 6.5}}}});
        validate(s);
        CHECK(s.meshes.last().points.first().y() > 1.75);
        save(s, file, {});
        auto reopened = load(file);
        CHECK(currentMaster(reopened) && s.anatomy.identity == reopened.anatomy.identity);
        CHECK(s.anatomy.evaluated == reopened.anatomy.evaluated);
        execute(reopened, {{"command", "anatomy.reset"}});
        execute(reopened, {{"command", "identity.reset"}});
        CHECK(reopened.anatomy.evaluated == initial);
        auto glb = dir.filePath("identity.glb");
        exportModel(reopened, glb);
        bool rig = false;
        auto loaded = loadModel(glb, rig);
        CHECK(!rig && loaded.size() == reopened.meshes.size());
        Scene paired = reopened;
        auto ears = execute(paired, {{"command", "topology.stats"}, {"object", "Face.Ears"}});
        auto quads =
            execute(paired, {{"command", "topology.quads"}, {"object", "Face.Ears"}, {"angle", 80}});
        CHECK(quads["faces"].toInt() < ears["faces"].toInt() && quads["vertices"] == ears["vertices"]);
        CHECK(!currentMaster(paired));
        rejects(paired, {{"command", "identity.expression"}, {"name", "happy"}});
        CHECK(paired.active().faces.size() == quads["faces"].toInt());
        reopened.meshes[1].points[0].setZ(.4);
        CHECK(!currentMaster(reopened));
        rejects(reopened, {{"command", "identity.reset"}});
        save(reopened, file, {});
        auto baked = load(file);
        CHECK(baked.anatomy.identity.isEmpty() && baked.meshes[1].points == reopened.meshes[1].points);
        Scene male;
        execute(male, {{"command", "identity.create"}, {"profile", "male"}});
        for (int n : {0, 1, 2}) {
            J p;
            for (auto t : traits)
                p[t.key] = n ? t.max : t.min;
            if (n == 2) {
                p["blink"] = 93;
                p["opening"] = 70;
            }
            execute(male, {{"command", "identity.set"}, {"values", p}});
            validate(male);
        }
        execute(male, {{"command", "anatomy.bind"}});
        CHECK(male.anatomy.identity.isEmpty());
        rejects(male, {{"command", "identity.create"}});
        std::cout << "OK facial surfaces, profiles, expressions, anatomy, input validation, DGEN, GLB\n";
    } catch (std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
