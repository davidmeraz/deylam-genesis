#include "appearance/celestial.h"
#include <QFile>
#include <QJsonDocument>
#include <QtEndian>
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Celestial line %1").arg(__LINE__))
static void reject(Scene &s, J j) {
    auto before = s;
    bool failed = false;
    try {
        execute(s, j);
    } catch (std::runtime_error &) {
        failed = true;
    }
    CHECK(failed && s.celestial == before.celestial && s.materials == before.materials);
}
int main() {
    try {
        QTemporaryDir dir;
        Scene s;
        execute(s, {{"command", "atelier.create"}, {"profile", "female"}, {"style", "astral"}});
        execute(s, {{"command", "celestial.frame"}});
        CHECK(s.cam.ortho && s.cam.span > .3 && s.cam.span < 1);
        auto span = s.cam.span;
        execute(s, {{"command", "celestial.frame"}, {"region", "full"}});
        CHECK(s.cam.span > span);
        auto path = dir.filePath("dress.dgen");
        save(s, path, {});
        s = load(path);
        CHECK(s.celestial.empty() && s.materials.empty());
        CHECK(lighting(s)["clothFolds"] == 80 && QColor(lighting(s)["clothShade"].toString()).isValid());
        CHECK(surface(s, s.meshes.front()).settings()["role"] == "skin");
        for (auto preset : {"studio", "sunset", "moon"}) {
            execute(s, {{"command", "celestial.apply"}, {"preset", preset}});
            CHECK(lighting(s)["enabled"].toBool());
        }
        reject(s, {{"command", "celestial.apply"}, {"preset", "fog"}});
        for (auto bad : {J{{"width", 41}}, J{{"enabled", 1}}, J{{"angle", 2}}, J{{"softness", 1.5}},
                         J{{"ink", "#xyz"}}, J{{"clothFolds", 101}}, J{{"clothFolds", -1}}, J{{"clothShade", "lila"}}})
            reject(s, {{"command", "celestial.set"}, {"values", bad}});
        execute(s, {{"command", "celestial.set"}, {"values", J{{"azimuth", -95}, {"ink", "#112233"}}}});
        CHECK(lighting(s)["lineMode"] == "auto" && lighting(s)["jawShadow"] == 0 &&
              lighting(s)["rootShadow"] == 0 && lighting(s)["hairShadow"] == 0 && lighting(s)["hairInk"] == 0);
        for (auto bad :
             {J{{"lineMode", "invalid"}}, J{{"lineWidth", 41}}, J{{"lineJaw", -1}}, J{{"hairInk", 101}},
              J{{"hairInk", -1}}, J{{"rootShadow", 101}}, J{{"hairShadow", 101}}, J{{"hairShadow", -1}}, J{{"jawShadow", 101}},
              J{{"lineColor", "bad"}}, J{{"lineStrokes", A{A{A{1, 2, 3}}}}},
              J{{"lineStrokes", A{A{A{1, 2, 3}, A{2, 3, "bad"}}}}}})
            reject(s, {{"command", "celestial.set"}, {"values", bad}});
        A points;
        for (int i = 0; i <= maxInkPoints; ++i)
            points.append(A{0, 1500, i});
        reject(s, {{"command", "celestial.set"}, {"values", J{{"lineStrokes", A{points}}}}});
        A strokes{A{A{30, 1580, 58}, A{35, 1582, 54}}};
        execute(
            s,
            {{"command", "celestial.set"},
             {"values",
              J{{"lineMode", "anime"}, {"lineJaw", 84}, {"jawShadow", 64}, {"lineStrokes", strokes}}}});
        execute(s, {{"command", "celestial.apply"}, {"preset", "moon"}});
        CHECK(lighting(s)["lineStrokes"].toArray() == strokes && lighting(s)["lineJaw"] == 84);
        execute(s, {{"command", "celestial.set"}, {"values", J{{"azimuth", -95}, {"ink", "#112233"}}}});
        execute(s, {{"command", "celestial.set"}, {"values", J{{"hairShadow", 64}, {"hairInk", 81}}}});
        execute(s, {{"command", "scene.select"}, {"object", "Wear.Doublet"}});
        auto orig = s.active().color;
        for (auto bad :
             {J{{"role", "glass"}}, J{{"color", "blue"}}, J{{"outline", 5}}, J{{"shine", -1}}})
            reject(s, {{"command", "celestial.material"}, {"values", bad}});
        reject(s,
               {{"command", "celestial.material"}, {"object", "Unknown"}, {"values", J{{"shine", 2}}}});
        execute(s, {{"command", "celestial.material"},
                    {"values",
                     J{{"role", "metal"}, {"color", "#4488ff"}, {"shine", 24}, {"emission", 35}}}});
        execute(s, {{"command", "atelier.set"}, {"values", J{{"sleeve", 3}}}});
        auto f = surface(s, s.active());
        CHECK(f.role == 3 && f.color.name() == "#4488ff" && f.shine == 24 && s.active().color == orig);
        save(s, path, {});
        auto t = load(path);
        CHECK(lighting(t)["jawShadow"] == 64 && lighting(t)["hairShadow"] == 64 &&
              lighting(t)["hairInk"] == 81);
        CHECK(t.celestial == s.celestial && t.materials == s.materials);
        Scene part = t;
        part.meshes = {s.active()};
        auto file = dir.filePath("part.glb");
        exportModel(part, file);
        QFile glb(file);
        CHECK(glb.open(QIODevice::ReadOnly));
        const auto bytes = glb.readAll();
        CHECK(bytes.startsWith("glTF") && bytes.size() > 20);
        const auto jsonSize = qFromLittleEndian<quint32>(bytes.constData() + 12);
        auto doc = QJsonDocument::fromJson(bytes.mid(20, jsonSize)).object();
        auto materials = doc.value("materials").toArray();
        CHECK(materials.size() == 1);
        auto mat = materials.first().toObject();
        CHECK(mat["name"] == "Wear.Doublet.metal");
        auto pbr = mat["pbrMetallicRoughness"].toObject();
        CHECK(pbr["metallicFactor"].toDouble(1) == 1);
        CHECK(std::abs(pbr["roughnessFactor"].toDouble() - .784) < .001);
        CHECK(std::abs(mat["emissiveFactor"].toArray().at(2).toDouble() - .35) < .001);
        bool rig = false;
        auto meshes = loadModel(file, rig);
        CHECK(meshes.size() == 1 && meshes.first().color.name() == "#4488ff");
        execute(s, {{"command", "celestial.clearMaterial"}});
        CHECK(s.materials.empty() && surface(s, s.active()).color == orig);
        execute(t, {{"command", "celestial.reset"}});
        CHECK(t.celestial.empty() && t.materials.empty());
        return 0;
    } catch (std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
