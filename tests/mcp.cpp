#include "session.h"
#include "plates.h"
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
        }
        QTemporaryDir dir, outside;
        CHECK(dir.isValid() && outside.isValid());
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
        CHECK(rpc("tools/list")["result"].toObject()["tools"].toArray().size() == 8);
        auto call = [&](QString name, J args = J{}, bool fail = false) {
            auto r = rpc("tools/call", {{"name", "genesis_" + name}, {"arguments", args}})["result"]
                         .toObject();
            CHECK(r.contains("isError") && r["isError"].toBool() == fail);
            return r["structuredContent"].toObject();
        };
        call("views", {{"front", "front.png"}, {"side", "side.png"}, {"back", "back.png"}});
        CHECK(call("analyze")["values"].toObject().size() == 7);
        CHECK(call("inspect")["anatomy"].toObject().empty());
        call("fit", {{"height", 170}, {"pose", true}});
        call("edit",
             {{"commands", A{J{{"command", "anatomy.set"}, {"values", J{{"height", 185}}}},
                             J{{"command", "motion.export"}, {"path", outside.filePath("bad.glb")}}}}},
             true);
        CHECK(call("inspect")["anatomy"].toObject()["height"] == 170 &&
              !QFile::exists(outside.filePath("bad.glb")));
        call("edit", {{"commands", A{J{{"command", "anatomy.set"}, {"values", J{{"height", 175}}}}}}});
        call("save", {{"path", "../bad.dgen"}}, true);
        call("save", {{"path", "outside/bad.dgen"}}, true);
        call("save", {{"path", outside.filePath("bad.dgen")}}, true);
        call("save", {{"path", "model.dgen"}});
        call("save", {{"path", "model.dgen"}}, true);
        call("open", {{"path", "model.dgen"}});
        CHECK(call("inspect")["anatomy"].toObject()["height"] == 175);
        call("export", {{"path", "model.glb"}, {"animated", true}});
        CHECK(QFileInfo(dir.filePath("model.glb")).size() > 10000);
        child.closeWriteChannel();
        CHECK(child.waitForFinished() && child.exitCode() == 0);
        return 0;
    } catch (std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
