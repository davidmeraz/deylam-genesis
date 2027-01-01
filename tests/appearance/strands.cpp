#include "appearance/identity.h"
#include "appearance/strands.h"
#include "modeling/topology.h"
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Strands line %1").arg(__LINE__))
void rejects(Scene &s, J j) {
    auto old = s;
    bool failed = false;
    try {
        execute(s, j);
    } catch (std::exception &) {
        failed = true;
    }
    CHECK(failed && old.anatomy.hair == s.anatomy.hair && old.anatomy.evaluated == s.anatomy.evaluated);
}
void validate(Scene &s) {
    CHECK(currentMaster(s));
    CHECK(s.meshes[firstLock(s) - 1].name == "Hair.Cap");
    for (int i = firstLock(s) - 1; i < s.meshes.size(); i++) {
        auto &mesh = s.meshes[i];
        auto r = mesh.update();
        CHECK(r["isolated"] == 0 && r["boundary"] == 0 && r["degenerate"] == 0 && r["nonManifold"] == 0);
        auto t = topologyStats(mesh);
        CHECK(t["orientation"] == 0 && mesh.points.size() - t["edges"].toInt() + mesh.faces.size() == 2);
        double volume = 0;
        V base = mesh.points[0];
        for (auto &f : mesh.faces)
            for (int k = 2; k < f.size(); k++)
                volume +=
                    V::dotProduct(mesh.points[f[0]] - base, V::crossProduct(mesh.points[f[k - 1]] - base,
                                                                            mesh.points[f[k]] - base));
        CHECK(volume > 0);
    }
}
int main() {
    try {
        Scene s;
        rejects(s, {{"command", "strands.create"}, {"style", "bad"}, {"profile", "male"}});
        CHECK(s.meshes.empty());
        execute(s, {{"command", "anatomy.create"}, {"profile", "female"}});
        execute(s, {{"command", "strands.create"}, {"style", "bob"}});
        CHECK(firstLock(s) == 2 && selectedLock(s) == 0);
        validate(s);
        {
            auto live = s;
            execute(live, {{"command", "strands.create"}, {"style", "vivo"}});
            CHECK(firstLock(live) == firstLock(s));
            CHECK(live.anatomy.hair.style == "vivo");
            CHECK(readHair(hairData(live.anatomy.hair)) == live.anatomy.hair);
            validate(live);
            execute(live, {{"command", "motion.create"}, {"clip", "walk"}});
            CHECK(live.motion.physics && live.motion.secondaryDynamics);
        }
        {
            Scene trial = s;
            int first = firstLock(trial);
            for (int i = first; i < trial.meshes.size(); ++i)
                trial.meshes[i].visible = false;
            const auto hair = trial.anatomy.hair;
            J check{{"command", "strands.coverage"}, {"lowerMm", 8}};
            J fill{{"command", "strands.fill"}, {"lowerMm", 8}, {"preview", true}};
            rejects(trial, {{"command", "strands.fill"}, {"lowerMm", 11}});
            rejects(trial, {{"command", "strands.fill"}, {"preview", 42}});
            auto empty = execute(trial, check);
            CHECK(empty["exposed"] == 189 && empty["changed"] == 0);
            auto proposal = execute(trial, fill);
            CHECK(proposal["inner"] == 27 && proposal["transition"].toInt() > 0 &&
                  proposal["remaining"].toInt() < proposal["exposed"].toInt());
            CHECK(trial.anatomy.hair == hair);
            fill["preview"] = false;
            CHECK(execute(trial, fill) == proposal);
            CHECK(execute(trial, check)["exposed"] == proposal["remaining"]);
            CHECK(trial.anatomy.hair.locks.mid(0, hair.locks.size()) == hair.locks);
            CHECK(!trial.meshes.at(first).visible && trial.meshes.at(first - 1).visible);
            CHECK(execute(trial, {{"command", "strands.diagnose"}})["issues"] == 0);
            validate(trial);
            const auto generated = trial.anatomy.hair;
            CHECK(execute(trial, fill)["changed"] == 0 && trial.anatomy.hair == generated);
            fill["replaceFill"] = true;
            CHECK(execute(trial, fill)["removed"] == proposal["changed"]);
            CHECK(trial.anatomy.hair == generated);
            QTemporaryDir tmp;
            auto saved = tmp.filePath("fill.dgen");
            save(trial, saved, {});
            CHECK(load(saved).anatomy.hair == generated);
            auto extended = generated;
            while (extended.locks.size() < maxLocks)
                extended.locks.append(generated.locks.first());
            CHECK(readHair(hairData(extended)) == extended);
            extended.locks.append(generated.locks.first());
            bool overflow = false;
            try {
                readHair(hairData(extended));
            } catch (const std::exception &) {
                overflow = true;
            }
            CHECK(overflow);
            trial.anatomy.hair.locks.last().protectedRoot = true;
            rejects(trial, fill);
        }
        {
            Scene trial = s;
            rejects(trial, {{"command", "strands.fit"}, {"adhesion", 101}});
            rejects(trial, {{"command", "strands.hairline"}, {"lowerMm", -26}});
            rejects(trial, {{"command", "strands.anchor"}, {"index", 999}});
            rejects(trial, {{"command", "strands.set"}, {"values", J{{"frontVolume", 126}}}});
            execute(trial, {{"command", "strands.set"}, {"values", J{{"frontVolume", 93}}}});
            execute(trial,
                    {{"command", "strands.edit"}, {"index", 0}, {"values", J{{"protected", true}}}});
            auto original = trial.anatomy.hair;
            auto hidden = firstLock(trial) + 1;
            trial.meshes[hidden].visible = false;
            J fit{{"command", "strands.fit"},
                  {"lowerMm", 4},
                  {"peakMm", 3},
                  {"coverage", 22},
                  {"preview", true}};
            auto pending = execute(trial, fit);
            CHECK(trial.anatomy.hair == original && pending["changed"].toInt() > 0);
            fit["preview"] = false;
            CHECK(execute(trial, fit) == pending);
            auto result = execute(trial, {{"command", "strands.diagnose"}});
            CHECK(result["issues"] == 0 &&
                  result["roots"].toArray().size() == original.locks.size() - 1);
            CHECK(result["roots"].toArray().first().toObject()["state"] == "protected");
            auto &locks = trial.anatomy.hair.locks;
            CHECK(locks.at(0) == original.locks[0] && locks.at(1) == original.locks[1]);
            CHECK(!trial.meshes.at(hidden).visible &&
                  trial.meshes.first().points == s.meshes.first().points);
            for (int i = 2; i < locks.size(); i++)
                CHECK(locks.at(i).anchored &&
                      locks.at(i).points.last() == original.locks[i].points.last());
            validate(trial);
            QTemporaryDir temp;
            auto path = temp.filePath("fit.dgen");
            save(trial, path, {});
            CHECK(load(path).anatomy.hair == trial.anatomy.hair);
            execute(trial, {{"command", "anatomy.set"}, {"values", J{{"height", 190}}}});
            CHECK(execute(trial, {{"command", "strands.diagnose"}})["issues"] == 0);
        }
        {
            QTemporaryDir refs;
            QImage sheet(101, 121, QImage::Format_RGB32);
            for (int y = 0; y < sheet.height(); ++y)
                for (int x = 0; x < sheet.width(); ++x)
                    sheet.setPixel(x, y, qRgb(x, y, 0));
            QString path = refs.filePath("hair.png");
            CHECK(sheet.save(path));
            Scene study = s;
            study.refs["face_front"].image = sheet;
            J loadSheet{{"command", "strands.references"}, {"path", path}, {"splitY", 45}};
            execute(study, loadSheet);
            CHECK(study.anatomy.hair == s.anatomy.hair &&
                  study.anatomy.evaluated == s.anatomy.evaluated);
            CHECK(study.refs.size() == 5 && study.refs["face_front"].image == sheet);
            QMap<QString, QImage> maps;
            auto comparison = compareHair(study, &maps);
            CHECK(comparison.size() == 4 && maps.size() == 4 &&
                  comparison["front"].toObject()["manual"] == false);
            auto &mask = study.refs["mask_hair_front"].image;
            mask = maps["front"];
            mask.fill(Qt::white);
            auto manual = execute(study, {{"command", "strands.compare"}})["front"].toObject();
            CHECK(manual["manual"] == true && manual["maskPixels"] == mask.width() * mask.height());
            CHECK(manual["iou"].toDouble() > 0 && manual["iou"].toDouble() < 100);
            auto saved = refs.filePath("mask.dgen");
            save(study, saved, {});
            CHECK(compareHair(load(saved))["front"].toObject() == manual);
            execute(study, loadSheet);
            CHECK(!study.refs.contains("mask_hair_front"));
            loadSheet["splitY"] = 0;
            rejects(study, loadSheet);
            J align{{"command", "strands.align"}, {"view", "top"}, {"scale", 107}, {"x", -4}, {"y", 3}};
            execute(study, align);
            align["scale"] = 0;
            rejects(study, align);
            auto project = refs.filePath("study.dgen");
            save(study, project, {});
            auto loaded = load(project);
            CHECK(qRound(loaded.refs["hair_top"].scale * 100) == 107 &&
                  qRound(loaded.refs["hair_top"].x * 100) == -4 && loaded.refs["hair_front"].scale == 1);
            int i = 0;
            for (QString k : {"front", "side", "back", "top"}) {
                execute(loaded, {{"command", "strands.frame"}, {"view", k}});
                CHECK(loaded.cam.ortho && loaded.cam.side == k);
                int x = i % 2 ? 50 : 0, y = i >= 2 ? 54 : 0;
                auto image = loaded.refs.value("hair_" + k).image;
                CHECK(image.convertToFormat(sheet.format()) ==
                      sheet.copy(x, y, x ? 51 : 50, y ? 67 : 54));
                ++i;
            }
        }
        auto prior = s.active().points;
        execute(s, {{"command", "identity.create"}});
        CHECK(firstLock(s) > 2 && prior == s.active().points);
        execute(s, {{"command", "strands.create"}, {"style", "long"}});
        validate(s);
        execute(s,
                {{"command", "strands.set"},
                 {"values", J{{"length", 112}, {"wave", 30}, {"volume", 111}, {"color", "#27a297"}}}});
        auto original = s.anatomy.hair;
        auto shape = s.active().points;
        auto knots = guidePoints(s.anatomy, 0);
        for (int i = 0; i < knots.size(); i++)
            CHECK(guidePosition(s.anatomy, 0, i, knots[i]).distanceToPoint(original.locks[0].points[i]) <
                  .001);
        execute(s, {{"command", "identity.expression"}, {"name", "closed"}});
        CHECK(selectedLock(s) == 0 && s.active().points == shape);
        CHECK(s.active().points.constData() == shape.constData());
        execute(s, {{"command", "anatomy.set"}, {"values", J{{"height", 202}, {"heads", 7}}}});
        CHECK(s.active().points != shape && s.anatomy.hair == original);
        execute(s, {{"command", "anatomy.reset"}});
        CHECK(s.active().points == shape);
        auto other = s.meshes.last().points;
        execute(s, {{"command", "strands.edit"},
                    {"index", 0},
                    {"values", J{{"width", 52}, {"twist", 60}, {"shade", 80}}}});
        CHECK(s.active().points != shape && s.meshes.last().points == other);
        rejects(s, {{"command", "strands.set"}, {"values", J{{"length", 500}}}});
        rejects(s, {{"command", "strands.set"}, {"values", J{{"color", "#abcd"}}}});
        rejects(s, {{"command", "strands.edit"}, {"index", 0}, {"values", J{{"unknown", true}}}});
        rejects(s, {{"command", "strands.add"},
                    {"points", A{arr({0, 0, 0}), arr({0, 0, 0}), arr({1, 0, 0})}}});
        rejects(s, {{"command", "strands.remove"}, {"index", -1}});
        execute(s, {{"command", "strands.add"},
                    {"points", A{arr({3, 222, 10}), arr({22, 231, 10}), arr({30, 211, 16})}}});
        int id = selectedLock(s);
        CHECK(id == original.locks.size());
        execute(s, {{"command", "strands.duplicate"}, {"index", id}});
        CHECK(selectedLock(s) == id + 1);
        execute(s, {{"command", "strands.remove"}, {"index", id + 1}});
        execute(s, {{"command", "strands.mirror"}, {"index", id}});
        CHECK(selectedLock(s) == id + 1 && s.anatomy.hair.locks.last().points[0].x() == -3);
        auto mirrored = guidePoints(s.anatomy, id + 1);
        auto source = guidePoints(s.anatomy, id);
        for (int i = 0; i < source.size(); i++)
            CHECK(std::abs(mirrored[i].x() + source[i].x()) < 1e-6);
        s.active().visible = false;
        execute(s, {{"command", "strands.remove"}, {"index", id}});
        CHECK(!s.active().visible);
        s.active().visible = true;
        QTemporaryDir temp;
        CHECK(temp.isValid());
        auto file = temp.filePath("hair.dgen");
        save(s, file, {});
        auto copy = load(file);
        CHECK(copy.anatomy.hair == s.anatomy.hair && copy.anatomy.evaluated == s.anatomy.evaluated);
        execute(copy, {{"command", "strands.set"}, {"values", J{}}});
        CHECK(copy.anatomy.evaluated == s.anatomy.evaluated);
        execute(copy, {{"command", "strands.clear"}});
        CHECK(copy.anatomy.hair.locks.empty() && currentMaster(copy) &&
              copy.meshes.size() == firstLock(s) - 1);
        s.active().points[0].setZ(.2);
        rejects(s, {{"command", "strands.clear"}});
        save(s, file, {});
        CHECK(load(file).anatomy.hair.locks.empty());
        Scene male;
        execute(male, {{"command", "strands.create"}, {"profile", "male"}, {"style", "short"}});
        validate(male);
        auto base = male.anatomy.hair;
        int first = base.locks.size();
        rejects(male, {{"command", "strands.layer"}, {"count", 33}});
        for (int i = 1; i <= 3; i++) {
            execute(male, {{"command", "strands.layer"}, {"count", 9}});
            CHECK(male.anatomy.hair.locks.last().layer == i &&
                  selectedLock(male) == first + 9 * (i - 1));
        }
        CHECK(male.anatomy.hair.locks.mid(0, first) == base.locks);
        {
            auto legacy = hairData(base);
            auto values = legacy["values"].toObject();
            for (auto key : {"crownVolume", "backVolume", "napeVolume", "sideVolume"})
                values.remove(key);
            legacy["values"] = values;
            auto list = legacy["guides"].toArray();
            auto g = list[0].toObject();
            for (auto key : {"thickness", "taper", "follow"})
                g.remove(key);
            list[0] = g;
            legacy["guides"] = list;
            CHECK(readHair(legacy) == base);
        }
        {
            Scene zones = male;
            const J reduced{
                {"crownVolume", 95}, {"backVolume", 75}, {"napeVolume", 85}, {"sideVolume", 96}};
            for (auto key : reduced.keys()) {
                rejects(zones, {{"command", "strands.set"}, {"values", J{{key, 74}}}});
                rejects(zones, {{"command", "strands.set"}, {"values", J{{key, 126}}}});
            }
            auto set = [&](J values) {
                execute(zones, {{"command", "strands.set"}, {"values", values}});
            };
            auto &a = zones.anatomy;
            // Synthetic points at the crown, rear, nape, temple and fringe.
            const QList<V> tips{
                {0, 262, 0}, {0, 128, -150}, {0, 28, -102}, {123, 128, 0}, {0, 118, 128}};
            for (auto p : tips) {
                execute(zones,
                        {{"command", "strands.add"}, {"points", A{arr(p * .8f), arr(p * .9f), arr(p)}}});
            }
            const Scene neutral = zones;
            const int start = a.hair.locks.size() - tips.size();
            for (int i = 0; i < 4; ++i) {
                QString key = QStringList{"crownVolume", "backVolume", "napeVolume", "sideVolume"}[i];
                auto tip = [&](int j) { return guidePoints(a, start + j).last(); };
                auto original = tip(i);
                set({{key, 75}});
                auto delta = tip(i) - original;
                CHECK(delta.length() > .001f &&
                      tip(4) == guidePoints(neutral.anatomy, start + 4).last());
                if (i == 1)
                    CHECK(tip(i).z() > original.z() && tip(i).z() <= -120 * headUnit(a));
                if (i == 2)
                    CHECK(tip(i).y() == original.y());
                set({{key, 125}});
                CHECK(V::dotProduct(delta, tip(i) - original) < 0);
                set({{key, 100}});
            }
            set(reduced);
            CHECK(a.hair.locks == neutral.anatomy.hair.locks);
            CHECK(zones.meshes[firstLock(zones) - 1].points ==
                  neutral.meshes[firstLock(zones) - 1].points);
            for (int i = 0; i < a.hair.locks.size(); ++i) {
                auto points = guidePoints(a, i);
                CHECK(points.first() == guidePoints(neutral.anatomy, i).first());
                for (int k = 0; k < points.size(); ++k)
                    CHECK(guidePosition(a, i, k, points[k]).distanceToPoint(a.hair.locks[i].points[k]) <
                          .001f);
            }
            save(zones, file, {});
            auto restored = load(file);
            CHECK(restored.anatomy.hair == a.hair && currentMaster(restored));
            set({{"crownVolume", 100}, {"backVolume", 100}, {"napeVolume", 100}, {"sideVolume", 100}});
            CHECK(a.evaluated == neutral.anatomy.evaluated);
        }
        auto previous = male;
        execute(male, {{"command", "strands.edit"},
                       {"index", 0},
                       {"values", J{{"thickness", 52}, {"taper", 22}, {"follow", 80}}}});
        CHECK(male.active().points != previous.meshes[firstLock(previous)].points);
        execute(male, {{"command", "strands.profile"}, {"index", 0}});
        CHECK(male.anatomy.hair.locks[1].thickness == 52 && male.anatomy.hair.locks[1].taper == 22 &&
              male.anatomy.hair.locks[1].follow == 80 &&
              male.anatomy.hair.locks[1].points == base.locks[1].points);
        rejects(male, {{"command", "strands.edit"}, {"index", 0}, {"values", J{{"thickness", 0}}}});
        rejects(male, {{"command", "strands.edit"}, {"index", 0}, {"values", J{{"follow", 101}}}});
        rejects(male, {{"command", "strands.edit"}, {"index", 0}, {"values", J{{"taper", -51}}}});
        male.meshes[firstLock(male) + 1].visible = false;
        J brush{{"command", "strands.comb"},
                {"index", 0},
                {"knot", 2},
                {"radius", 110},
                {"delta", arr({4, 2, -1})}};
        auto center = guidePoints(male.anatomy, 0)[2];
        CHECK(execute(male, brush)["changed"].toInt() > 1);
        CHECK(
            (guidePoints(male.anatomy, 0)[2] - center - headUnit(male.anatomy) * V(4, 2, -1)).length() <
            1.e-6f);
        for (int i = 0; i < first; i++)
            CHECK(male.anatomy.hair.locks[i].points.first() == base.locks[i].points.first());
        CHECK(male.anatomy.hair.locks[1].points == base.locks[1].points);
        CHECK(male.anatomy.hair.locks.mid(first) == previous.anatomy.hair.locks.mid(first));
        brush["delta"] = arr({2000, 0, 0});
        rejects(male, brush);
        brush["knot"] = 0;
        brush["delta"] = arr({2, 0, 0});
        rejects(male, brush);
        male.meshes[firstLock(male) + 1].visible = true;
        CHECK(male.anatomy.hair.locks[first].points.last() != base.locks.first().points.last());
        rejects(male, {{"command", "strands.layer"}});
        validate(male);
        save(male, file, {});
        CHECK(load(file).anatomy.hair == male.anatomy.hair);
        auto path = temp.filePath("hair.glb");
        exportModel(male, path);
        bool rig = false;
        auto imported = loadModel(path, rig);
        CHECK(!rig && imported.size() == male.meshes.size());
        std::cout
            << "OK closed locks, profiles, guide operations, expression, proportions, DGEN and GLB\n";
    } catch (std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
