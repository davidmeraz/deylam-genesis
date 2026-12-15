#include "plates.h"
#include "identity.h"
#include "motion.h"
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Intelligence line %1").arg(__LINE__))
static void reject(Scene &s, J j) {
    auto old = s;
    bool failed = false;
    try {
        execute(s, j);
    } catch (std::runtime_error &) {
        failed = true;
    }
    CHECK(failed && old.anatomy.params == s.anatomy.params && old.meshes.size() == s.meshes.size());
    CHECK(old.refs.keys() == s.refs.keys() &&
          old.refs.value("front").image == s.refs.value("front").image);
    CHECK(motionData(old.motion) == motionData(s.motion));
}
static void regression() {
    double base = 0, error = 0;
    for (bool female : {true, false})
        for (int i = 1; i <= 40; i++) {
            J params;
            for (auto &c : controls) {
                double t = .5 + .35 * std::sin(i * .93 + params.size() * 5.9);
                params[c.key] = std::lerp(c.min, c.max, t);
            }
            auto estimate = estimateBody(female, projections(female, params));
            CHECK(estimate.size() == 7);
            for (auto &c : controls)
                if (estimate.contains(c.key)) {
                    auto value = estimate[c.key].toDouble();
                    CHECK(value >= c.min && value <= c.max);
                    double target = params[c.key].toDouble();
                    double neutral = QString(c.key) == "heads" ? 8 : QString(c.key) == "legs" ? 50 : 100;
                    base += std::abs(target - neutral) / (c.max - c.min);
                    error += std::abs(target - value) / (c.max - c.min);
                }
        }
    std::cout << "Synthetic normalized absolute error " << error / 560 << " vs neutral " << base / 560
              << std::endl;
    CHECK(error < base * .7);
}
int main() {
    try {
        regression();
        Scene s;
        reject(s, {{"command", "intelligence.fit"}});
        QTemporaryDir dir;
        J paths{{"command", "intelligence.load"}};
        for (auto &name : plateNames) {
            auto file = dir.filePath(name + ".png");
            auto image = plate(name == "side", name == "back");
            CHECK(image.save(file));
            paths[name] = file;
            auto p = silhouette(image);
            CHECK(std::abs(p.center - .5) < .02 && p.bounds.height() == 400);
        }
        auto missing = paths;
        missing["back"] = dir.filePath("missing.png");
        reject(s, missing);
        execute(s, paths);
        reject(s, {{"command", "intelligence.compare"}});
        auto blank = s;
        blank.refs["front"].image.fill(Qt::white);
        reject(blank, {{"command", "intelligence.fit"}});
        {
            QPainter painter(&blank.refs["front"].image);
            painter.fillRect(QRect(70, 20, 70, 400), Qt::black);
        }
        reject(blank, {{"command", "intelligence.fit"}});
        auto report = execute(s, {{"command", "intelligence.analyze"}});
        CHECK(s.meshes.empty() && report["views"].toObject().size() == 3);
        auto wide = s;
        wide.refs["side"].image = plate(true, false, 58);
        auto changed = execute(wide, {{"command", "intelligence.analyze"}});
        CHECK(changed["values"].toObject()["depth"].toDouble() >
              report["values"].toObject()["depth"].toDouble());
        reject(s, {{"command", "intelligence.fit"}, {"strength", 120}});
        reject(s, {{"command", "intelligence.fit"}, {"height", 15}});
        reject(s, {{"command", "intelligence.fit"}, {"profile", "unknown"}});
        execute(
            s,
            {{"command", "intelligence.fit"}, {"profile", "female"}, {"height", 162}, {"pose", true}});
        CHECK(currentMaster(s) && s.quad && s.anatomy.params["height"] == 162 &&
              s.motion.keys.size() == 2);
        CHECK(std::abs(s.refs["front"].height - 1.782) < .001);
        reject(s, {{"command", "intelligence.fit"}, {"pose", true}});
        reject(s, {{"command", "intelligence.fit"}, {"profile", "male"}});
        execute(s, {{"command", "identity.create"}});
        execute(s, {{"command", "atelier.create"}, {"style", "academy"}});
        execute(s, {{"command", "celestial.apply"}});
        auto overlay = compareViews(s, false, true);
        CHECK(overlay.images.size() == 3 && overlay.report["posed"].toBool());
        auto flat = compareViews(s, false, false);
        CHECK(flat.images["front"] != overlay.images["front"]);
        auto clothed = compareViews(s, true, true);
        CHECK(clothed.images["front"] != overlay.images["front"]);
        for (const auto &name : plateNames) {
            auto score = overlay.report["views"].toObject()[name].toObject()["iou"].toDouble();
            CHECK(score > 0 && score <= 100 && overlay.images[name].height() == 512);
        }
        CHECK(overlay.report == execute(s, {{"command", "intelligence.compare"}}));
        reject(s, {{"command", "intelligence.compare"}, {"motion", 42}});
        auto before = s;
        execute(s, {{"command", "intelligence.fit"}, {"strength", 0}});
        CHECK(before.anatomy.params == s.anatomy.params &&
              before.anatomy.identity == s.anatomy.identity);
        execute(s, {{"command", "intelligence.fit"}, {"strength", 65}, {"height", 171}});
        CHECK(currentMaster(s) && s.celestial == before.celestial &&
              s.anatomy.outfit == before.anatomy.outfit);
        CHECK(motionData(s.motion) == motionData(before.motion));
        History history;
        history.record(before, s, "IA");
        history.step(s, -1);
        CHECK(s.anatomy.params == before.anatomy.params);
        history.step(s, 1);
        auto file = dir.filePath("fit.dgen");
        save(s, file, {});
        auto restored = load(file);
        CHECK(restored.refs.size() == 3 && restored.anatomy.params == s.anatomy.params);
        CHECK(execute(restored, {{"command", "intelligence.analyze"}})["values"] ==
              execute(s, {{"command", "intelligence.analyze"}})["values"]);
        return 0;
    } catch (std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
