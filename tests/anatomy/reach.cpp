#include "anatomy/reach.h"
#include "anatomy/anatomy.h"
#include "animation/motion.h"
#include "../support/plates.h"
#include "anatomy/polish.h"
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Reach line %1").arg(__LINE__))
static bool fails(Scene &s, const J &j) {
    try {
        execute(s, j);
    } catch (const std::exception &) {
        return true;
    }
    return false;
}
static Mesh posed(const Scene &s, int arms) {
    const auto rig = skeleton(s);
    const auto pose = armTestPose(rig, arms);
    const auto weights = bindSkin(rig, s.meshes.first());
    Mesh m = s.meshes.first();
    for (int i = 0; i < m.points.size(); ++i)
        m.points[i] = SkinPoint{m.points[i], weights[i]}.position(pose);
    return m;
}
static double score(const Comparison &c, const QString &view, const QString &key) {
    return c.report["views"].toObject()[view].toObject()[key].toDouble(-1);
}
static double part(const Comparison &c, const QString &view, const QString &key) {
    return c.report["views"].toObject()[view].toObject()["zoneErrorsMm"].toObject()[key].toDouble(-1);
}
int main() {
    try {
        Scene s;
        execute(s, {{"command", "anatomy.create"}, {"profile", "male"}});
        // Without drawings the spaces still open, with level arms.
        const int level = armTests.indexOf("horizontal");
        CHECK(drawnArms(s) == level);
        for (const auto &r : reachDrawings(bodyStudy(s), {}))
            CHECK(r.image.isNull());

        QTemporaryDir dir;
        const auto body = posed(s, level);
        const QMap<QString, QImage> views{{"01_Frente", drawing(body, 0)},
                                          {"02_Espalda", drawing(body, 180)},
                                          {"03_Perfil_izquierdo", drawing(body, 90)},
                                          {"04_Perfil_derecho", drawing(body, 270)},
                                          {"05_Superior", plan(body, false)},
                                          {"06_Inferior", plan(body, true)}};
        for (auto it = views.begin(); it != views.end(); ++it)
            CHECK(it.value().save(dir.filePath(it.key() + ".png")));
        execute(s, {{"command", "intelligence.load"}, {"body", true}, {"folder", dir.path()}});
        CHECK(drawnArms(s) == level);
        const auto study = bodyStudy(s);
        const auto rig = skeleton(study);
        const auto pose = armTestPose(rig, level);

        // Every camera keeps the joints of its limb inside the drawn rectangle.
        for (const Reach reach : {Reach{false, true}, Reach{false, false}, Reach{true, true}}) {
            const auto frames = reachFrames(rig, reach, pose);
            const auto joints = reach.legs   ? QList<int>{ThighL, KneeL, FootL, ThighR, KneeR, FootR}
                                : reach.left ? QList<int>{ArmL, ElbowL, HandL}
                                             : QList<int>{ArmR, ElbowR, HandR};
            for (const auto &f : frames) {
                CHECK(f.span > .3f && f.span < 1.5f);
                for (int j : joints) {
                    const V local =
                        f.orientation.conjugated().rotatedVector(pose.skin[j].map(rig[j]) - f.center);
                    CHECK(std::abs(local.x()) < f.size.width() / 2 &&
                          std::abs(local.y()) < f.size.height() / 2);
                }
            }
            // The drawings come from this very body, so the parts agree within two pixels.
            const auto same = compareReach(study, reach);
            CHECK(same.report["pose"] == "horizontal" && same.images.size() == 4);
            for (const auto &view : reach.views().first(4)) {
                CHECK(score(same, view, "iou") > 93 && score(same, view, "meanErrorMm") < 6);
                CHECK(same.images[view].size() == QSize(reach.legs ? 640 : 960, reach.legs ? 960 : 640));
                for (const auto &key : reach.parts())
                    CHECK(part(same, view, key) >= 0 && part(same, view, key) < 10);
            }
        }
        // A slimmer calf only changes its own part of the leg.
        {
            const auto base = study.meshes.first();
            auto slim = base;
            const auto mask = bodyMask(base, 0, "calves");
            for (int i = 0; i < mask.size(); ++i) {
                const float axis = base.points[i].x() > 0 ? rig[KneeL].x() : rig[KneeR].x();
                slim.points[i].setX(std::lerp(base.points[i].x(), axis, .4f * mask[i]));
            }
            slim.update();
            Scene sculpted = s;
            applyBodyStroke(sculpted, base, slim);
            const auto thin = bodyStudy(sculpted);
            const auto before = compareReach(study, {true}), after = compareReach(thin, {true});
            CHECK(part(after, "front", "calf") > part(before, "front", "calf") + 6);
            CHECK(std::abs(part(after, "front", "thigh") - part(before, "front", "thigh")) < 2);
        }
        // The crop is the very drawing of the zone, at any size.
        const Reach left{false, true};
        const auto frames = reachFrames(rig, left, pose);
        const auto drawn = reachDrawings(study, left);
        const auto crop = reachCrop(drawn[0], frames[0], 960);
        CHECK(crop.size() == QSize(960, 640) && qGray(crop.pixel(480, 4)) > 200 &&
              qGray(crop.pixel(480, 320)) < 60);

        const auto guide = dir.filePath("guia.png");
        execute(s, {{"command", "arms.guide"}, {"view", "front"}, {"path", guide}, {"width", 960}});
        CHECK(QImage(guide).convertToFormat(QImage::Format_RGB32) == crop);
        CHECK(fails(s, {{"command", "arms.guide"}, {"view", "front"}, {"path", dir.filePath("guia.txt")}}));

        // The crop itself is already in place. Its first columns are filled from top to bottom
        // by the trunk, which must not be taken for the border of a sheet.
        for (const QString name : {"arms", "legs"})
            for (const auto &view : (name == "arms" ? armViews : torsoViews).first(4)) {
                Scene copy = s;
                const auto own = dir.filePath("propia.png");
                execute(copy, {{"command", name + ".guide"}, {"view", view}, {"path", own}});
                const auto fit = execute(copy, {{"command", name + ".detail"}, {"view", view}, {"path", own}});
                const auto shift = fit["shiftMm"].toArray();
                if (fit["match"].toDouble() < 98.5 || std::abs(fit["scale"].toDouble() - 1) > .004 ||
                    std::abs(shift[0].toInt()) > 2 || std::abs(shift[1].toInt()) > 2) {
                    std::cerr << name.toStdString() << ' ' << view.toStdString() << ' ' << fit["match"].toDouble()
                              << " % " << fit["scale"].toDouble() << ' ' << shift[0].toInt() << '\n';
                    CHECK(false);
                }
            }

        // A detail lands on its body drawing even with other margins and another size.
        QImage detail(1500, 1100, QImage::Format_RGB32);
        detail.fill(Qt::white);
        {
            QPainter p(&detail);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(QRectF(150, 260, 1200, 800), crop);
        }
        const auto file = dir.filePath("detalle.png");
        CHECK(detail.save(file));
        const J load{{"command", "arms.detail"}, {"view", "front"}, {"path", file}};
        const auto placed = execute(s, load);

        // The drawing takes 800 of the 1100 rows.
        CHECK(placed["match"].toDouble() > 96 && std::abs(placed["scale"].toDouble() - 1.375) < .015);
        CHECK(s.refs.contains("arms_front") && s.refs["arms_front"].image.size() == detail.size());
        const auto detailed = bodyStudy(s);
        for (bool side : {true, false}) {
            const auto c = compareReach(detailed, {false, side});
            CHECK(score(c, "front", "iou") > 90);
            CHECK(c.report["views"].toObject()["front"].toObject()["source"] == "detail");
            CHECK(c.report["views"].toObject()["back"].toObject()["source"] == "body");
        }
        // The right arm uses the same picture seen in a mirror.
        CHECK(reachDrawings(detailed, {false, false})[0].anchor.x() < 0);
        CHECK(reachDrawings(detailed, left, false)[0].image.size() == drawn[0].image.size());
        // A thicker arm has other proportions, and the scene keeps the previous one.
        {
            QImage thick(1200, 800, QImage::Format_RGB32);
            thick.fill(Qt::white);
            QPainter p(&thick);
            p.drawImage(QRectF(0, -200, 1200, 1200), crop);
            p.end();
            CHECK(thick.save(dir.filePath("grueso.png")));
            auto wrong = load;
            wrong["path"] = dir.filePath("grueso.png");
            const auto old = s.refs["arms_front"].image;
            CHECK(fails(s, wrong) && s.refs["arms_front"].image == old);
        }
        for (const J &bad : {J{{"command", "arms.detail"}, {"view", "side"}, {"path", file}},
                             J{{"command", "legs.detail"}, {"view", "oblique"}, {"path", file}},
                             J{{"command", "arms.detail"}, {"view", "front"}},
                             J{{"command", "arms.unknown"}}})
            CHECK(fails(s, bad));
        // Saved with the project, and removed on request.
        const auto project = dir.filePath("reach.dgen");
        save(s, project, {});
        const auto read = deylam::load(project);
        CHECK(read.refs["arms_front"].image.size() == detail.size() &&
              (read.refs["arms_front"].anchor - s.refs["arms_front"].anchor).length() < 1e-5f);
        CHECK(execute(s, {{"command", "arms.detail"}, {"view", "front"}, {"remove", true}})["removed"] ==
              true);
        CHECK(!s.refs.contains("arms_front") && s.refs.contains("body_front"));

        // Bent joints. The hand comes forward and the heel goes up behind the thigh.
        for (const auto &[test, low, high] : {std::tuple{"elbowBend", 80., 100.}, {"elbowFold", 125., 145.}}) {
            const auto bent = armTestPose(rig, armTests.indexOf(test));
            for (int arm : {ArmL, ArmR}) {
                const V elbow = bent.skin[arm + 1].map(rig[arm + 1]);
                const V upper = (elbow - bent.skin[arm].map(rig[arm])).normalized();
                const V fore = (bent.skin[arm + 2].map(rig[arm + 2]) - elbow).normalized();
                const double angle = qRadiansToDegrees(std::acos(V::dotProduct(upper, fore)));
                CHECK(angle > low && angle < high && fore.z() > .5f && std::abs(upper.y()) < .1f);
            }
        }
        const auto fold = legTestPose(rig, legTests.indexOf("kneeFold"));
        for (int thigh : {ThighL, ThighR}) {
            const V knee = fold.skin[thigh + 1].map(rig[thigh + 1]);
            const V heel = fold.skin[thigh + 2].map(rig[thigh + 2]);
            CHECK(heel.y() > knee.y() && heel.z() < knee.z() - .1f);
        }
        std::cout << "reach ok\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
