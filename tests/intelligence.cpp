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
// An asymmetric footprint detects side swaps, inverted depth, and stretching.
static void overheadComparison() {
    Scene s;
    for (auto name : plateNames)
        s.refs[name].image = plate(name == "side");
    Mesh m;
    m.points = {{0, 0, 0},     {384, 0, 0},    {384, 0, 28},   {0, 0, 28},
                {64, 400, 28}, {112, 400, 28}, {112, 400, 76}, {64, 400, 76}};
    m.faces = {{0, 1, 2, 3}, {4, 5, 6, 7}};
    s.append(m);
    auto previous = compareViews(s, false, false);
    QImage top(432, 180, QImage::Format_RGB32);
    top.fill(Qt::white);
    {
        QPainter p(&top);
        p.fillRect(24, 40, 384, 28, Qt::black);
        p.fillRect(88, 68, 48, 48, Qt::black);
    }
    s.refs["top"].image = top;
    auto result = compareViews(s, false, false);
    auto score = result.report["views"].toObject()["top"].toObject();
    CHECK(score["iou"] == 100 && !score.contains("regions"));
    CHECK(result.images.size() == 4 && result.images["top"].width() > result.images["top"].height());
    for (auto key : plateNames)
        CHECK(result.images[key] == previous.images[key]);
    // Reflect the offset block horizontally while leaving the reference fixed.
    for (int i = 4; i < 8; i++)
        s.meshes[0].points[i].setX(384 - m.points[i].x());
    CHECK(compareViews(s, false, false).report["views"].toObject()["top"].toObject()["iou"].toDouble() <
          90);
    s.refs["top"].image = plate();
    auto invalid = compareViews(s, false, false);
    CHECK(invalid.images == previous.images && invalid.report.contains("topWarning"));
}
int main() {
    try {
        overheadComparison();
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
        J extra = paths;
        extra["top"] = dir.filePath("missing.png");
        reject(s, extra);
        QImage top(512, 200, QImage::Format_RGB32);
        top.fill(Qt::white);
        {
            QPainter painter(&top);
            painter.fillRect(12, 60, 488, 30, Qt::black);
        }
        CHECK(overheadMask(top).size() == QSize(488, 30));
        extra["top"] = dir.filePath("top.png");
        CHECK(top.save(extra["top"].toString()));
        CHECK(execute(s, extra)["views"] == 4 && s.refs.contains("top"));
        execute(s, paths);
        CHECK(!s.refs.contains("top"));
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
        CHECK(overlay.report["referenceIoU"] == 100);
        for (auto &key : plateNames) {
            auto score = overlay.report["views"].toObject()[key].toObject();
            CHECK(score["regions"].toObject().size() == 6);
            CHECK(score["regions"].toObject()["head"] == score["headIoU"]);
        }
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
