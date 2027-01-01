#include "wardrobe/atelier.h"
#include "project/newcharacter.h"
#include "appearance/identity.h"
#include "animation/motion.h"
#include "project/pieces.h"
#include "appearance/strands.h"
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

        source.refs["front"].image = QImage(8, 8, QImage::Format_RGB32);
        source.refs["front"].image.fill(Qt::green);
        source.selection.object = 0;
        QMap<QString, QString> files;
        for (const auto &kind : pieceKinds) {
            files[kind.key] = dir.filePath(QString(kind.key) + "." + kind.suffix);
            execute(source, {{"command", "piece.save"}, {"kind", kind.key}, {"name", "Mage"}, {"path", files[kind.key]}});
        }
        // Explicit types must agree with the contents. Legacy files still work.
        const auto legacy = dir.filePath("legacy.dgpiece");
        writePiece(readPiece(files["hair"]), legacy);
        CHECK(readPiece(legacy).kind == "hair");
        const auto mismatch = dir.filePath("mismatch.dgw");
        CHECK(fails([&] { writePiece(readPiece(files["clip"]), mismatch); }));
        CHECK(QFile::copy(files["hair"], mismatch) && fails([&] { readPiece(mismatch); }));
        Scene prop;
        prop.append(primitive("cube"));
        applyPiece(prop, readPiece(files["material"]));
        CHECK(prop.active().color.rgba() == source.active().color.rgba());
        applyPiece(prop, readPiece(files["texture"]));
        CHECK(prop.refs["front"].image.pixelColor(0, 0) == Qt::green);
        const auto object = dir.filePath("Cube.dgo");
        save(prop, object, {});
        CHECK(load(object).meshes.size() == 1);
        CHECK(fails([&] { save(prop, dir.filePath("bad.dgc"), {}); }));
        prop.append(primitive("sphere"));
        CHECK(fails([&] { save(prop, object, {}); }) && load(object).meshes.size() == 1);
        const auto compound = dir.filePath("Set.dgx");
        CHECK(fails([&] { save(load(object), compound, {}); }));
        Scene assembled;
        execute(assembled, {{"command", "scene.import"}, {"paths", A{object, object}}});
        CHECK(assembled.meshes.size() == 2 && assembled.meshes[0].name != assembled.meshes[1].name);
        assembled.meshes[1].transform.position = V(1, 2, 3);
        assembled.meshes[1].source = assembled.meshes[0].name;
        save(assembled, compound, {});
        auto restored = load(compound);
        CHECK(restored.meshes.size() == 2 && restored.meshes[1].transform.position == V(1, 2, 3));
        CHECK(restored.materials == assembled.materials);
        const A names{restored.meshes[0].name, restored.meshes[1].name};
        execute(restored, {{"command", "object.transform"}, {"objects", names}, {"offset", A{1, 0, 0}}});
        CHECK(restored.meshes[0].transform.position == V(1, 0, 0) &&
              restored.meshes[1].transform.position == V(2, 2, 3));
        execute(restored, {{"command", "object.transform"}, {"objects", names},
                           {"rotation", A{0, 0, 90}}, {"scale", A{2, 2, 2}}});
        const auto delta = restored.meshes[1].transform.position - restored.meshes[0].transform.position;
        CHECK((delta - V(-4, 2, 6)).length() < 1e-4f);
        execute(restored, {{"command", "scene.import"}, {"path", compound}});
        CHECK(restored.meshes.size() == 4 && restored.meshes[2].parent == "Set" &&
              restored.meshes[3].source == restored.meshes[2].name &&
              restored.materials.value(restored.meshes[3].name) == assembled.materials.value(assembled.meshes[1].name));
        CHECK(fails([&] {
            execute(restored, {{"command", "scene.import"}, {"paths", A{object, dir.filePath("missing.dgo")}}});
        }) && restored.meshes.size() == 4);
        CHECK(fails([&] { save(source, compound, {}); }) && load(compound).meshes.size() == 2);
        CHECK(QFile::copy(compound, dir.filePath("wrong.dgo")) && fails([&] { load(dir.filePath("wrong.dgo")); }));
        const auto scene = dir.filePath("Set.dgs");
        save(prop, scene, {});
        CHECK(load(scene).meshes.size() == 2);
        CHECK(QFile::copy(scene, dir.filePath("Set.dgc")) && fails([&] { load(dir.filePath("Set.dgc")); }));
        auto rigged = source;
        rigged.motion.rig.muscle = 37;
        rigged.motion.rig.pivots[0] = V(1, 2, 3);
        writePiece(takePiece(rigged, "rig", "Test"), files["rig"]);
        Scene actor;
        execute(actor, {{"command", "anatomy.create"}, {"profile", "male"}});
        applyPiece(actor, readPiece(files["rig"]));
        CHECK(actor.motion.rig == rigged.motion.rig);
        for (const auto &suffix : {"dgc", "DGP"}) {
            const auto path = dir.filePath(QString("Elf.") + suffix);
            save(actor, path, {});
            CHECK(load(path).motion.rig == actor.motion.rig && hasCharacter(path));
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
        // A new character from nothing, with built-in styles, a piece and its own colors.
        CharacterPlan plan;
        plan.base = "female";
        plan.face = files["face"];
        plan.hair = "style:bob";
        plan.outfit = files["outfit"];
        plan.clips = {files["clip"]};
        plan.palette = {{"skinColor", "#c09070"}, {"hair", "#123456"}, {"outfit", J{{"fabric", "#654321"}}}};
        const auto born = buildCharacter(plan, characterBase(plan.base));
        CHECK(born.anatomy.profile == "female" && born.anatomy.identity["ears"] == 80);
        CHECK(born.anatomy.identity["skinColor"] == "#c09070" && born.anatomy.hair.style == "bob" &&
              born.anatomy.hair.color.name() == "#123456");
        CHECK(born.anatomy.outfit["fabric"] == "#654321" && born.anatomy.outfit["length"] == 70);
        CHECK(born.clips.contains("Mage") && currentMaster(born));
        // From a project: the body, its clips and the parts that the plan does not name stay.
        save(source, dir.filePath("base.dgen"), {});
        CharacterPlan heir;
        heir.base = dir.filePath("base.dgen");
        heir.hair = "none";
        heir.palette = {{"hair", "#ffffff"}};
        const auto base = characterBase(heir.base);
        const auto child = buildCharacter(heir, base);
        CHECK(child.refs.isEmpty() && child.anatomy.hair.locks.empty() && !base.anatomy.hair.locks.empty());
        CHECK(child.anatomy.outfit == source.anatomy.outfit &&
              child.meshes.first().points.size() == source.meshes.first().points.size());
        heir.outfit = files["hair"];
        CHECK(fails([&] { buildCharacter(heir, base); }));
        // Each character makes its own face. The one of the base only comes when it is asked for.
        CHECK(!source.anatomy.identity.isEmpty() && base.anatomy.identity.isEmpty() && child.anatomy.identity.isEmpty());
        CHECK(std::ranges::none_of(child.meshes, [](const auto &m) { return m.name.startsWith("Face.") || m.name == "Ears"; }));
        CHECK(std::ranges::count_if(child.meshes, [](const auto &m) { return m.name.startsWith("Wear."); }) ==
              std::ranges::count_if(source.meshes, [](const auto &m) { return m.name.startsWith("Wear."); }));
        CHECK(characterBase(heir.base, true).anatomy.identity == source.anatomy.identity);
        CHECK(child.meshes.first().color == source.meshes.first().color && currentMaster(child));
        save(child, dir.filePath("bare.dgen"), {});
        auto bareHead = load(dir.filePath("bare.dgen"));
        CHECK(bareHead.anatomy.identity.isEmpty() && bareHead.meshes.size() == child.meshes.size());
        CHECK(fails([&] { execute(bareHead, {{"command", "identity.clear"}}); }));
        execute(bareHead, {{"command", "identity.create"}});
        CHECK(QColor(bareHead.anatomy.identity["skinColor"].toString()) == source.meshes.first().color);
        // The same traits give back the same body.
        auto traits = source.anatomy.identity;
        execute(bareHead, {{"command", "identity.set"}, {"values", traits}});
        CHECK(bareHead.meshes.first().points == source.meshes.first().points);
        heir.outfit.clear(), heir.face = "style:base", heir.palette = {{"skinColor", "#203040"}};
        CHECK(buildCharacter(heir, base).anatomy.identity["skinColor"] == "#203040");
        heir.face = "none";
        const auto blank = buildCharacter(heir, characterBase(heir.base, true));
        CHECK(blank.anatomy.identity.isEmpty() && blank.meshes.first().color.name() == "#203040");
        heir.face = "style:other";
        CHECK(fails([&] { buildCharacter(heir, base); }));
        Scene command;
        execute(command, {{"command", "character.create"}, {"base", "male"}, {"hair", "style:short"}});
        CHECK(command.anatomy.hair.style == "short" && !command.anatomy.identity.isEmpty());
        CHECK(fails([&] { execute(command, {{"command", "character.create"}}); }));
        std::cout << "OK Pieces: face, hair, clothes, colors and clips move between bodies\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
