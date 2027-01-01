#include "appearance/identity.h"
#include "appearance/strands.h"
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
        {
            Scene study = s;
            J cmd{{"command", "identity.references"}};
            QImage plate(24, 28, QImage::Format_ARGB32);
            int i = 0;
            for (QString key : {"front", "side", "sideRight"}) {
                plate.fill(QColor(++i * 52, 32, 64));
                auto path = dir.filePath(key + ".png");
                CHECK(plate.save(path));
                cmd[key] = path;
            }
            study.refs["head_front"].image = plate;
            auto bad = cmd;
            bad["sideRight"] = dir.filePath("missing.png");
            rejects(study, bad);
            CHECK(study.refs.size() == 1);
            execute(study, cmd);
            CHECK(study.refs.size() == 4 && study.refs["head_front"].image == plate);
            save(study, file, {});
            auto loaded = load(file);
            for (QString key : {"front", "side", "sideRight"}) {
                CHECK(loaded.refs.value("face_" + key).image == QImage(cmd[key].toString()));
                execute(loaded, {{"command", "identity.frame"}, {"view", key}});
                CHECK(loaded.cam.side == key && loaded.cam.ortho && !loaded.quad);
                CHECK(loaded.cam.yaw == (key == "front" ? 0 : key == "side" ? 90 : -90));
            }
            CHECK(loaded.anatomy.evaluated == s.anatomy.evaluated);
        }
        rejects(s, {{"command", "identity.create"}});
        for (J invalid :
             {J{{"width", 116}}, J{{"irisColor", "#efg000"}}, J{{"bad", true}}, J{{"open", 2.4}}})
            rejects(s, {{"command", "identity.set"}, {"values", invalid}});
        rejects(s, {{"command", "identity.expression"}, {"name", "sad"}, {"intensity", -1}});
        rejects(s, {{"command", "identity.expression"}, {"name", "unknown"}});
        CHECK(has(s, "Face.UpperLid") && has(s, "Face.LowerLid"));
        for (QString key : {"jawAngle", "cheeks", "chinWidth", "chinLength", "chinDepth", "upperLid",
                            "lowerLid", "lash", "eyeTaper", "eyeProfile"}) {
            Scene changed = s;
            execute(changed, {{"command", "identity.set"}, {"values", J{{key, 80}}}});
            CHECK(changed.anatomy.evaluated != s.anatomy.evaluated);
            bool surface = key.endsWith("Lid") || key == "lash" || key.startsWith("eye");
            CHECK((changed.meshes.first().points == s.meshes.first().points) == surface);
            rejects(changed, {{"command", "identity.set"}, {"values", J{{key, 161}}}});
        }
        for (auto t : traits) {
            if (!cranialTrait(QString::fromLatin1(t.key)))
                continue;
            auto changed = s;
            execute(changed, {{"command", "identity.set"}, {"values", J{{t.key, 65}}}});
            CHECK(changed.anatomy.evaluated != s.anatomy.evaluated &&
                  changed.anatomy.rest[0] == s.anatomy.rest[0]);
            validate(changed);
            rejects(changed, {{"command", "identity.set"}, {"values", J{{t.key, 101}}}});
        }
        Scene elf = s;
        execute(elf, {{"command", "identity.set"}, {"values", J{{"ears", 100}}}});
        auto pointed = elf.anatomy.evaluated;
        for (int extent : {25, 50, 75, 100}) {
            execute(elf, {{"command", "identity.set"}, {"values", J{{"earRim", extent}}}});
            validate(elf);
            for (int i = 0; i < elf.meshes.size(); ++i)
                CHECK((elf.meshes[i].points != pointed[i]) == (elf.meshes[i].name == "Face.Ears"));
        }
        auto elfPath = dir.filePath("elf.dgen");
        save(elf, elfPath, {});
        auto restored = load(elfPath);
        CHECK(restored.anatomy.identity["earRim"] == 100 &&
              restored.anatomy.evaluated == elf.anatomy.evaluated);
        execute(elf, {{"command", "identity.set"}, {"values", J{{"earRim", 0}}}});
        CHECK(elf.anatomy.evaluated == pointed);
        Scene anime = elf;
        CHECK(anime.anatomy.identity["anime"] == 0);
        rejects(anime, {{"command", "identity.set"}, {"values", J{{"anime", 101}}}});
        execute(anime, {{"command", "identity.set"}, {"values", J{{"anime", 100}}}});
        CHECK(has(anime, "Face.Prism") && anime.anatomy.rest[0] == elf.anatomy.rest[0]);
        CHECK(anime.meshes[0].points != elf.meshes[0].points);
        CHECK(bodyStudy(anime).active().points == bodyStudy(elf).active().points);
        execute(anime, {{"command", "anatomy.detail"}, {"level", 1}});
        auto preview = characterPreview(anime);
        validate(preview);
        bool projected = false;
        for (int i = 1; i < preview.meshes.size(); ++i) {
            auto &a = anime.meshes[i], &b = preview.meshes[i];
            CHECK(a.name == b.name && a.faces == b.faces);
            if (a.name == "Face.Ears")
                CHECK(a.points == b.points);
            if (a.name == "Face.Liner")
                projected = (a.points != b.points);
        }
        CHECK(projected);
        save(anime, elfPath, {});
        auto loadedAnime = load(elfPath);
        CHECK(loadedAnime.anatomy.identity["anime"] == 100 &&
              characterPreview(loadedAnime).anatomy.evaluated == preview.anatomy.evaluated);
        {
            Scene linked = anime;
            CHECK(!linked.anatomy.identity.contains("useSculptedHead"));
            rejects(linked, {{"command", "identity.set"}, {"values", J{{"useSculptedHead", 1}}}});
            auto link = [&](bool enabled) {
                execute(linked,
                        {{"command", "identity.set"}, {"values", J{{"useSculptedHead", enabled}}}});
            };
            link(true);
            CHECK(linked.anatomy.rest[0] == anime.anatomy.rest[0] && has(linked, "Face.Prism"));
            for (int level : {0, 1, 2}) {
                execute(linked, {{"command", "anatomy.detail"}, {"level", level}});
                auto shown = characterPreview(linked);
                auto reference = bodyStudy(linked);
                CHECK(shown.meshes.first().points == reference.active().points &&
                      shown.meshes.first().faces == reference.active().faces);
            }
            link(false);
            CHECK(linked.anatomy.evaluated == anime.anatomy.evaluated &&
                  linked.anatomy.identity == anime.anatomy.identity);
            link(true);
            save(linked, elfPath, {});
            linked = load(elfPath);
            CHECK(linked.anatomy.identity.value("useSculptedHead").toBool());
            execute(linked, {{"command", "identity.expression"}, {"name", "closed"}});
            CHECK(!has(linked, "Face.Prism"));
            execute(linked, {{"command", "identity.set"}, {"values", J{{"nose", 140}, {"jaw", 84}}}});
            CHECK(characterPreview(linked).meshes.first().points == bodyStudy(linked).active().points);
            execute(linked, {{"command", "identity.reset"}});
            CHECK(linked.anatomy.identity.value("useSculptedHead").toBool());
            validate(linked);
        }
        {
            auto angular = anime;
            CHECK(angular.anatomy.identity["angular"] == 0);
            rejects(angular, {{"command", "identity.set"}, {"values", J{{"angular", 101}}}});
            auto set = [&](int value) {
                execute(angular, {{"command", "identity.set"}, {"values", J{{"angular", value}}}});
                CHECK(angular.meshes.first().points == anime.meshes.first().points);
                validate(angular);
            };
            for (int n : {1, 50, 99, 100})
                set(n);
            CHECK(has(angular, "Face.Bridge") && has(angular, "Face.BrowFill") &&
                  has(angular, "Face.LipShade") && !has(angular, "Face.Blush"));
            save(angular, elfPath, {});
            auto loaded = load(elfPath);
            CHECK(loaded.anatomy.identity["angular"] == 100 &&
                  loaded.anatomy.evaluated == angular.anatomy.evaluated);
            for (int blink : {0, 50, 91, 100}) {
                execute(loaded, {{"command", "identity.set"}, {"values", J{{"blink", blink}}}});
                auto face = characterPreview(loaded);
                validate(face);
                CHECK(has(face, "Face.Sclera") == (blink != 100));
            }
            set(0);
            CHECK(angular.anatomy.evaluated == anime.anatomy.evaluated);
        }
        {
            auto eyes = anime;
            rejects(eyes, {{"command", "identity.set"}, {"values", J{{"eyeVolume", -1}}}});
            rejects(eyes, {{"command", "identity.set"}, {"values", J{{"eyeVolume", 101}}}});
            auto sclera = [](const Scene &s) -> const Mesh & {
                auto it = std::ranges::find(s.meshes, "Face.Sclera", &Mesh::name);
                CHECK(it != s.meshes.end());
                return *it;
            };
            CHECK(eyes.anatomy.identity["eyeVolume"] == 0);
            CHECK(eyeColors(eyes.anatomy, sclera(eyes), {1, 1, 1}).isEmpty());
            execute(eyes, {{"command", "identity.set"}, {"values", J{{"eyeVolume", 100}}}});
            CHECK(eyes.meshes.first().points == anime.meshes.first().points);
            CHECK(has(eyes, "Face.LidShadow"));
            // The middle column of each eye rises further than the corners.
            const auto &flat = sclera(anime).points, &curved = sclera(eyes).points;
            CHECK(flat.size() == curved.size() && !flat.empty());
            for (int start : {0, int(flat.size() / 2)}) {
                const int mid = start + flat.size() / 4;
                CHECK((curved[mid] - flat[mid]).z() > .003f);
                CHECK((curved[mid] - flat[mid]).z() > (curved[start] - flat[start]).z());
            }
            auto shade = eyeColors(eyes.anatomy, sclera(eyes), {1, 1, 1});
            CHECK(shade.size() == curved.size() && shade[0].x() > shade[1].x());
            execute(eyes, {{"command", "identity.set"}, {"values", J{{"eyeVolume", 0}}}});
            CHECK(eyes.anatomy.evaluated == anime.anatomy.evaluated);
            execute(eyes,
                    {{"command", "identity.set"},
                     {"values", J{{"eyeVolume", 78}, {"useSculptedHead", true}, {"angular", 100}}}});
            CHECK(eyes.anatomy.identity["eyeTaper"] == 0);
            rejects(eyes, {{"command", "identity.set"}, {"values", J{{"eyeTaper", 101}}}});
            const auto before = eyes.anatomy.evaluated;
            auto aperture = [&](const Scene &scene) {
                const auto &points = sclera(scene).points;
                float low = 10, high = -10;
                for (const auto &p : points)
                    if (std::abs(p.x() - points[points.size() / 4].x()) < .00001f) {
                        low = std::min(low, p.y());
                        high = std::max(high, p.y());
                    }
                return high - low;
            };
            float originalGap = aperture(eyes);
            for (int value : {50, 0, 100}) {
                execute(eyes, {{"command", "identity.set"}, {"values", J{{"eyeTaper", value}}}});
                if (!value)
                    CHECK(eyes.anatomy.evaluated == before);
                else
                    CHECK(aperture(eyes) > 0 && aperture(eyes) < originalGap);
                CHECK(eyes.meshes.first().points == before.first());
                validate(eyes);
            }
            CHECK(eyes.anatomy.identity["eyeProfile"] == 0);
            const auto fine = eyes.anatomy.evaluated;
            for (int value : {50, 0, 100}) {
                execute(eyes, {{"command", "identity.set"}, {"values", J{{"eyeProfile", value}}}});
                CHECK((eyes.anatomy.evaluated == fine) == (value == 0));
                CHECK(eyes.meshes.first().points == before.first());
                validate(eyes);
            }
            save(eyes, elfPath, {});
            auto loaded = load(elfPath);
            CHECK(loaded.anatomy.identity["eyeTaper"] == 100 &&
                  loaded.anatomy.identity["eyeProfile"] == 100 &&
                  loaded.anatomy.identity["eyeVolume"] == 78 &&
                  loaded.anatomy.evaluated == eyes.anatomy.evaluated);
            for (int blink : {0, 55, 97, 100}) {
                execute(loaded, {{"command", "identity.set"},
                                 {"values", J{{"blink", blink}, {"gazeX", blink - 50}}}});
                auto view = characterPreview(loaded);
                validate(view);
                CHECK(has(view, "Face.LidShadow") == (blink != 100));
                CHECK(has(view, "Face.Sclera") == (blink != 100));
                CHECK(has(view, "Face.UpperLid") && has(view, "Face.LowerLid"));
                CHECK(view.meshes.first().points == bodyStudy(loaded).active().points);
            }
        }
        for (QString pose : {"angry", "happy", "surprised", "closed"}) {
            execute(anime, {{"command", "identity.expression"}, {"name", pose}});
            auto expression = characterPreview(anime);
            validate(expression);
            CHECK(has(expression, "Face.Prism") == (pose != "closed"));
        }
        execute(anime, {{"command", "identity.set"}, {"values", J{{"anime", 0}}}});
        CHECK(!has(anime, "Face.Prism"));
        Scene styled = s;
        execute(styled, {{"command", "strands.create"}, {"style", "short"}});
        auto locks = hairData(styled.anatomy.hair);
        int cap = firstLock(styled) - 1;
        auto scalp = styled.meshes[cap].points;
        styled.meshes[cap + 1].visible = false;
        execute(styled,
                {{"command", "identity.set"}, {"values", J{{"skullWidth", -60}, {"skullDepth", -45}}}});
        CHECK(currentMaster(styled) && !styled.meshes[cap + 1].visible &&
              scalp != styled.meshes[cap].points);
        CHECK(locks == hairData(styled.anatomy.hair));
        auto guide = guidePoints(styled.anatomy, 0);
        for (int k = 0; k < guide.size(); ++k)
            CHECK(
                (guidePosition(styled.anatomy, 0, k, guide[k]) - styled.anatomy.hair.locks[0].points[k])
                    .length() < .001f);
        execute(styled, {{"command", "identity.reset"}});
        CHECK(styled.meshes[cap].points == scalp);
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
