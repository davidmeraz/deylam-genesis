#include "atelier.h"
#include "identity.h"
#include "strands.h"
#include "topology.h"
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Atelier line %1").arg(__LINE__))
static const Mesh &piece(const Scene &s, QString name) {
    for (auto &m : s.meshes)
        if (m.name == "Wear." + name)
            return m;
    throw std::runtime_error("Missing " + name.toStdString());
}
static void validate(Scene &s) {
    CHECK(currentMaster(s));
    QSet<QString> names;
    CHECK(wardrobeStart(s) >= 1 && wardrobeEnd(s) - wardrobeStart(s) > 4);
    for (int i = wardrobeStart(s); i < wardrobeEnd(s); i++) {
        auto &m = s.meshes[i];
        CHECK(m.name.startsWith("Wear.") && !names.contains(m.name));
        names << m.name;
        auto report = m.update();
        require(report["isolated"] == 0 && report["degenerate"] == 0 && report["boundary"] == 0 &&
                    report["nonManifold"] == 0 && topologyStats(m)["orientation"] == 0,
                "Surface " + m.name);
        for (auto v : m.points)
            CHECK(std::isfinite(v.lengthSquared()));
    }
}
static void reject(Scene &s, J cmd) {
    auto old = s;
    bool rejected = false;
    try {
        execute(s, cmd);
    } catch (std::exception &) {
        rejected = true;
    }
    CHECK(rejected && s.anatomy.outfit == old.anatomy.outfit &&
          s.anatomy.evaluated == old.anatomy.evaluated);
}
int main() {
    try {
        Scene s;
        reject(s, {{"command", "atelier.create"}, {"profile", "male"}, {"style", "unknown"}});
        CHECK(s.meshes.empty());
        execute(s, {{"command", "anatomy.create"}, {"profile", "female"}});
        auto original = s.active().points;
        for (QString style : {"astral", "ranger", "academy"}) {
            execute(s, {{"command", "atelier.create"}, {"style", style}});
            validate(s);
            CHECK(wardrobeStart(s) == 1 && original == s.meshes.first().points);
        }
        for (auto values : {J{{"length", 91}}, J{{"brooch", 1}}, J{{"style", "astral"}},
                            J{{"leather", "#edgfff"}}, J{{"fee", 0}}})
            reject(s, {{"command", "atelier.set"}, {"values", values}});
        execute(s,
                {{"command", "atelier.set"},
                 {"values", J{{"sleeve", 3}, {"length", 46}, {"fabric", "#37b2e3"}, {"boots", false}}}});
        CHECK(piece(s, "Doublet").color.name() == "#37b2e3");
        auto shirt = piece(s, "Doublet").points;
        CHECK(std::ranges::none_of(s.meshes, [](auto &m) { return m.name == "Wear.Boots"; }));
        execute(s, {{"command", "identity.create"}});
        execute(s, {{"command", "strands.create"}, {"style", "bob"}});
        CHECK(currentMaster(s) && piece(s, "Doublet").points == shirt);
        execute(s, {{"command", "scene.select"}, {"object", "Wear.Doublet"}});
        execute(s, {{"command", "identity.expression"}, {"name", "closed"}});
        CHECK(s.active().name == "Wear.Doublet" && s.active().points == shirt);
        auto h = s.anatomy.hair;
        auto p = s.anatomy.outfit;
        execute(s, {{"command", "anatomy.set"},
                    {"values",
                     J{{"height", 154}, {"heads", 6.8}, {"arms", 115}, {"chest", 108}, {"legs", 46}}}});
        validate(s);
        CHECK(s.active().points != shirt && s.anatomy.outfit == p && s.anatomy.hair == h);
        execute(s, {{"command", "anatomy.reset"}});
        CHECK(s.active().points == shirt);
        QTemporaryDir dir;
        CHECK(dir.isValid());
        auto path = dir.filePath("atelier.dgen");
        save(s, path, {});
        Scene loaded = load(path);
        CHECK(loaded.anatomy.outfit == p && loaded.anatomy.hair == h &&
              loaded.anatomy.evaluated == s.anatomy.evaluated);
        execute(loaded, {{"command", "atelier.reset"}});
        CHECK(loaded.anatomy.outfit == outfitPreset("academy") && loaded.anatomy.hair == h);
        execute(loaded, {{"command", "strands.clear"}});
        validate(loaded);
        loaded.active().points[0] += V(.002, 0, 0);
        CHECK(!currentMaster(loaded));
        reject(loaded, {{"command", "atelier.clear"}});
        save(loaded, path, {});
        CHECK(load(path).anatomy.outfit.empty());
        execute(s, {{"command", "atelier.clear"}});
        CHECK(currentMaster(s) && s.anatomy.outfit.empty() && s.anatomy.hair == h &&
              !s.anatomy.identity.empty());
        Scene male;
        execute(male, {{"command", "atelier.create"}, {"profile", "male"}, {"style", "astral"}});
        validate(male);
        CHECK(male.active().name == "Wear.Doublet");
        auto stress = male;
        execute(
            stress,
            {{"command", "anatomy.set"},
             {"values", J{{"height", 130}, {"heads", 9}, {"legs", 44}, {"waist", 75}, {"hips", 120}}}});
        execute(stress, {{"command", "atelier.set"},
                         {"values", J{{"length", 84}, {"folds", 100}, {"ease", 5}, {"flare", 0}}}});
        for (auto key : {"Coat", "Hem", "Piping"})
            for (auto pt : piece(stress, key).points)
                CHECK(pt.y() > 0);
        validate(stress);
        Scene set;
        set.meshes = male.meshes.mid(wardrobeStart(male), wardrobeEnd(male) - wardrobeStart(male));
        auto glb = dir.filePath("outfit.glb");
        exportModel(set, glb);
        bool rig = false;
        CHECK(loadModel(glb, rig).size() == set.meshes.size() && !rig);
        execute(male, {{"command", "atelier.set"},
                       {"values", J{{"coat", false},
                                    {"collar", false},
                                    {"brooch", false},
                                    {"belt", false},
                                    {"boots", false},
                                    {"bracers", false}}}});
        validate(male);
        execute(male, {{"command", "anatomy.bind"}});
        reject(male, {{"command", "atelier.create"}, {"style", "astral"}});
        std::cout << "OK Atelier layers, presets, closed shells, accessories, refit, DGEN and GLB\n";
    } catch (std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
