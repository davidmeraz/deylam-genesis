#include "atelier.h"
#include "identity.h"
#include "motion.h"
#include "pieces.h"
#include "strands.h"
#include <QFile>
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Pieces line %1").arg(__LINE__))
static bool fails(const std::function<void()> &action) {
    try {
        action();
    } catch (const std::runtime_error &) {
        return true;
    }
    return false;
}
// Anchored roots follow the scalp of each head. The rest of the style is the same.
static bool sameStyle(const Hair &a, const Hair &b) {
    if (a.style != b.style || a.color != b.color || a.length != b.length || a.locks.size() != b.locks.size())
        return false;
    for (int i = 0; i < a.locks.size(); ++i) {
        const auto &p = a.locks[i], &q = b.locks[i];
        if (p.points.size() != q.points.size() || p.width != q.width || p.layer != q.layer ||
            p.anchored != q.anchored || (p.points.last() - q.points.last()).length() > 25)
            return false;
    }
    return true;
}
int main() {
    try {
        QTemporaryDir dir;
        Scene source;
        execute(source, {{"command", "atelier.create"}, {"profile", "male"}, {"style", "hooded"}});
        execute(source, {{"command", "identity.set"},
                         {"values", J{{"ears", 80}, {"nose", 60}, {"skinColor", "#a07050"}, {"irisColor", "#cc2222"}}}});
        execute(source, {{"command", "strands.set"}, {"values", J{{"color", "#eedd88"}, {"length", 120}}}});
        execute(source, {{"command", "atelier.set"}, {"values", J{{"fabric", "#112233"}, {"length", 70}, {"boots", false}}}});
        execute(source, {{"command", "celestial.material"}, {"object", "Wear.Doublet"}, {"values", J{{"shine", 77}}}});
        execute(source, {{"command", "motion.create"}, {"clip", "wave"}});
        execute(source, {{"command", "motion.set"}, {"values", J{{"wind", 61}}}});

        QMap<QString, QString> files;
        for (const auto &kind : pieceKinds) {
            files[kind.key] = dir.filePath(QString(kind.key) + ".dgpiece");
            execute(source, {{"command", "piece.save"}, {"kind", kind.key}, {"name", "Mage"}, {"path", files[kind.key]}});
        }
        // Another body receives the parts and keeps its own proportions, skin and view.
        Scene target;
        execute(target, {{"command", "anatomy.create"}, {"profile", "female"}});
        execute(target, {{"command", "anatomy.set"}, {"values", J{{"height", 158}}}});
        const auto params = target.anatomy.params;
        const auto camera = target.cam.span;
        const auto put = [&](const QString &kind) {
            return execute(target, {{"command", "piece.apply"}, {"path", files[kind]}});
        };
        put("face");
        auto face = source.anatomy.identity, received = target.anatomy.identity;
        CHECK(received["skinColor"] != face["skinColor"]);
        face.remove("skinColor"), received.remove("skinColor");
        CHECK(received == face);
        put("hair");
        CHECK(sameStyle(target.anatomy.hair, source.anatomy.hair));
        put("outfit");
        CHECK(target.anatomy.outfit == source.anatomy.outfit);
        CHECK(target.materials.value("Wear.Doublet")["shine"] == 77);
        CHECK(target.anatomy.params == params && target.cam.span == camera && currentMaster(target));
        // The clothes are cut again: the meshes belong to the new body.
        CHECK(target.meshes.size() == source.meshes.size());
        const auto wear = wardrobeStart(target);
        CHECK(target.meshes[wear].name == source.meshes[wear].name &&
              target.meshes[wear].points != source.meshes[wear].points);
        put("colors");
        CHECK(target.anatomy.identity["skinColor"] == "#a07050");
        CHECK(put("clip")["name"] == "Mage" && target.motion.wind == 61 && target.clipName == "Mage");
        CHECK(target.motion.rig.pivots.isEmpty() && target.motion.rig.autoFit);
        CHECK(!sampleClip(skeleton(target), target.motion).isEmpty());
        // A repeated name gets a number, and the clip on screen is not replaced.
        execute(target, {{"command", "motion.create"}, {"clip", "idle"}});
        target.clipName.clear();
        CHECK(put("clip")["name"] == "Mage 2" && target.motion.clip == "idle" && target.clips.size() == 2);
        // Applying over existing parts replaces them.
        execute(target, {{"command", "strands.create"}, {"style", "bob"}});
        execute(target, {{"command", "atelier.create"}, {"style", "ranger"}});
        put("hair"), put("outfit");
        CHECK(sameStyle(target.anatomy.hair, source.anatomy.hair) && target.anatomy.outfit == source.anatomy.outfit);
        CHECK(target.meshes.size() == source.meshes.size());
        save(target, dir.filePath("target.dgen"), {});
        CHECK(load(dir.filePath("target.dgen")).anatomy.outfit == source.anatomy.outfit);

        // The palette only touches what the character wears.
        Scene bare;
        execute(bare, {{"command", "identity.create"}, {"profile", "male"}});
        execute(bare, {{"command", "piece.apply"}, {"path", files["colors"]}});
        CHECK(bare.anatomy.identity["irisColor"] == "#cc2222" && bare.anatomy.outfit.isEmpty());

        // Nothing changes when a piece is missing, damaged or does not fit.
        const auto before = bare.stats();
        CHECK(fails([&] { execute(bare, {{"command", "piece.save"}, {"kind", "hair"}, {"name", "x"}, {"path", dir.filePath("x.dgpiece")}}); }));
        CHECK(!QFile::exists(dir.filePath("x.dgpiece")));
        auto damaged = readPiece(files["outfit"]);
        auto outfit = damaged.data["outfit"].toObject();
        outfit["length"] = 9000;
        damaged.data["outfit"] = outfit;
        CHECK(fails([&] { applyPiece(bare, damaged); }) && bare.stats() == before && bare.anatomy.outfit.isEmpty());
        Scene empty;
        CHECK(fails([&] { applyPiece(empty, readPiece(files["face"])); }) && empty.meshes.isEmpty());
        QFile broken(dir.filePath("broken.dgpiece"));
        CHECK(broken.open(QFile::WriteOnly) && broken.write("{}") == 2);
        broken.close();
        CHECK(fails([&] { readPiece(broken.fileName()); }));
        // A face from an earlier version gets the default of the traits it does not know.
        auto old = readPiece(files["face"]);
        auto identity = old.data["identity"].toObject();
        identity.remove("earSweep");
        old.data["identity"] = identity;
        applyPiece(bare, old);
        CHECK(bare.anatomy.identity["earSweep"] == 0 && bare.anatomy.identity["ears"] == 80);
        std::cout << "OK Pieces: face, hair, clothes, colors and clips move between bodies\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
