#include "../support/plates.h"
#include "appearance/identity.h"
#include "animation/motion.h"
#include <QFile>
#include <QTemporaryDir>
#include <cmath>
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
static double iou(const J &report, const QString &view) {
    return report["views"].toObject()[view].toObject()["iou"].toDouble(-1);
}
// Eight drawings of the body with level arms, compared with the lowered rest pose.
static void turnaround() {
    Scene s;
    execute(s, {{"command", "anatomy.create"}, {"profile", "male"}});
    const auto rig = skeleton(s);
    const auto pose = armTestPose(rig, armTests.indexOf("horizontal"));
    const auto weights = bindSkin(rig, s.meshes.first());
    Mesh body = s.meshes.first();
    for (int i = 0; i < body.points.size(); ++i)
        body.points[i] = SkinPoint{body.points[i], weights[i]}.position(pose);
    QTemporaryDir dir;
    const QMap<QString, QImage> views{{"01_Frente", drawing(body, 0)},
                                      {"02_Espalda", drawing(body, 180)},
                                      {"03_Perfil_izquierdo", drawing(body, 90)},
                                      {"04_Perfil_derecho", drawing(body, 270)},
                                      {"05_Superior", plan(body, false)},
                                      {"06_Inferior", plan(body, true)},
                                      {"07_Tres_cuartos_frontal", drawing(body, 35)},
                                      {"08_Tres_cuartos_posterior", drawing(body, 145)}};
    for (auto it = views.begin(); it != views.end(); ++it)
        CHECK(it.value().save(dir.filePath(it.key() + ".png")));
    const J load{{"command", "intelligence.load"}, {"body", true}, {"folder", dir.path()}};
    s.atlas = {{"levels", J{{"knee", .7}}}, {"guides", A{1}}};
    CHECK(execute(s, load)["views"] == 8);
    for (QString key : {"front", "side", "back", "top", "sideRight", "bottom", "quarterFront", "quarterBack"})
        CHECK(!s.refs.value("body_" + key).image.isNull());
    // The drawings stand on the floor at the height of the body, and the
    // calibration of the previous drawings is no longer valid.
    const auto front = s.refs["body_front"];
    CHECK(std::abs(front.height - 1.8 * front.image.height() / 512) < .01 && front.anchor.y() > .8f);
    CHECK(!s.atlas.contains("levels") && s.atlas.contains("guides"));

    const J compare{{"command", "intelligence.compare"}, {"body", true}};
    auto options = compare;
    options["motion"] = false;
    const auto rest = execute(s, options);
    options["tpose"] = true;
    const auto level = execute(s, options);
    CHECK(iou(rest, "front") < 80 && iou(level, "front") > 98 && iou(level, "back") > 98);
    CHECK(level["tpose"] == true && !rest.contains("tpose") && s.motion.clip.isEmpty());
    // The report tells that the drawings raise the arms, in any pose of the model.
    CHECK(rest["referenceTpose"] == true && level["referenceTpose"] == true);
    // One pixel of a drawing of 512 pixels covers 3.5 mm of a body of 180 cm.
    CHECK(level["views"].toObject()["front"].toObject()["pixelMm"] == 3.5);
    for (QString key : {"side", "sideRight", "top", "bottom", "quarterFront", "quarterBack"})
        CHECK(iou(level, key) > 96);
    const auto quarter = level["views"].toObject()["quarterFront"].toObject();
    CHECK(std::abs(quarter["yaw"].toDouble() - 35) < 2 && quarter["regions"].toObject().size() == 6);
    CHECK(std::abs(level["views"].toObject()["quarterBack"].toObject()["yaw"].toDouble() - 145) < 2);
    CHECK(level["referenceIoU"].toDouble() > 98 && level["profileIoU"].toDouble() > 98);

    // The close-up repeats the registration of the score at any size, and the
    // error is a distance between contours in millimetres.
    const auto measured = compareSelection(s, options);
    for (const auto &key : bodyViews) {
        const auto detail = closeup(measured, key);
        CHECK(detail.model.size() == detail.drawing.size() &&
              std::max(detail.model.width(), detail.model.height()) >= 1200);
        qint64 both = 0, all = 0;
        for (int y = 0; y < detail.model.height(); ++y)
            for (int x = 0; x < detail.model.width(); ++x) {
                const bool a = qAlpha(detail.model.pixel(x, y)), b = qAlpha(detail.drawing.pixel(x, y));
                both += a && b;
                all += a || b;
            }
        CHECK(std::abs(100. * both / all - iou(level, key)) < 2.5);
        CHECK(level["views"].toObject()[key].toObject()["meanErrorMm"].toDouble() < 4);
    }
    CHECK(rest["views"].toObject()["front"].toObject()["zoneErrorsMm"].toObject()["arms"].toDouble() > 20);
    bool failed = false;
    try {
        closeup(measured, "unknown");
    } catch (const std::runtime_error &) {
        failed = true;
    }
    CHECK(failed);

    // Both pictures of a close-up. The difference keeps the colours of the map
    // and the blend runs from the drawing to the model under their outlines.
    options["tpose"] = false;
    const auto detail = closeup(compareSelection(s, options), "front");
    const auto difference = differencePicture(detail);
    const auto drawn = blendPicture(detail, 0), modelled = blendPicture(detail, 1);
    CHECK(difference.size() == detail.model.size() && drawn.size() == modelled.size());
    const QRgb onlyModel = qRgb(44, 213, 193), onlyDrawing = qRgb(255, 119, 104), empty = qRgb(20, 25, 41),
               shared = qRgb(240, 240, 248);
    int outlines = 0, faded = 0, wrong = 0;
    for (int y = 0; y < difference.height(); ++y)
        for (int x = 0; x < difference.width(); ++x) {
            const QRgb a = detail.model.pixel(x, y), b = detail.drawing.pixel(x, y);
            const QRgb map = difference.pixel(x, y), first = drawn.pixel(x, y), last = modelled.pixel(x, y);
            wrong += map != (qAlpha(a) && qAlpha(b) ? b : qAlpha(a) ? onlyModel : qAlpha(b) ? onlyDrawing : empty);
            if (first == onlyModel || first == onlyDrawing || first == shared) {
                ++outlines;
                wrong += last != first;
            } else {
                faded += qAlpha(a) && !qAlpha(b) && first == empty;
                wrong += first != (qAlpha(b) ? b : empty) || last != (qAlpha(a) ? a : empty);
            }
        }
    CHECK(!wrong && outlines > 2000 && faded > 2000);
    options["tpose"] = true;

    // A mirrored profile is a different drawing.
    auto swapped = s;
    std::swap(swapped.refs["body_side"].image, swapped.refs["body_sideRight"].image);
    CHECK(iou(execute(swapped, options), "sideRight") < 90);
    // An unusable extra drawing never hides the required views.
    auto damaged = s;
    damaged.refs["body_bottom"].image.fill(Qt::white);
    const auto partial = execute(damaged, options);
    CHECK(iou(partial, "front") == iou(level, "front") && iou(partial, "bottom") == -1);
    CHECK(partial["views"].toObject()["bottom"].toObject().contains("warning"));

    const auto file = dir.filePath("views.dgen");
    save(s, file, {});
    auto reopened = deylam::load(file);
    CHECK(execute(reopened, options) == level);
    // Reloading three views retires the extra drawings of the previous set.
    auto trio = s;
    execute(trio, {{"command", "intelligence.load"},
                   {"body", true},
                   {"front", dir.filePath("01_Frente.png")},
                   {"side", dir.filePath("03_Perfil_izquierdo.png")},
                   {"back", dir.filePath("02_Espalda.png")}});
    CHECK(trio.refs.size() == 3 && execute(trio, options)["views"].toObject().size() == 3);

    options["tpose"] = 1;
    reject(s, options);
    CHECK(QFile::remove(dir.filePath("02_Espalda.png")));
    reject(s, load);
    reject(s, {{"command", "intelligence.load"}, {"folder", dir.filePath("missing")}});
    Scene block;
    block.append(body);
    block.meshes.first().name = "Block";
    block.refs = s.refs;
    for (auto name : plateNames)
        block.refs[name] = s.refs["body_" + name];
    reject(block, {{"command", "intelligence.compare"}, {"tpose", true}});
}
int main() {
    try {
        overheadComparison();
        turnaround();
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
        CHECK(overlay.report["referenceIoU"] == 100 && !overlay.report.contains("referenceTpose"));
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
