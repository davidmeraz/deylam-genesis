#include "session.h"
#include "../support/plates.h"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QProcess>
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("MCP line %1").arg(__LINE__))
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    try {
        CHECK(argc == 2);
        {
            QTemporaryDir home;
            const auto documents = qgetenv("XDG_CONFIG_HOME"), previous = qgetenv("GENESIS_PROJECTS");
            const bool hadConfig = qEnvironmentVariableIsSet("XDG_CONFIG_HOME"),
                       hadProjects = qEnvironmentVariableIsSet("GENESIS_PROJECTS");
            // GENESIS_PROJECTS wins and the folder is created.
            const auto chosen = home.filePath("My characters");
            qputenv("GENESIS_PROJECTS", chosen.toUtf8());
            auto folder = projectsDirectory();
            CHECK(QFileInfo(chosen).isDir() && folder == QFileInfo(chosen).canonicalFilePath());
            // Without it, the documents folder of the user.
            qunsetenv("GENESIS_PROJECTS");
            QFile dirs(home.filePath("user-dirs.dirs"));
            CHECK(dirs.open(QFile::WriteOnly));
            dirs.write("XDG_DOCUMENTS_DIR=\"" + home.path().toUtf8() + "/Papers\"\n");
            dirs.close();
            qputenv("XDG_CONFIG_HOME", home.path().toUtf8());
            folder = projectsDirectory();
            const QFileInfo papers(home.filePath("Papers/Genesis Projects"));
            CHECK(papers.isDir() && folder == papers.canonicalFilePath());
            hadConfig ? qputenv("XDG_CONFIG_HOME", documents) : qunsetenv("XDG_CONFIG_HOME");
            hadProjects ? qputenv("GENESIS_PROJECTS", previous) : qunsetenv("GENESIS_PROJECTS");
        }
        {
            Scene state;
            QList<Scene> steps;
            auto publish = [&](const Scene &s, QString) { steps.append(s); };
            J body{{"command", "anatomy.create"}, {"profile", "male"}};
            auto height = [](int n) {
                return J{{"command", "anatomy.set"}, {"values", J{{"height", n}}}};
            };
            bool failed = false;
            try {
                applyEdits(state, {body, height(0)}, publish);
            } catch (const std::exception &) {
                failed = true;
            }
            CHECK(failed && steps.empty() && state.meshes.empty());
            applyEdits(state, {body, height(165)}, publish);
            CHECK(steps.size() == 2 && steps.first().anatomy.params["height"] != 165);
            CHECK(steps.last().anatomy.params["height"] == 165 && state.anatomy.params["height"] == 165);
            applyEdits(state, {J{{"command", "strands.create"}, {"style", "short"}},
                               J{{"command", "strands.anchor"}, {"index", 0}}}, {});
            CHECK(state.anatomy.hair.locks.first().anchored);
            CHECK(!state.anatomy.hair.locks.last().anchored);
        }
        {
            QFile example(EXPRESSION_SEQUENCE);
            CHECK(example.open(QFile::ReadOnly));
            auto commands = QJsonDocument::fromJson(example.readAll()).array();
            CHECK(commands.size() == 9);
            Scene elf;
            applyEdits(elf, commands, [&](const Scene &s, QString key) {
                if (key == "identity.expression")
                    CHECK(s.anatomy.identity["ears"] == 100);
            });
            Scene start;
            while (commands.size() > 5)
                commands.removeLast();
            applyEdits(start, commands, {});
            CHECK(start.anatomy.identity == elf.anatomy.identity);
            CHECK(start.anatomy.evaluated == elf.anatomy.evaluated);
        }
        QTemporaryDir dir, outside;
        CHECK(dir.isValid() && outside.isValid());
        {
            Scene document;
            int commits = 0;
            EditorHooks editor;
            editor.read = [&](QString) { return document; };
            editor.commit = [&](const Scene &s, QString, J) {
                document = s;
                ++commits;
            };
            editor.capture = [] {
                QImage img(8, 8, QImage::Format_RGB32);
                img.fill(Qt::green);
                return img;
            };
            bool handShown = false;
            editor.compareHands = [&](bool show) {
                handShown = show;
                Comparison result;
                result.report = {{"side", "right"}};
                for (auto name : {"dorsal", "palm", "thumb", "little"})
                    result.images[name] = editor.capture();
                return result;
            };
            editor.compareTorso = [&](bool) {
                Comparison result;
                for (auto name : {"front", "back", "side", "sideRight"})
                    result.images[name] = editor.capture();
                return result;
            };
            editor.compareHeadNeck = editor.compareLegs = editor.compareTorso;
            editor.compareArms = [&](bool) {
                Comparison result;
                for (auto name : {"front", "back", "top", "bottom"})
                    result.images[name] = editor.capture();
                return result;
            };
            editor.compareFeet = [&](bool) {
                Comparison result;
                result.report = {{"side", "left"}};
                for (auto name : {"instep", "sole", "medial", "lateral"})
                    result.images[name] = editor.capture();
                return result;
            };
            editor.turntable = [&](const Scene *) { return QList<QImage>(8, editor.capture()); };
            auto endpoint = editorSession(dir.path(), editor);
            auto client = mcpSession(dir.path(), {}, endpoint);
            auto request = [&](QString name, J args = J{}) {
                J req{{"jsonrpc", "2.0"},
                      {"id", 2},
                      {"method", "tools/call"},
                      {"params", J{{"name", "genesis_" + name}, {"arguments", args}}}};
                return QJsonDocument::fromJson(client(QJsonDocument(req).toJson(QJsonDocument::Compact)))
                    .object()["result"]
                    .toObject();
            };
            client(
                R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25"}})");
            client(R"({"jsonrpc":"2.0","method":"notifications/initialized"})");
            CHECK(request("edit", {{"commands", A{J{{"command", "anatomy.create"},
                                                    {"profile", "male"}}}}})["isError"] == false);
            CHECK(commits == 1 && !document.meshes.empty());
            CHECK(request("compare", {{"torso", true}})["content"].toArray().size() == 5);
            CHECK(request("compare", {{"torso", true}, {"hands", true}})["isError"] == true);
            CHECK(request("compare", {{"headNeck", true}})["content"].toArray().size() == 5);
            CHECK(request("compare", {{"headNeck", true}, {"torso", true}})["isError"] == true);
            CHECK(request("compare", {{"headNeck", true}, {"head", true}})["isError"] == true);
            for (QString limb : {"arms", "legs"}) {
                CHECK(request("compare", {{limb, true}})["content"].toArray().size() == 5);
                CHECK(request("compare", {{limb, true}, {"torso", true}})["isError"] == true);
            }
            auto feet = request("compare", {{"feet", true}});
            CHECK(feet["content"].toArray().size() == 5 &&
                  feet["structuredContent"].toObject()["side"] == "left");
            CHECK(request("compare", {{"feet", true}, {"hands", true}})["isError"] == true);
            auto hand = request("compare", {{"hands", true}, {"show", true}});
            CHECK(hand["structuredContent"].toObject()["side"] == "right" &&
                  hand["content"].toArray().size() == 5 && handShown && commits == 1);
            CHECK(request("compare", {{"hands", true}, {"body", true}})["isError"] == true);
            CHECK(request("turntable")["content"].toArray().size() == 8);
            auto check = request("diagnose", {{"region", "chest"}});
            CHECK(
                check["structuredContent"].toObject()["before"].toObject()["angles"].toArray().size() ==
                8);
            CHECK(request("section", {{"heightMm", 1320}})["isError"] == false);
            CHECK(request("section", {{"offsetMm", 0}})["structuredContent"].toObject()["plane"] ==
                  "sagittal");
            CHECK(request("section", {{"heightMm", 1400}, {"offsetMm", 0}})["isError"] == true);
            CHECK(request("section", {{"offsetMm", 36}})["isError"] == true);
            auto planes =
                request("volume", {{"region", "headNeck"}, {"fuse", true}, {"cheekProjection", 55}});
            CHECK(
                planes["structuredContent"].toObject()["after"].toObject()["cheekWidthMm"].isDouble() &&
                commits == 1);
            auto layers = request(
                "volume", {{"region", "jaw"}, {"structure", true}, {"masseter", 40}, {"jawShadow", 70}});
            CHECK(layers["structuredContent"].toObject()["after"].toObject()["jawWidthMm"].isDouble() &&
                  commits == 1);
            auto separated = request("volume", {{"region", "jaw"}, {"separate", true}, {"throat", 65}});
            CHECK(separated["structuredContent"]
                      .toObject()["after"]
                      .toObject()["submentalDepthMm"]
                      .isDouble() &&
                  commits == 1);
            auto volume = request("volume", {{"review", true}});
            CHECK(volume["content"].toArray().size() == 9 && commits == 1);
            CHECK(request("volume", {{"iterations", 12}})["isError"] == true);
            auto jaw = request("volume", {{"region", "jaw"}, {"fuse", true}, {"jawEdge", 70}});
            CHECK(jaw["structuredContent"].toObject()["region"] == "jaw" && commits == 1);
            auto proposal =
                request("polish", {{"review", true}, {"region", "chest"}, {"definition", -4}});
            CHECK(proposal["content"].toArray().size() == 9 && commits == 1);
            CHECK(request("polish", {{"iterations", 12}})["isError"] == true);
            CHECK(request("polish", {{"region", "x"}})["isError"] == true);
            execute(document, {{"command", "anatomy.set"}, {"values", J{{"height", 191}}}});
            CHECK(request("inspect")["structuredContent"].toObject()["anatomy"].toObject()["height"] ==
                  191);
            CHECK(request("view", {{"region", "face"}, {"view", "side"}})["isError"] == false);
            CHECK(commits == 2 && document.cam.side == "side");
            CHECK(request("view", {{"region", "portrait"}, {"view", "wrong"}})["isError"] == true);
            CHECK(document.cam.side == "side" && commits == 2);
            CHECK(request("view", {{"workspace", "unknown"}})["isError"] == true && commits == 2);
            CHECK(request("view", {{"workspace", "hair"}, {"hairOnly", true}})["isError"] == true);
            CHECK(request("view", {{"workspace", "face"}, {"hairOnly", false}})["isError"] == true);
            CHECK(request("view", {{"workspace", "face"}, {"hairXray", "character"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "hair"}, {"hairXray", "character"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "hair"}, {"xrayOpacity", 96}})["isError"] == true);
            {
                const auto original = document;
                execute(document, {{"command", "strands.create"}, {"style", "short"}});
                auto hair = document.anatomy.hair;
                auto sim = request("hair_roots", {{"operation", "fill"}, {"lowerMm", 8}});
                CHECK(sim["structuredContent"].toObject()["samples"] == 189);
                CHECK(document.anatomy.hair == hair && commits == 2);
                CHECK(request("hair_roots", {{"operation", "fill"}, {"lowerMm", 11}})["isError"] == true);
                document = original;
            }
            auto png = request("capture")["content"].toArray().first().toObject();
            CHECK(png["mimeType"] == "image/png");
            CHECK(QImage::fromData(QByteArray::fromBase64(png["data"].toString().toLatin1()))
                      .pixelColor(0, 0) == Qt::green);
            CHECK(request("open", {{"path", "../invalid.dgen"}})["isError"] == true && commits == 2);
            for (const auto &name : plateNames)
                document.refs[name].image = plate(name == "side");
            J opts{{"region", "legs"}, {"iterations", 1}, {"preview", true}};
            auto dry = request("refine", opts)["structuredContent"].toObject();
            CHECK(dry["preview"] == true && commits == 2);
            opts["preview"] = false;
            auto actual = request("refine", opts)["structuredContent"].toObject();
            CHECK(actual["applied"] == true && actual["after"] == dry["after"] && commits == 3);
            CHECK(request("view", {{"workspace", "face"}, {"armTest", "raised"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "body"}, {"armTest", "invalid"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "body"},
                                   {"armTest", "raised"},
                                   {"region", "shoulders"}})["isError"] == false);
            CHECK(commits == 4 && document.cam.side == "front" && document.cam.span < .8f);
            CHECK(request("diagnose", {{"region", "axillae"}})["isError"] == false);
            auto shoulderSpan = document.cam.span;
            CHECK(request("view", {{"region", "neckBase"}})["isError"] == false);
            CHECK(document.cam.span < shoulderSpan && document.cam.target.y() > 1.5f);
            CHECK(request("diagnose", {{"region", "neckBase"}})["isError"] == false);
            auto rest = document.anatomy.rest;
            CHECK(request("polish", {{"region", "neckBase"}, {"definition", 40}})["isError"] == false);
            CHECK(document.anatomy.rest == rest && commits == 5);
            CHECK(request("view", {{"workspace", "body"},
                                   {"legTest", "squat"},
                                   {"armTest", "down"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "face"}, {"legTest", "liftRight"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "body"},
                                   {"region", "pelvis"},
                                   {"legTest", "squat"}})["isError"] == false);
            auto hipHeight = document.cam.target.y();
            CHECK(request("view", {{"workspace", "body"},
                                   {"region", "legs"},
                                   {"legTest", "strideRight"}})["isError"] == false);
            CHECK(commits == 7 && document.cam.target.y() < hipHeight);
            CHECK(request("polish", {{"region", "glutes"}, {"preview", true}})["isError"] == false);
            CHECK(document.anatomy.rest == rest);
            CHECK(request("view", {{"workspace", "body"},
                                   {"region", "handLeft"},
                                   {"armTest", "grip"}})["isError"] == false);
            CHECK(document.cam.target.x() > .45 && document.cam.span < .4);
            CHECK(request("view", {{"workspace", "body"},
                                   {"region", "footRight"},
                                   {"legTest", "ankleFlex"}})["isError"] == false);
            CHECK(document.cam.target.x() < 0 && document.cam.target.y() < .15);
            CHECK(request("view", {{"workspace", "hands"},
                                   {"handSide", "left"},
                                   {"handView", "palm"},
                                   {"handOverlay", true},
                                   {"armTest", "spread"}})["isError"] == false);
            for (QString pose : {"opposition", "pinch"})
                CHECK(request("view", {{"workspace", "hands"}, {"armTest", pose}})["isError"] == false);
            CHECK(request("view", {{"workspace", "hands"}, {"armTest", "raised"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "body"}, {"handView", "dorsal"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "hands"}, {"handSide", "bad"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "hands"},
                                   {"handView", "palmTips"},
                                   {"handSlice", 33}})["isError"] == false);
            CHECK(request("view", {{"workspace", "hands"}, {"handView", "fingertips"}})["isError"] ==
                  false);
            CHECK(request("view", {{"workspace", "hands"},
                                   {"handView", "palm"},
                                   {"handSlice", 32}})["isError"] == true);
            CHECK(request("view", {{"workspace", "body"}, {"handSlice", 32}})["isError"] == true);
            CHECK(request("view", {{"workspace", "hands"}, {"handSlice", 100}})["isError"] == true);
            CHECK(request("view", {{"workspace", "feet"},
                                   {"footView", "sole"},
                                   {"footSide", "left"},
                                   {"legTest", "ankleFlex"}})["isError"] == false);
            CHECK(request("view", {{"workspace", "feet"},
                                   {"footView", "heelBack"},
                                   {"footSlice", 65}})["isError"] == false);
            CHECK(request("view",
                          {{"workspace", "feet"}, {"footView", "sole"}, {"footSlice", 65}})["isError"] ==
                  true);
            CHECK(request("view", {{"workspace", "feet"}, {"armTest", "grip"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "hands"}, {"footView", "sole"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "torso"}, {"torsoView", "back"},
                                   {"torsoOverlay", true}, {"armTest", "horizontal"}})["isError"] == false);
            CHECK(request("view", {{"workspace","torso"}, {"torsoView","sideRight"}})["isError"]==false);
            CHECK(request("view", {{"workspace", "arms"}, {"armsView", "bottom"}, {"armsSide", "right"},
                                   {"armsOverlay", true}, {"armTest", "horizontal"}})["isError"] == false);
            CHECK(request("view", {{"workspace", "arms"}, {"armTest", "elbowFold"}})["isError"] == false);
            CHECK(request("view", {{"workspace", "arms"}, {"legTest", "squat"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "arms"}, {"armsView", "side"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "legs"}, {"legsView", "side"}, {"legsOverlay", true},
                                   {"legTest", "kneeFold"}})["isError"] == false);
            CHECK(request("view", {{"workspace", "legs"}, {"armTest", "elbowBend"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "legs"}, {"armsSide", "left"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "body"}, {"legsOverlay", true}})["isError"] == true);
            CHECK(request("view", {{"workspace", "torso"}, {"armTest", "grip"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "feet"}, {"torsoView", "side"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "headNeck"}, {"headNeckView", "sideRight"},
                                   {"headNeckOverlay", true}})["isError"] == false);
            CHECK(request("view", {{"workspace", "headNeck"}, {"armTest", "raised"}})["isError"] == true);
            CHECK(request("view", {{"workspace", "torso"}, {"headNeckView", "side"}})["isError"] == true);
            CHECK(request("diagnose", {{"region", "jaw"}})["isError"] == false);
            CHECK(request("diagnose", {{"region", "torso"}})["isError"] == false);
            CHECK(request("diagnose", {{"region", "fingers"}})["isError"] == false);
            CHECK(request("polish",
                          {{"region", "forefeet"}, {"definition", 25}, {"preview", true}})["isError"] ==
                  false);
            CHECK(document.anatomy.rest == rest);
        }
        for (auto &name : plateNames)
            CHECK(plate(name == "side").save(dir.filePath(name + ".png")));
        CHECK(QFile::link(outside.path(), dir.filePath("outside")));
        QProcess child;
        auto env = QProcessEnvironment::systemEnvironment();
        env.remove("DISPLAY");
        env.remove("WAYLAND_DISPLAY");
        child.setProcessEnvironment(env);
        child.start(app.arguments().at(1), {"--root", dir.path()});
        CHECK(child.waitForStarted());
        auto send = [&](QByteArray data) {
            child.write(data + "\n");
            while (!child.canReadLine())
                CHECK(child.waitForReadyRead(15000));
            auto parsed = QJsonDocument::fromJson(child.readLine()).object();
            CHECK(parsed["jsonrpc"] == "2.0");
            return parsed;
        };
        int id = 0;
        auto rpc = [&](QString method, J params = J{}) {
            J request{{"jsonrpc", "2.0"}, {"id", ++id}, {"method", method}, {"params", params}};
            auto response = send(QJsonDocument(request).toJson(QJsonDocument::Compact));
            CHECK(response["id"] == id);
            return response;
        };
        CHECK(send("{")["error"].toObject()["code"] == -32700);
        CHECK(rpc("tools/list").contains("error"));
        auto hello = rpc("initialize", {{"protocolVersion", "2025-11-25"},
                                        {"capabilities", J{}},
                                        {"clientInfo", J{{"name", "test"}, {"version", "1"}}}});
        CHECK(hello["result"].toObject()["serverInfo"].toObject()["version"] == GENESIS_VERSION);
        child.write("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}\n");
        CHECK(rpc("ping").contains("result"));
        CHECK(rpc("tools/list")["result"].toObject()["tools"].toArray().size() == 19);
        auto call = [&](QString name, J args = J{}, bool fail = false) {
            auto r = rpc("tools/call", {{"name", "genesis_" + name}, {"arguments", args}})["result"]
                         .toObject();
            CHECK(r.contains("isError") && r["isError"].toBool() == fail);
            return r["structuredContent"].toObject();
        };
        call("views", {{"front", "front.png"}, {"side", "side.png"}, {"back", "back.png"}});
        call("views",
             {{"front", "front.png"}, {"side", "side.png"}, {"back", "back.png"}, {"top", "../top.png"}},
             true);
        CHECK(call("analyze")["values"].toObject().size() == 7);
        CHECK(call("inspect")["anatomy"].toObject().empty());
        call("motion_quality", {}, true);
        call("fit", {{"height", 170}, {"pose", true}});
        const auto motionBefore = call("inspect")["motion"].toObject();
        const auto cut = call("foot_rig", {{"rest", true}});
        CHECK(cut["left"].toObject()["joints"].toObject().size() == 17);
        CHECK(cut["right"].toObject()["heightMm"].toObject().size() == 3);
        CHECK(call("foot_rig", {{"fraction", .5}, {"frame", 0}})["frame"].toDouble() == .5);
        call("foot_rig", {{"rest", true}, {"frame", 1}}, true);
        call("foot_rig", {{"fraction", 1}}, true);
        const auto quality = call("motion_quality");
        CHECK(quality["frameCount"].toInt() > 0 && !quality.contains("frames"));
        CHECK(call("motion_quality", {{"frames", true}})["frames"].toArray().size() ==
              quality["frameCount"].toInt());
        CHECK(call("inspect")["motion"] == motionBefore);
        call("edit",
             {{"commands", A{J{{"command", "anatomy.set"}, {"values", J{{"height", 185}}}},
                             J{{"command", "motion.export"}, {"path", outside.filePath("bad.glb")}}}}},
             true);
        CHECK(call("inspect")["anatomy"].toObject()["height"] == 170 &&
              !QFile::exists(outside.filePath("bad.glb")));
        call("edit", {{"commands", A{J{{"command", "anatomy.set"}, {"values", J{{"height", 175}}}}}}});
        CHECK(headSheet().save(dir.filePath("bald.png")));
        call("head_sheet", {{"path", "../bald.png"}}, true);
        CHECK(call("head_sheet", {{"path", "bald.png"}})["views"] == 4);
        CHECK(call("compare", {{"head", true}})["head"] == true);
        auto four =
            rpc("tools/call", {{"name", "genesis_compare"}, {"arguments", J{{"head", true}}}})["result"]
                .toObject();
        CHECK(four["content"].toArray().size() == 5);
        CHECK(
            four["structuredContent"].toObject()["views"].toObject()["top"].toObject().contains("iou"));
        auto top = QImage::fromData(QByteArray::fromBase64(
            four["content"].toArray().last().toObject()["data"].toString().toLatin1()));
        CHECK(!top.isNull() && top.width() == 768);
        CHECK(call("compare", {{"body", true}})["body"] == true);
        call("compare", {{"head", true}, {"body", true}}, true);
        call("views",
             {{"body", true}, {"front", "front.png"}, {"side", "side.png"}, {"back", "back.png"}});
        CHECK(call("compare", {{"body", true}})["references"] == "body");
        // The model can raise its arms, and a set can carry the other views of a turnaround.
        CHECK(call("compare", {{"body", true}, {"tpose", true}})["tpose"] == true);
        call("compare", {{"body", true}, {"tpose", 1}}, true);
        const J turnaround{{"body", true},           {"front", "front.png"},     {"side", "side.png"},
                           {"back", "back.png"},     {"sideRight", "side.png"}, {"quarterFront", "front.png"},
                           {"quarterBack", "back.png"}};
        CHECK(call("views", turnaround)["views"] == 6);
        auto six = rpc("tools/call", {{"name", "genesis_compare"}, {"arguments", J{{"body", true}}}})["result"]
                       .toObject();
        CHECK(six["content"].toArray().size() == 7 &&
              six["structuredContent"].toObject()["views"].toObject().contains("sideRight"));
        for (const QString view : {"sideRight", "bottom", "quarterFront", "quarterBack"}) {
            auto escaped = turnaround;
            escaped[view] = "../side.png";
            call("views", escaped, true);
        }
        call("views", {{"body", true}, {"folder", outside.path()}}, true);
        call("views",
             {{"body", true}, {"front", "front.png"}, {"side", "side.png"}, {"back", "back.png"}});
        call("edit", {{"commands", A{J{{"command", "identity.create"}}}}});
        CHECK(call("refine", {{"region", "head"}, {"preview", true}})["preview"] == true);
        call("refine", {{"iterations", 7}}, true);
        CHECK(call("refine", {{"preview", true}, {"iterations", 1}, {"tpose", true}})["before"]
                  .toObject()["tpose"] == true);
        auto probe = call("refine", {{"preview", true}, {"iterations", 1}});
        CHECK(probe["applied"] == false && probe["before"].isObject());
        auto comparison = rpc("tools/call", {{"name", "genesis_compare"}})["result"].toObject();
        CHECK(comparison["content"].toArray().size() == 4);
        CHECK(comparison["structuredContent"].toObject()["views"].toObject().size() == 3);
        for (int i = 1; i <= 3; i++) {
            auto img = comparison["content"].toArray()[i].toObject();
            CHECK(img["type"] == "image" &&
                  !QImage::fromData(QByteArray::fromBase64(img["data"].toString().toLatin1())).isNull());
        }
        call("save", {{"path", "../bad.dgen"}}, true);
        call("save", {{"path", "outside/bad.dgen"}}, true);
        call("save", {{"path", outside.filePath("bad.dgen")}}, true);
        call("save", {{"path", "model.dgen"}});
        call("save", {{"path", "model.dgen"}}, true);
        call("open", {{"path", "model.dgen"}});
        call("save", {{"path", "model.dgp"}});
        call("open", {{"path", "model.dgp"}});
        call("piece", {{"operation", "save"}, {"kind", "rig"}, {"name", "Rig"}, {"path", "elf.dgr"}});
        call("piece", {{"operation", "apply"}, {"path", "elf.dgr"}});
        call("piece", {{"operation", "save"}, {"kind", "rig"}, {"name", "Bad"}, {"path", "elf.dgh"}}, true);
        CHECK(call("inspect")["anatomy"].toObject()["height"] == 175);
        call("piece", {{"operation", "save"}, {"kind", "face"}, {"name", "Elf"}, {"path", "elf.dgpiece"}});
        call("piece", {{"operation", "save"}, {"kind", "face"}, {"name", "Elf"}, {"path", "elf.dgpiece"}}, true);
        call("piece", {{"operation", "save"}, {"kind", "face"}, {"name", "Elf"}, {"path", "../elf.dgpiece"}}, true);
        call("piece", {{"operation", "apply"}, {"path", "model.dgen"}}, true);
        const QJsonValue portrait = call("inspect")["identity"];
        call("edit", {{"commands", A{J{{"command", "identity.set"}, {"values", J{{"ears", 91}}}}}}});
        CHECK(call("inspect")["identity"] != portrait);
        CHECK(call("piece", {{"operation", "apply"}, {"path", "elf.dgpiece"}})["name"] == "Elf");
        CHECK(call("inspect")["identity"] == portrait);
        call("export", {{"path", "model.glb"}, {"animated", true}});
        CHECK(QFileInfo(dir.filePath("model.glb")).size() > 10000);
        call("export", {{"path", "base.glb"}, {"bodyOnly", true}, {"animated", true}}, true);
        call("export", {{"path", "base.glb"}, {"bodyOnly", true}});
        bool rig = false;
        auto base = loadModel(dir.filePath("base.glb"), rig);
        CHECK(!rig && base.size() == 1 && base.first().points.size() > 10000);
        child.closeWriteChannel();
        CHECK(child.waitForFinished() && child.exitCode() == 0);
        return 0;
    } catch (std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
