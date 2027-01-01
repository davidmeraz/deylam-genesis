#include "references/atlas.h"
#include "animation/motion.h"
#include <QDir>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QPainter>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Atlas line %1").arg(__LINE__))
int main(int argc, char **argv) {
    try {
        QTemporaryDir temp;
        CHECK(temp.isValid());
        QDir root(argc > 1 ? QString::fromLocal8Bit(argv[1]) : temp.path());
        Scene s;
        J import{{"command", "atlas.import"}, {"path", root.path()}};
        if (argc == 1) {
            QImage img(300, 300, QImage::Format_RGB32);
            img.fill(Qt::black);
            for (auto folder : atlasFolders) {
                CHECK(root.mkdir(folder));
                CHECK(img.save(root.filePath(folder + "/Lamina.png")));
            }
            try {
                execute(s, import);
                CHECK(false);
            } catch (const std::runtime_error &e) {
                CHECK(QString(e.what()).contains("Vista-01"));
            }
            CHECK(s.refs.empty());
            for (int n = 1; n <= 4; n++) {
                img.fill(Qt::black);
                QPainter p(&img);
                auto rect = [&](int x, int y, int w, int h) { p.fillRect(x, y, w, h, Qt::white); };
                if (n == 4) {
                    rect(30, 143, 240, 14);
                    rect(123, 132, 54, 36);
                } else {
                    rect(135, 20, 30, 33);
                    rect(141, 52, 18, 15);
                    rect(124, 63, 52, 85);
                    rect(128, 145, 18, 135);
                    rect(154, 145, 18, 135);
                    if (n != 2)
                        rect(30, 63, 240, 12);
                    else
                        rect(140, 130, 20, 150);
                }
                p.end();
                CHECK(img.save(root.filePath(atlasFolders.first() + QString("/Vista-0%1.png").arg(n))));
            }
        }
        CHECK(execute(s, import)["zones"] == 31);
        CHECK(s.refs.size() == 35);
        for (int n = 1; n <= 31; n++)
            CHECK(!s.refs.value(atlasKey(n)).image.isNull());
        CHECK(!s.atlas.contains("guides"));

        // Folders with eight named views and no Lamina.png or Vista-0N.png.
        if (argc == 1) {
            QTemporaryDir extra;
            CHECK(extra.isValid());
            const QDir named(extra.path());
            const QStringList files{"01_Frente",         "03_Perfil_izquierdo",
                                    "02_Espalda",        "05_Superior",
                                    "04_Perfil_derecho", "06_Inferior",
                                    "07_Tres_cuartos_frontal", "08_Tres_cuartos_posterior"};
            auto shade = [](int i) { return QColor(20 + 25 * i, 60, 90); };
            for (auto folder : atlasFolders) {
                CHECK(named.mkdir(folder));
                for (int i = 0; i < files.size(); ++i) {
                    const auto target = named.filePath(folder + "/" + files[i] + ".png");
                    if (folder == atlasFolders.first() && i < 4) {
                        CHECK(QFile::copy(
                            root.filePath(folder + QString("/Vista-0%1.png").arg(i + 1)), target));
                        continue;
                    }
                    QImage view(300, 300, QImage::Format_RGB32);
                    view.fill(shade(i));
                    CHECK(view.save(target));
                }
            }
            Scene views;
            J load{{"command", "atlas.import"}, {"path", named.path()}};
            auto result = execute(views, load);
            CHECK(result["zones"] == 31 && result["guides"] == 31 && views.refs.size() == 35);
            for (QString side : {"front", "side", "back", "top"})
                CHECK(views.refs["body_" + side].image == s.refs["body_" + side].image);
            const auto sheet = views.refs[atlasKey(25)].image;
            CHECK(sheet.size() == QSize(1600, 800));
            for (int i = 0; i < files.size(); ++i)
                CHECK(sheet.pixelColor(200 + 400 * (i % 4), 200 + 400 * (i / 4)) == shade(i));

            execute(views, {{"command", "atlas.calibrate"}, {"height", 174}});
            CHECK(views.atlas["guides"].toArray().size() == 31);
            QString reason;
            try {
                execute(views, {{"command", "atlas.fitRegion"}, {"zone", 25}});
            } catch (const std::runtime_error &e) {
                reason = e.what();
            }
            CHECK(reason.contains("guía visual"));

            CHECK(QFile::remove(named.filePath(atlasFolders[24] + "/06_Inferior.png")));
            const auto kept = views.atlas;
            reason.clear();
            try {
                execute(views, load);
            } catch (const std::runtime_error &e) {
                reason = e.what();
            }
            CHECK(reason.contains("06_Inferior") && views.atlas == kept);
        }

        auto metrics = execute(s, {{"command", "atlas.calibrate"}, {"height", 174}});
        CHECK(metrics["sectionsCm"].toArray().size() == 5);
        CHECK(s.refs["body_front"].height > 1.74f && s.refs["body_top"].height > 0);
        CHECK(metrics["spanCm"].toDouble() > 100);
        if (argc > 1)
            std::cout << QJsonDocument(metrics).toJson(QJsonDocument::Compact).toStdString() << "\n";

        auto marks = execute(s, {{"command", "atlas.landmarks"}});
        CHECK(marks["levels"].toObject().size() == 8);
        auto old = s.atlas;
        try {
            execute(s, {{"command", "atlas.landmarks"}, {"levels", J{{"knee", .1}}}});
        } catch (const std::runtime_error &) {
        }
        CHECK(s.atlas == old);
        CHECK(execute(s, {{"command", "atlas.landmarks"}, {"levels", J{{"knee", .67}}}})["levels"]
                  .toObject()["knee"] == .67);

        auto joints = execute(s, {{"command", "atlas.skeleton"}})["joints"].toObject();
        CHECK(joints.size() == 19 && s.meshes.empty());
        CHECK(vec(joints["Shin.L"]).x() == -vec(joints["Shin.R"]).x());
        CHECK(std::abs(vec(joints["Shin.L"]).y() - 1.74 * .33) < .001);

        auto volumes = execute(s, {{"command", "atlas.volumes"}})["volumes"].toObject();
        CHECK(volumes.size() == 10);
        CHECK(volumes["Shin.L"].toObject()["width"].toDouble() < .2);
        CHECK(volumes["Hand.R"].toObject()["depth"].toDouble() > 0);

        s.refs["front"] = s.refs["body_front"];
        auto match = execute(s, {{"command", "atlas.build"}, {"fit", true}});
        CHECK(motionReady(s) && s.motion.clip == "rest" && s.meshes.size() == 1);
        CHECK(s.refs["front"].opacity == 0 && s.refs["body_front"].opacity > 0);
        CHECK(match["views"].toObject().size() == 4);
        if (argc > 1)
            std::cout << QJsonDocument(match).toJson(QJsonDocument::Compact).toStdString() << "\n";
        bool blocked = false;
        try {
            execute(s, {{"command", "atlas.build"}});
        } catch (const std::runtime_error &) {
            blocked = true;
        }
        CHECK(blocked);

        auto faces = s.active().faces;
        auto original = s.active().points;
        auto loops = execute(s, {{"command", "atlas.topology"}});
        CHECK(loops["moved"].toObject().size() == 2 && faces == s.active().faces);
        CHECK(original != s.active().points && motionReady(s));
        bool locked = false;
        try {
            execute(s, {{"command", "atlas.topology"}});
        } catch (const std::runtime_error &) {
            locked = true;
        }
        CHECK(locked);

        // Only the two upper cells should drive this fit. Exercise the
        // embedded sheet independently of the user's original folder.
        {
            Scene local = s;
            local.motion.frames = 2;
            auto initial = local.active().points;
            auto keys = motionData(local.motion);
            J fit{{"command", "atlas.fitRegion"}, {"zone", 25}, {"strength", 20}, {"preview", true}};
            auto reject = [&](J request) {
                bool failed = false;
                try {
                    execute(local, request);
                } catch (const std::runtime_error &) {
                    failed = true;
                }
                CHECK(failed && local.active().points == initial);
            };
            QImage sheet(800, 400, QImage::Format_RGB32);
            sheet.fill(Qt::black);
            local.refs[atlasKey(25)].image = sheet;
            reject(fit);
            QPainter painter(&sheet);
            for (int y = 5; y < 195; ++y) {
                int r = 28 + std::abs(y - 90) / 6;
                painter.fillRect(100 - r, y, r * 2, 1, Qt::white);
                painter.fillRect(300 - r, y, r * 2, 1, Qt::white);
            }
            painter.end();
            local.refs[atlasKey(25)].image = sheet;
            for (J invalid : {J{{"zone", 1}}, J{{"strength", 0}}, J{{"preview", "true"}}}) {
                auto bad = fit;
                bad[invalid.keys().first()] = invalid.begin().value();
                reject(bad);
            }
            auto trial = execute(local, fit);
            CHECK(!trial["applied"].toBool() && local.active().points == initial);
            CHECK(trial["profilesMm"].toArray().size() == 2 && trial["improved"].toBool());
            CHECK(trial["afterMm"].toDouble() < trial["beforeMm"].toDouble());
            CHECK(trial["maxMoveMm"].toDouble() < .801);
            fit["preview"] = false;
            auto result = execute(local, fit);
            CHECK(result["profilesMm"] == trial["profilesMm"] && result["applied"].toBool());
            CHECK(local.active().points != initial && local.active().faces == faces);
            CHECK(motionData(local.motion) == keys && local.atlas == s.atlas);
            for (int v = 0; v < initial.size(); ++v)
                if (initial[v].y() > .85f || initial[v].y() < .15f)
                    CHECK(initial[v].distanceToPoint(local.active().points[v]) < 1.e-6f);
        }

        auto keys = s.motion.keys;
        auto weights = execute(s, {{"command", "atlas.weights"}});
        CHECK(weights["blended"].toInt() > 0 && weights["vertices"].toInt() == s.active().points.size());
        CHECK(s.motion.keys == keys && s.motion.preserveVolume && s.motion.rig.twist);
        CHECK(weights["trials"].toArray().size() == 4);
        for (auto trial : weights["trials"].toArray())
            CHECK(weights["maxDeltaPct"].toDouble() <= trial.toObject()["maxDeltaPct"].toDouble());

        execute(s, {{"command", "motion.create"}, {"clip", "run"}, {"stable", true}});
        auto before = s.motion.correctives;
        auto runKeys = s.motion.keys;
        auto proposed = execute(s, {{"command", "atlas.correct"}, {"preview", true}});
        CHECK(before == s.motion.correctives && !proposed["applied"].toBool());
        auto fixed = execute(s, {{"command", "atlas.correct"}});
        CHECK(fixed["after"] == proposed["after"] && s.motion.keys == runKeys);
        CHECK(fixed["after"].toObject()["peakCollapsed"].toInt() <=
              fixed["before"].toObject()["peakCollapsed"].toInt());
        CHECK(fixed["after"].toObject()["affected"].toInteger() <=
              fixed["before"].toObject()["affected"].toInteger());

        CHECK(validateAtlas(s, true, [](int, int) { return false; }).isEmpty());
        auto savedMotion = motionData(s.motion);
        auto review = execute(s, {{"command", "atlas.validate"}, {"suite", true}});
        CHECK(savedMotion == motionData(s.motion));
        CHECK(review["clips"].toArray().size() == 3);
        int frames = 0;
        for (auto value : review["clips"].toArray()) {
            auto clip = value.toObject();
            CHECK(clip["full"].toBool() &&
                  clip["frameCount"].toInt() == clip["frames"].toArray().size());
            CHECK(clip["sampleCount"].toInt() >= clip["frameCount"].toInt());
            frames += clip["frameCount"].toInt();
        }
        CHECK(frames == review["frameCount"].toInt());
        auto path = temp.filePath("atlas.dgen");
        save(s, path, {});
        auto restored = load(path);
        CHECK(restored.refs.size() == s.refs.size());
        CHECK(restored.atlas == s.atlas);
        std::cout << "OK atlas\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
