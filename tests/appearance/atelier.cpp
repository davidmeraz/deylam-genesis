#include "wardrobe/cape.h"
#include "wardrobe/atelier.h"
#include "wardrobe/drapery.h"
#include "wardrobe/hood.h"
#include "appearance/identity.h"
#include "anatomy/master.h"
#include "wardrobe/wardrobe.h"
#include "appearance/strands.h"
#include "modeling/topology.h"
#include "wardrobe/train.h"
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QtEndian>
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
// Material changes may resample the garment but never edit the character or its clip.
static void checkCloth(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "idle"}});
    s.motion.wind = 80;
    s.motion.dualQuaternion = 38;
    const auto data = motionData(s.motion);
    const auto original = s.anatomy.evaluated;
    const auto rig = skeleton(s);
    CHECK(rig.cloth && rig.jointCount() == rig.clothStart() + clothCount);
    const auto &coat = piece(s, "Coat");
    const auto skin = bindSkin(rig, coat);
    const auto lining = bindSkin(rig, piece(s, "TrainLining"));
    const auto hem = bindSkin(rig, piece(s, "Hem"));
    CHECK(skin.size() == lining.size() && skin.size() == coat.points.size());
    for (int i = 0; i < skin.size(); ++i) {
        const auto &w = skin[i];
        int sum = 0;
        for (int j = 0; j < 4; ++j) {
            sum += w.weights[j];
            for (int k = 0; k < j; ++k)
                CHECK(!w.weights[k] || !w.weights[j] || w.joints[k] != w.joints[j]);
            CHECK(w.joints[j] == Hips ||
                  (w.joints[j] >= rig.clothStart() && w.joints[j] < rig.jointCount()));
        }
        CHECK(sum == 255 && w.joints == lining[i].joints && w.weights == lining[i].weights);
        if (i < 129)
            CHECK(w.joints == hem[i].joints && w.weights == hem[i].weights);
    }
    auto sample = [&](int weight, int flex, int drag) {
        execute(s, {{"command", "atelier.set"},
                    {"values", J{{"weight", weight}, {"flexibility", flex}, {"dissipation", drag}}}});
        auto r = skeleton(s);
        return sampleClip(r, s.motion);
    };
    const auto silk = sample(15, 85, 20), wool = sample(90, 20, 85);
    CHECK(motionData(s.motion) == data && original == s.anatomy.evaluated);
    const auto repeated = sample(15, 85, 20);
    const int pin = 28 * 129 + 42;
    const SkinPoint waist{coat.points.at(pin), skin.at(pin)}, tip{coat.points.at(42), skin.at(42)};
    float difference = 0;
    for (int i = 0; i < silk.size(); ++i) {
        const auto &a = silk.at(i);
        CHECK(a.clothOffsets == repeated.at(i).clothOffsets);
        CHECK(a.skin[Hips] == wool.at(i).skin[Hips] && a.skin[Head] == wool.at(i).skin[Head]);
        CHECK((waist.position(a) - a.skin[Hips].map(waist.point)).length() < .00001f);
        difference = std::max(difference, (tip.position(a) - tip.position(wool.at(i))).length());
        const auto mid = playbackPose(rig, silk, i, .5f);
        auto next = tip.position(silk.at((i + 1) % silk.size()));
        CHECK((tip.position(mid) - .5f * (tip.position(a) + next)).length() < .001f);
        CHECK((tip.position(a) - next).length() < .05f);
        for (int j = rig.clothStart(); j < rig.jointCount(); ++j) {
            CHECK(rig.driverParent(j) == Hips && std::abs(a.rotations[j].length() - 1) < .0001f);
            CHECK(a.skin[j].map(rig.jointPosition(j)).y() > 0);
        }
    }
    CHECK(difference > .01f);
    s.motion.wind = 0;
    auto calm = sampleClip(skeleton(s), s.motion);
    CHECK(calm.first().clothOffsets != silk.first().clothOffsets);
    s.motion.physics = false;
    CHECK(!skeleton(s).cloth);
    s.motion.physics = true;
    s.motion.clothSwing = 0;
    CHECK(!skeleton(s).cloth);
    s.motion.clothSwing = 65;
    execute(s, {{"command", "atelier.set"}, {"values", J{{"simulate", false}}}});
    CHECK(!skeleton(s).cloth);
    for (auto values :
         {J{{"simulate", 1}}, J{{"weight", 101}}, J{{"flexibility", .5}}, J{{"dissipation", -1}}})
        reject(s, {{"command", "atelier.set"}, {"values", values}});
}
// Test what an animation player receives, and what remains when the artist
// reopens the editable project. Only the former omits covered triangles.
static void checkWardrobeExport(Scene s, int covered) {
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const auto dgen = dir.filePath("fitting.dgen"), glb = dir.filePath("fitting.glb");
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    const auto before = motionData(s.motion);
    const auto rig = skeleton(s);
    const auto run = sampleClip(rig, s.motion);
    CHECK(std::ranges::any_of(
        run, [](const Pose &pose) { return pose.rotations[CoatTip].toEulerAngles().x() > 10; }));
    // At each high kick the far panel must hang down, even though the
    // shared swing joint rises. Measure relative to the asymmetric cut.
    const auto &coat = piece(s, "Coat");
    const auto skin = bindSkin(rig, coat);
    for (int heel : {HeelL, HeelR}) {
        bool kicked = false;
        for (const auto &pose : run) {
            const auto hips = pose.skin[Hips].inverted();
            const auto foot = hips.map(pose.skin[heel].map(rig[heel])) - rig[CoatTip];
            if (foot.z() > -.50f * rig.trainLength || foot.y() < -.72f * rig.trainLength)
                continue;
            kicked = true;
            auto rise = [&](int index) {
                const SkinPoint hem{coat.points.at(index), skin.at(index)};
                return hips.map(hem.position(pose)).y() - hem.point.y();
            };
            const int near = heel == HeelL ? 46 : 82;
            CHECK(rise(near) > rise(128 - near) + .08f * rig.trainLength);
            CHECK(rise(64) < .22f * rig.trainLength);
        }
        CHECK(kicked);
    }
    save(s, dgen, {});
    auto loaded = load(dgen);
    CHECK(loaded.meshes.first().faces == s.meshes.first().faces);
    CHECK(loaded.anatomy.outfit == s.anatomy.outfit && currentMaster(loaded));
    CHECK(WardrobeBinding(loaded, loaded.meshes.first()).coveredFaces() == covered);
    exportMotion(loaded, glb);
    CHECK(motionData(loaded.motion) == before);
    QFile file(glb);
    CHECK(file.open(QIODevice::ReadOnly));
    auto bytes = file.readAll();
    CHECK(bytes.startsWith("glTF") && bytes.size() > 20);
    auto len = qFromLittleEndian<quint32>(bytes.constData() + 12);
    const auto doc = QJsonDocument::fromJson(bytes.mid(20, len)).object();
    const auto nodes = doc["nodes"].toArray();
    const auto channels = doc["animations"].toArray().first().toObject()["channels"].toArray();
    int translated = 0, rotated = 0;
    for (auto channel : channels) {
        auto target = channel.toObject()["target"].toObject();
        if (!nodes.at(target["node"].toInt()).toObject()["name"].toString().startsWith("Cloth."))
            continue;
        translated += target["path"] == "translation";
        rotated += target["path"] == "rotation";
    }
    CHECK(translated == clothCount && rotated == clothCount);
    const auto meshes = doc["meshes"].toArray();
    CHECK(meshes.size() == loaded.meshes.size());
    auto first = meshes.first().toObject();
    CHECK(first["name"] == "Body");
    auto index = first["primitives"].toArray().first().toObject()["indices"].toInt();
    CHECK(doc["accessors"].toArray().at(index).toObject()["count"] ==
          (s.meshes.first().faces.size() - covered) * 6);
}
static void checkLightAurora(Scene s) {
    for (auto &m : s.meshes)
        if (m.name.startsWith("Wear.Shoulder"))
            m.visible = false;
    const auto original = s;
    execute(
        s, {{"command", "atelier.set"}, {"values", J{{"ease", 5}, {"coat", false}, {"brooch", false}}}});
    validate(s);
    CHECK(!piece(s, "ShoulderMantle").visible && !piece(s, "ShoulderLining").visible);
    const auto &shirt = piece(s, "Doublet");
    const int offset = shirt.points.size() / 2;
    int panels = 0;
    while (panels < shirt.faces.size() && shirt.faces[panels].front() < offset)
        ++panels;
    CHECK(panels > 0 && 2 * panels <= shirt.faces.size());
    for (int i = 0; i < panels; ++i) {
        const auto &outer = shirt.faces[i], &lining = shirt.faces[i + panels];
        CHECK(lining[0] == outer[0] + offset && lining[2] == outer[2] + offset);
    }
    for (QString name : {"Jewels", "Settings"}) {
        auto boots = piece(original, name).points;
        const auto removed = boots.removeIf([](V p) { return p.y() > .8f; });
        CHECK(removed > 0 && boots.size() == 2 * removed && piece(s, name).points == boots);
    }
    // One closed strip has Euler characteristic two, even with the pin removed.
    const auto &lapel = piece(s, "Lapels");
    CHECK(lapel.points.size() - topologyStats(lapel)["edges"].toInt() + lapel.faces.size() == 2);
    const auto &body = s.meshes.first();
    const auto rig = skeleton(s);
    const WardrobeBinding fit(s, body, &rig);
    // Outer and inner edges travel together, with normalized GPU/export weights.
    for (QString name : {"Braid", "Lapels", "Brass", "SleeveTrim"}) {
        const auto &garment = piece(s, name);
        const auto skin = fit.skin(rig, garment);
        CHECK(skin.size() == garment.points.size());
        for (int i = 0; i < skin.size() / 2; ++i) {
            const auto &outer = skin[i], &inner = skin[i + skin.size() / 2];
            CHECK(outer.joints == inner.joints && outer.weights == inner.weights &&
                  outer.shape == inner.shape);
            const auto &w = outer.weights;
            CHECK(w[0] + w[1] + w[2] + w[3] == 255);
        }
    }
    const auto braid = fit.skin(rig, piece(s, "Braid"));
    for (int shoulder : {ClavicleL, ClavicleR})
        CHECK(std::ranges::any_of(braid, [&](const Skin &w) {
            for (int k = 0; k < 4; ++k)
                if (w.joints[k] == shoulder && w.weights[k] > 0)
                    return true;
            return false;
        }));
    const auto &seam = piece(s, "SleeveTrim");
    const auto weights = fit.skin(rig, seam);
    const auto bent = armTestPose(rig, armTests.indexOf("elbowBend"));
    const int half = seam.points.size() / 4; // Outer layer, one sleeve.
    CHECK(half > 0 && weights.size() == seam.points.size());
    auto center = [&](int k) {
        auto at = [&](int j) { return SkinPoint{seam.points[j], weights[j]}.position(bent); };
        return (at(k) + at(k + 1)) * .5f;
    };
    for (int i = 0; i < half; i += 2) {
        V left = center(i), right = center(i + half);
        left.setX(-left.x());
        CHECK((left - right).length() < .001f);
    }
    // The short cut pins both strips to the waist, including the inner faces.
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    const auto running = skeleton(s);
    CHECK(running.cloth && running.clothSize() == 20);
    const auto tails = bindSkin(running, piece(s, "Ribbons"));
    const auto tips = bindSkin(running, piece(s, "RibbonTrim"));
    CHECK(tails.size() == 220 && tips.size() == 40);
    const auto frames = sampleClip(running, s.motion);
    for (int k : {0, 1}) {
        const int slot = k * 10 + 9;
        CHECK(tails[55 * k + 50].joints[0] == Hips);
        CHECK(tails[55 * k].joints[0] == running.clothStart() + slot);
        CHECK(tips[10 * k].joints == tails[55 * k].joints);
        CHECK(tips[10 * k + 20].weights == tips[10 * k].weights);
        CHECK(std::ranges::any_of(frames, [&](const Pose &frame) {
            return (frame.clothOffsets[slot] - frames.first().clothOffsets[slot]).length() > .005f;
        }));
        for (const auto &frame : frames) {
            CHECK(frame.clothOffsets[k * 10].length() < .00001f);
            CHECK(std::isfinite(frame.clothOffsets[slot].length()));
        }
    }
    s.motion.physics = false;
    CHECK(!skeleton(s).cloth);
    s.motion.physics = true;
    // Exercise the armhole and keep the braids within the cloth without a sash.
    execute(s, {{"command", "anatomy.set"}, {"values", J{{"waist", 125}, {"chest", 80}}}});
    execute(s, {{"command", "atelier.set"}, {"values", J{{"sleeve", 2}, {"belt", false}}}});
    validate(s);
    CHECK(!skeleton(s).cloth);
}
// Thickness of the sleeves, without the hands: mean distance to the axis of each ring.
static double sleeveRadius(const Mesh &shirt) {
    V centre;
    int count = 0;
    double total = 0;
    auto each = [&](auto visit) {
        for (int i = 0; i < shirt.points.size() / 2; ++i)
            if (shirt.points[i].x() > .33f && shirt.points[i].x() < .36f)
                visit(shirt.points[i]);
    };
    each([&](V p) { centre += p; ++count; });
    CHECK(count > 8);
    centre /= count;
    each([&](V p) { total += (p - centre).length(); });
    return total / count;
}
static int exportedTriangles(const Scene &s) {
    QTemporaryDir dir;
    const auto path = dir.filePath("still.glb");
    exportModel(s, path);
    QFile file(path);
    CHECK(file.open(QIODevice::ReadOnly));
    const auto bytes = file.readAll();
    const auto size = qFromLittleEndian<quint32>(bytes.constData() + 12);
    const auto doc = QJsonDocument::fromJson(bytes.mid(20, size)).object();
    for (const auto &mesh : doc["meshes"].toArray())
        if (mesh.toObject()["name"].toString().startsWith("Body")) {
            const auto first = mesh.toObject()["primitives"].toArray().first().toObject();
            return doc["accessors"].toArray().at(first["indices"].toInt()).toObject()["count"].toInt() / 3;
        }
    CHECK(false);
    return 0;
}
static void checkSlim(Scene s) {
    CHECK(s.anatomy.outfit["slim"] == 70 && outfitPreset("ranger")["slim"] == 0);
    auto old = s.anatomy.outfit;
    old.remove("slim");
    fillFabricDefaults(old);
    CHECK(old["slim"] == 0);
    for (int bad : {-1, 101})
        reject(s, {{"command", "atelier.set"}, {"values", J{{"slim", bad}}}});
    const auto slim = s;
    execute(s, {{"command", "atelier.set"}, {"values", J{{"slim", 0}}}});
    // Only the clothes change. The body, its topology and the shoes keep every point.
    CHECK(s.meshes.first().points == slim.meshes.first().points);
    CHECK(piece(s, "Vamps").points == piece(slim, "Vamps").points);
    CHECK(piece(s, "Doublet").faces == piece(slim, "Doublet").faces);
    const double full = sleeveRadius(piece(s, "Doublet")), thin = sleeveRadius(piece(slim, "Doublet"));
    CHECK(thin < .82 * full && thin > .5 * full);
    auto shoulder = [](const Mesh &m) {
        float x = 0;
        for (const V &p : m.points)
            if (p.y() > 1.44f)
                x = std::max(x, p.x());
        return x;
    };
    CHECK(shoulder(piece(slim, "Doublet")) < shoulder(piece(s, "Doublet")) - .015f);
    // The covered skin would cross the slim cloth, so a still export leaves it out.
    const auto &body = s.meshes.first();
    const int covered = WardrobeBinding(slim, slim.meshes.first()).coveredFaces();
    CHECK(covered > 0 && exportedTriangles(s) == body.faces.size() * 2);
    CHECK(exportedTriangles(slim) == (body.faces.size() - covered) * 2);
}
// What the viewport needs to draw folds and braids on the garments.
static void checkDrapery(Scene s) {
    auto &shirt = piece(s, "Doublet");
    const auto cloth = drapery(s, shirt);
    CHECK(cloth.kind == Drape::Doublet && cloth.field.size() == shirt.points.size() && cloth.down.empty());
    // The braid passes through the points of its seam, and both sides of it exist.
    CHECK(std::ranges::any_of(cloth.field, [](float d) { return std::abs(d) < .5f; }));
    CHECK(std::ranges::any_of(cloth.field, [](float d) { return d > 5 && d < 30; }));
    CHECK(std::ranges::any_of(cloth.field, [](float d) { return d < -5 && d > -30; }));
    const auto &coat = piece(s, "Coat");
    const auto train = drapery(s, coat);
    CHECK(train.kind == Drape::Skirt && train.field.size() == coat.points.size() &&
          train.down.size() == coat.points.size());
    const auto [top, hem] = std::ranges::minmax(train.down);
    CHECK(top == 0 && hem == 1);
    for (int i = 0; i < coat.points.size(); ++i)
        if (train.down[i] == 0)
            CHECK(coat.points[i].y() > 1);
    CHECK(drapery(s, piece(s, "ShoulderMantle")).kind == Drape::Mantle);
    for (QString name : {"Belt", "Jewels", "Braid"})
        CHECK(drapery(s, piece(s, name)).kind == Drape::None);
    CHECK(drapery(s, s.meshes.first()).kind == Drape::None);
    // A braid keeps its mesh when there is no garment to draw it on.
    CHECK(paintedBraid(s, piece(s, "SleeveTrim")) == 0 && paintedBraid(s, piece(s, "Braid")) > 0);
    CHECK(paintedBraid(s, piece(s, "Piping")) > 0 && paintedBraid(s, piece(s, "Lapels")) < 0);
    const auto &braid = piece(s, "Braid");
    const int first = paintedBraid(s, braid);
    CHECK(!drawnByShader(braid, braid.faces.first(), first) && drawnByShader(braid, {first, first + 1}, first));
    for (auto &m : s.meshes)
        if (m.name == "Wear.Doublet" || m.name == "Wear.Coat")
            m.visible = false;
    for (QString name : {"SleeveTrim", "Braid", "Piping"})
        CHECK(paintedBraid(s, piece(s, name)) < 0);
    execute(s, {{"command", "atelier.create"}, {"style", "ranger"}});
    const auto plain = drapery(s, piece(s, "Doublet"));
    CHECK(plain.kind == Drape::Doublet && std::ranges::none_of(plain.field, [](float d) { return std::abs(d) < 30; }));
}
// The hooded mantle: its own cut, hair under the hood and pieces that follow the right bones.
static void checkHood(Scene s) {
    CHECK(outfitPreset("hooded")["hood"] == true && outfitPreset("aurora")["hood"] == false);
    auto old = outfitPreset("aurora");
    old.remove("hood");
    fillFabricDefaults(old);
    CHECK(old == outfitPreset("aurora"));
    execute(s, {{"command", "strands.create"}, {"style", "vivo"}});
    auto hair = [](const Scene &scene) {
        QList<QList<V>> points;
        for (int i = wardrobeEnd(scene); i < scene.meshes.size(); ++i)
            points << scene.meshes.at(i).points;
        return points;
    };
    const auto loose = hair(s);
    const auto style = s.anatomy.hair;
    const auto face = s.meshes.first().points;
    execute(s, {{"command", "atelier.create"}, {"style", "hooded"}});
    validate(s);
    CHECK(s.anatomy.hair == style && s.meshes.first().points == face);
    for (QString name :
         {"Hood", "HoodLining", "HoodBand", "HoodTrim", "HoodCowl", "Vambraces", "VambraceTrim",
          "WristTrim", "KneePlates", "Undershirt", "CollarLining", "BezelTrim"})
        CHECK(!piece(s, name).points.empty());
    // The hair stays below the ridge and inside the cheeks of the hood.
    const auto tucked = hair(s);
    auto extent = [](const QList<QList<V>> &locks) {
        V most;
        for (const auto &points : locks)
            for (const V &p : points)
                most = V(std::max(most.x(), std::abs(p.x())), std::max(most.y(), p.y()),
                         std::max(most.z(), -p.z()));
        return most;
    };
    const V before = extent(loose), after = extent(tucked);
    float top = 0, wide = 0, deep = 0;
    for (const V &p : piece(s, "Hood").points) {
        top = std::max(top, p.y());
        wide = std::max(wide, p.x());
        deep = std::max(deep, -p.z());
    }
    CHECK(tucked != loose && after.x() < before.x() && after.x() < wide && after.y() < top &&
          after.z() < deep);
    // Taking the hood off gives back the same hairstyle, point by point.
    auto bare = s;
    execute(bare, {{"command", "atelier.set"}, {"values", J{{"hood", false}}}});
    CHECK(hair(bare) == loose);
    execute(bare, {{"command", "atelier.set"}, {"values", J{{"hood", true}}}});
    CHECK(hair(bare) == tucked);
    execute(bare, {{"command", "atelier.clear"}});
    CHECK(hair(bare) == loose);
    reject(s, {{"command", "atelier.set"}, {"values", J{{"hood", 1}}}});

    const auto rig = skeleton(s);
    const auto &hood = piece(s, "Hood");
    const auto weights = bindSkin(rig, hood);
    const auto high = std::ranges::max_element(hood.points, {}, [](const V &p) { return p.y(); }) -
                      hood.points.begin();
    const auto low = std::ranges::min_element(hood.points, {}, [](const V &p) { return p.y(); }) -
                     hood.points.begin();
    auto share = [](const Skin &skin, int joint) {
        int sum = 0;
        for (int k = 0; k < 4; ++k)
            if (skin.joints[k] == joint)
                sum += skin.weights[k];
        return sum;
    };
    CHECK(share(weights.at(high), Head) == 255 && share(weights.at(low), Chest) > 200);
    for (const auto &skin : weights)
        CHECK(skin.weights[0] + skin.weights[1] + skin.weights[2] + skin.weights[3] == 255);

    const auto cloth = drapery(s, hood);
    CHECK(cloth.kind == Drape::Hood && cloth.field.size() == hood.points.size() &&
          cloth.down.size() == hood.points.size());
    CHECK(drapery(s, piece(s, "Coat")).kind == Drape::Panels &&
          drapery(s, piece(s, "Doublet")).kind == Drape::Tunic);
    CHECK(paintedBraid(s, piece(s, "Braid")) > 0 && paintedBraid(s, piece(s, "SleeveTrim")) == 0);
    // The train is short over the shins, longest at the sides and rises again at the back.
    float front = 9, side = 9, back = 9;
    for (const V &p : piece(s, "Coat").points) {
        const float angle = std::abs(std::atan2(p.x(), p.z()));
        (angle < .35f    ? front
         : angle > 2.95f ? back
                         : side) = std::min(angle < .35f    ? front
                                            : angle > 2.95f ? back
                                                            : side,
                                            p.y());
    }
    CHECK(side < back - .1f && back < front - .05f);
}
// Farthest that a panel sinks into the one underneath, in metres.
static float crossing(const Scene &s, const Rig &r, const QList<Pose> &poses, int stride) {
    const auto &coat = piece(s, "Coat");
    const auto skin = bindSkin(r, coat);
    struct Sheet {
        int first, nx, ny;
    };
    std::array<Sheet, trainSheets> sheets;
    int first = 0;
    for (const auto &g : TrainCut(s.anatomy.outfit).pattern())
        if (g.panel == Panel::Coat) {
            sheets[g.sheet] = {first, g.nx, g.ny};
            first += (g.nx + 1) * (g.ny + 1);
        }
    CHECK(first == trainClothPoints() && coat.points.size() == 2 * first);
    // The middle of the back panel tells which way the normals of the grid point.
    const auto &back = sheets[2];
    const int middle = back.first + back.ny / 2 * (back.nx + 1) + back.nx / 2;
    const V normal = V::crossProduct(coat.points.at(middle + back.nx + 1) - coat.points.at(middle),
                                     coat.points.at(middle + 1) - coat.points.at(middle));
    const float outwards = normal.z() < 0 ? 1 : -1;
    float worst = 0;
    for (int frame = 0; frame < poses.size(); frame += stride) {
        QList<V> at(first);
        for (int i = 0; i < first; ++i)
            at[i] = SkinPoint{coat.points.at(i), skin.at(i)}.position(poses.at(frame));
        for (auto [upper, lower] : {QPair(0, 1), QPair(2, 1), QPair(2, 3), QPair(4, 3), QPair(4, 0)}) {
            const auto a = sheets[upper], b = sheets[lower];
            for (int row = 4; row <= a.ny; row += 2)
                for (int column = 0; column <= a.nx; column += 2) {
                    const V p = at[a.first + row * (a.nx + 1) + column];
                    float nearest = .05f, height = 0;
                    // The edge of the lower panel has no cloth on both sides to compare with.
                    for (int y = 1; y < b.ny; ++y)
                        for (int x = 1; x < b.nx; ++x) {
                            const int k = b.first + y * (b.nx + 1) + x;
                            const float distance = (p - at[k]).length();
                            if (distance >= nearest)
                                continue;
                            nearest = distance;
                            // Down the cloth and around the body, so that it points outwards.
                            const V n = V::crossProduct(at[k + b.nx + 1] - at[k - b.nx - 1],
                                                        at[k + 1] - at[k - 1])
                                            .normalized();
                            height = outwards * V::dotProduct(p - at[k], n);
                        }
                    worst = std::max(worst, -height);
                }
        }
    }
    return worst;
}
// The train sewn from panels: every shape closes, and the layers keep their order in motion.
static void checkPanels(Scene s) {
    CHECK(outfitPreset("hooded")["tail"] == "vee" && outfitPreset("aurora")["tail"] == "classic");
    auto old = outfitPreset("hooded");
    for (auto key : {"tail", "hoodDown", "points", "opening", "steps", "border"})
        old.remove(key);
    fillFabricDefaults(old);
    CHECK(old["tail"] == "classic" && old["hoodDown"] == false && !panelTrain(old));

    execute(s, {{"command", "strands.create"}, {"style", "vivo"}});
    execute(s, {{"command", "atelier.create"}, {"style", "hooded"}});
    execute(s, {{"command", "atelier.set"}, {"values", J{{"hood", false}}}});
    auto set = [&](J values) { execute(s, {{"command", "atelier.set"}, {"values", values}}); };
    const J plain{{"tail", "vee"}, {"points", 50}, {"opening", 25}, {"steps", 50}, {"border", 28}};
    QList<QList<V>> shapes;
    for (J values : {J{{"tail", "vee"}}, J{{"tail", "straight"}}, J{{"tail", "split"}},
                     J{{"points", 100}, {"opening", 100}, {"steps", 100}, {"border", 60}},
                     J{{"points", 0}, {"opening", 0}, {"steps", 0}, {"border", 12}}}) {
        set(plain);
        set(values);
        validate(s);
        CHECK(!shapes.contains(piece(s, "Coat").points));
        shapes << piece(s, "Coat").points;
    }
    set(plain);
    for (J values : {J{{"tail", "round"}}, J{{"tail", 1}}, J{{"points", 101}}, J{{"border", 11}},
                     J{{"steps", .5}}, J{{"hoodDown", 1}}})
        reject(s, {{"command", "atelier.set"}, {"values", values}});

    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    const auto r = skeleton(s);
    CHECK(r.cloth && r.jointCount() - r.clothStart() == trainColumns * trainRows &&
          r.hairChains.size() == panelChains && r.jointCount() <= 256);
    const auto cloth = bindSkin(r, piece(s, "Coat")), lining = bindSkin(r, piece(s, "TrainLining"));
    for (int i = 0; i < cloth.size(); ++i) {
        int sum = 0;
        for (int k = 0; k < 4; ++k) {
            sum += cloth.at(i).weights[k];
            CHECK(!cloth.at(i).weights[k] || cloth.at(i).joints[k] == Hips ||
                  (cloth.at(i).joints[k] >= r.clothStart() && cloth.at(i).joints[k] < r.jointCount()));
        }
        CHECK(sum == 255 && cloth.at(i).joints == lining.at(i).joints);
    }
    // A closed front puts the most cloth over a lifted knee.
    for (J values : {J{{"tail", "vee"}}, J{{"tail", "straight"}}, J{{"tail", "split"}},
                     J{{"tail", "vee"}, {"opening", 0}}, J{{"tail", "vee"}, {"steps", 0}}}) {
        set(plain);
        set(values);
        for (QString clip : {"run", "walk"}) {
            execute(s, {{"command", "motion.create"}, {"clip", clip}});
            const auto rig = skeleton(s);
            const float depth = crossing(s, rig, sampleClip(rig, s.motion), 4);
            // The cut at the ends of its range leaves the knee less room.
            const float limit = values.size() > 1 ? .010f : .005f;
            require(depth < limit, QString("Panels cross by %1 mm: %2, %3")
                                       .arg(1000 * depth)
                                       .arg(QJsonDocument(values).toJson(QJsonDocument::Compact), clip));
        }
    }
    set(plain);
    // A plain Aurora can wear the panels too. Without the coat there is nothing to shape.
    execute(s, {{"command", "atelier.create"}, {"style", "aurora"}});
    CHECK(skeleton(s).hairChains.size() > panelChains);
    set({{"tail", "split"}});
    validate(s);
    CHECK(panelTrain(s.anatomy.outfit) && drapery(s, piece(s, "Coat")).kind == Drape::Panels);
    set({{"coat", false}});
    CHECK(!panelTrain(s.anatomy.outfit));
}
// Worn down, the hood rests on the back and the hair hangs and swings as without it.
static void checkHoodDown(Scene s) {
    execute(s, {{"command", "strands.create"}, {"style", "vivo"}});
    execute(s, {{"command", "motion.create"}, {"clip", "walk"}});
    execute(s, {{"command", "atelier.create"}, {"style", "hooded"}});
    auto set = [&](J values) { execute(s, {{"command", "atelier.set"}, {"values", values}}); };
    auto hair = [](const Scene &scene) {
        QList<QList<V>> points;
        for (int i = wardrobeEnd(scene); i < scene.meshes.size(); ++i)
            points << scene.meshes.at(i).points;
        return points;
    };
    const auto up = piece(s, "Hood").points;
    const auto tucked = hair(s);
    CHECK(skeleton(s).hairChains.isEmpty());
    set({{"hood", false}});
    const auto loose = hair(s);
    set({{"hood", true}, {"hoodDown", true}});
    validate(s);
    CHECK(hair(s) == loose && loose != tucked);
    const auto rig = skeleton(s);
    CHECK(!rig.hairChains.isEmpty() && rig.jointCount() <= 256);
    const auto &hood = piece(s, "Hood");
    float top = 0, low = 9, deep = 0;
    for (const V &p : hood.points) {
        top = std::max(top, p.y());
        low = std::min(low, p.y());
        deep = std::max(deep, -p.z());
    }
    const float chin = s.anatomy.params["height"].toDouble() / 100;
    CHECK(top < .9f * chin && low > .65f * chin && deep > .1f);
    CHECK(drapery(s, hood).kind == Drape::HoodDown);
    for (const auto &skin : bindSkin(rig, hood)) {
        int sum = 0;
        for (int k = 0; k < 4; ++k) {
            sum += skin.weights[k];
            CHECK(!skin.weights[k] || skin.joints[k] == Chest || skin.joints[k] == Neck);
        }
        CHECK(sum == 255);
    }
    set({{"hoodDown", false}});
    CHECK(piece(s, "Hood").points == up && hair(s) == tucked);
}
// The cape hangs under the hood, moves with its own nodes and stays outside the body.
static void checkCape(Scene s) {
    auto old = outfitPreset("hooded");
    for (auto key : {"cape", "capeEnd", "capeLength", "capeFlare"})
        old.remove(key);
    fillFabricDefaults(old);
    CHECK(old == outfitPreset("hooded") && !caped(old));

    execute(s, {{"command", "strands.create"}, {"style", "vivo"}});
    execute(s, {{"command", "atelier.create"}, {"style", "hooded"}});
    auto set = [&](J values) { execute(s, {{"command", "atelier.set"}, {"values", values}}); };
    // Only one of them can use the simulation.
    set({{"cape", true}, {"hoodDown", true}, {"collar", false}});
    CHECK(s.anatomy.outfit["coat"] == false);
    set({{"coat", true}});
    CHECK(s.anatomy.outfit["cape"] == false);
    reject(s, {{"command", "atelier.set"}, {"values", J{{"cape", true}, {"coat", true}}}});
    set({{"cape", true}});
    for (J values : {J{{"capeEnd", "round"}}, J{{"capeLength", 123}}, J{{"capeFlare", -1}}, J{{"cape", 1}}})
        reject(s, {{"command", "atelier.set"}, {"values", values}});
    QList<QList<V>> shapes;
    for (J values : {J{{"capeEnd", "straight"}}, J{{"capeEnd", "split"}}, J{{"capeLength", 60}},
                     J{{"capeLength", 122}, {"capeFlare", 100}}, J{{"capeFlare", 0}},
                     J{{"capeEnd", "vee"}, {"capeLength", 118}, {"capeFlare", 50}}}) {
        set(values);
        validate(s);
        CHECK(!shapes.contains(piece(s, "Cape").points));
        shapes << piece(s, "Cape").points;
    }
    CHECK(drapery(s, piece(s, "Cape")).kind == Drape::Cape);

    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    const auto r = skeleton(s);
    const int free = capeColumns * capeRows;
    CHECK(r.cloth && r.clothSize() == free + 20 && r.jointCount() <= 256 &&
          r.hairChains.size() == panelChains);
    for (auto name : {"Cape", "CapeLining", "CapeHem", "CapeTrim"})
        for (const auto &skin : bindSkin(r, piece(s, name))) {
            int sum = 0;
            for (int k = 0; k < 4; ++k) {
                sum += skin.weights[k];
                CHECK(!skin.weights[k] || skin.joints[k] == Chest ||
                      (skin.joints[k] >= r.clothStart() && skin.joints[k] < r.clothStart() + free));
            }
            CHECK(sum == 255);
        }
    for (const auto &skin : bindSkin(r, piece(s, "Ribbons")))
        CHECK(skin.joints[0] == Hips || skin.joints[0] >= r.clothStart() + free);
    for (QString end : {"vee", "split", "straight"}) {
        set({{"capeEnd", end}});
        for (QString clip : {"run", "walk", "idle"}) {
            execute(s, {{"command", "motion.create"}, {"clip", clip}});
            const auto rig = skeleton(s);
            const auto frames = sampleClip(rig, s.motion);
            const auto &cloth = piece(s, "Cape");
            const auto skin = bindSkin(rig, cloth);
            const auto body = bodyCapsules(s, rig);
            const float unit = s.anatomy.params["height"].toDouble() / 180000;
            float depth = 0, step = 0, seam = 0;
            QList<V> before;
            for (int f = 0; f <= frames.size(); ++f) {
                const auto &pose = frames.at(f % frames.size());
                QList<V> now;
                for (int i = 0; i < cloth.points.size() / 2; ++i) {
                    const V p = pose.transform(skin.at(i)).map(cloth.points.at(i));
                    CHECK(std::isfinite(p.length()));
                    now << p;
                    // The yoke lies on the back by design. Look at the free cloth.
                    if (skin.at(i).joints[0] == Chest)
                        continue;
                    for (const auto &c : body) {
                        const V a = pose.skin[c.from].map(c.a), axis = pose.skin[c.to].map(c.b) - a;
                        const float t = std::clamp(V::dotProduct(p - a, axis) /
                                                       std::max(1.e-9f, axis.lengthSquared()), 0.f, 1.f);
                        depth = std::max(depth, std::lerp(c.start, c.end, t) - (p - a - t * axis).length());
                    }
                }
                for (int i = 0; i < before.size(); ++i)
                    (f == frames.size() ? seam : step) =
                        std::max(f == frames.size() ? seam : step, (now.at(i) - before.at(i)).length());
                before = now;
            }
            const auto report = QString("Cape %1, %2: depth %3 mm, step %4 mm, loop %5 mm")
                                    .arg(end, clip).arg(depth / unit).arg(step / unit).arg(seam / unit);
            // The seam of the loop must not jump more than the clip itself does.
            require(depth < 20 * unit && step < 260 * unit && seam < 1.2f * step + 4 * unit, report);
        }
    }
    // Without its physics the cape follows the body.
    set({{"simulate", false}});
    CHECK(!skeleton(s).cloth);
    for (const auto &skin : bindSkin(skeleton(s), piece(s, "Cape")))
        CHECK(skin.joints[0] == Chest || skin.joints[0] == Hips);
}
// Fitted shells must keep their body's influences even where two limbs approach one another.
static void checkFit(Scene s) {
    execute(s, {{"command", "atelier.create"}, {"style", "aurora"}});
    validate(s);
    checkSlim(s);
    checkDrapery(s);
    checkHood(s);
    checkPanels(s);
    checkHoodDown(s);
    checkCape(s);
    // The checks below compare the cloth with the skin, so they need the plain cut.
    execute(s, {{"command", "atelier.set"}, {"values", J{{"slim", 0}}}});
    checkLightAurora(s);
    const auto &body = s.meshes.first();
    const auto rig = skeleton(s);
    WardrobeBinding fit(s, body, &rig);
    CHECK(fit.coveredFaces() > 0 && fit.coveredFaces() < body.faces.size());
    checkWardrobeExport(s, fit.coveredFaces());
    checkCloth(s);
    const auto skin = bindSkin(rig, body);
    const auto &patches = bodyPatches();
    const auto bent = armTestPose(rig, armTests.indexOf("elbowBend"));
    const auto squat = legTestPose(rig, legTests.indexOf("squat"));
    for (QString name : {"Doublet", "Trousers"}) {
        const auto &garment = piece(s, name);
        const auto weights = fit.skin(rig, garment);
        CHECK(weights.size() == garment.points.size());
        int face = 0;
        for (int k = 0; k < patches.size(); ++k) {
            auto [zone, row, col, digit, segment] = patches.at(k);
            bool covered = name == "Doublet" ? (zone == Zone::Torso && row >= 3 && row <= 19) ||
                                                   (zone == Zone::Arm && row >= 1 && row <= 12)
                                             : (zone == Zone::Torso && row <= 4) ||
                                                   (zone == Zone::Leg && row >= 1 && row <= 15);
            if (!covered)
                continue;
            for (int f = 0; f < 4; ++f) {
                const auto &base = body.faces.at(4 * k + f);
                const auto &shell = garment.faces.at(face++);
                for (int c = 0; c < base.size(); ++c) {
                    const auto &influence = skin.at(base[c]);
                    for (int layer = 0; layer < 2; ++layer) {
                        const int id = shell[c] + layer * garment.points.size() / 2;
                        const auto &bound = weights.at(id);
                        CHECK(influence.weights == bound.weights && influence.joints == bound.joints &&
                              influence.shape == bound.shape);
                        const auto &pose = name == "Doublet" ? bent : squat;
                        auto a = SkinPoint{body.points.at(base[c]), influence}.position(pose);
                        auto b = SkinPoint{garment.points.at(id), bound}.position(pose);
                        CHECK((a - b).length() < .014f);
                    }
                }
            }
        }
        CHECK(face > 0);
    }
    auto detail = body;
    subdivideSurface(detail);
    WardrobeBinding fine(s, detail);
    CHECK(fine.coveredFaces() == fit.coveredFaces() * 4);
    for (int f = 0; f < detail.faces.size(); ++f)
        CHECK(fine.hides(f) == fit.hides(f / 4));
    for (const auto &pt : piece(s, "Hem").points)
        CHECK(pt.y() > .15f);
    for (auto &m : s.meshes)
        if (m.name == "Wear.Doublet")
            m.visible = false;
    const int withoutShirt = WardrobeBinding(s, s.meshes.first()).coveredFaces();
    CHECK(withoutShirt > 0 && withoutShirt < fit.coveredFaces());
    for (int i = wardrobeStart(s); i < wardrobeEnd(s); ++i)
        s.meshes[i].visible = false;
    CHECK(WardrobeBinding(s, s.meshes.first()).coveredFaces() == 0);
    execute(s, {{"command", "atelier.clear"}});
    CHECK(WardrobeBinding(s, s.meshes.first()).coveredFaces() == 0);
}
int main() {
    try {
        Scene s;
        reject(s, {{"command", "atelier.create"}, {"profile", "male"}, {"style", "unknown"}});
        CHECK(s.meshes.empty());
        execute(s, {{"command", "anatomy.create"}, {"profile", "female"}});
        auto original = s.active().points;
        for (QString style : {"aurora", "hooded", "astral", "ranger", "academy"}) {
            execute(s, {{"command", "atelier.create"}, {"style", style}});
            validate(s);
            CHECK(wardrobeStart(s) == 1 && original == s.meshes.first().points);
            auto animated = s;
            execute(animated, {{"command", "motion.create"}, {"clip", "walk"}});
            auto r = skeleton(animated);
            CHECK(r.cloth && r.jointCount() <= 256);
            auto posed = sampleClip(r, animated.motion);
            for (QString name : {"Coat", "Hem", "Piping"}) {
                const auto &m = piece(animated, name);
                auto skin = bindSkin(r, m);
                CHECK(skin.first().joints[0] >= r.clothStart());
                CHECK(
                    std::isfinite(SkinPoint{m.points.first(), skin.first()}.position(posed.last()).y()));
            }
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
        auto legacy = s;
        legacy.anatomy.outfit.remove("simulate");
        for (auto c : fabricSettings)
            legacy.anatomy.outfit.remove(c.key);
        save(legacy, path, {});
        CHECK(load(path).anatomy.outfit == p);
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
        checkFit(male);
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
