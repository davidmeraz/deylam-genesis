#include "studio/animationstudio.h"
#include "project/formats.h"
#include "studio/studio.h"
#include "studio/filepreview.h"
using namespace deylam;
// Prefer the enclosing character project. Never guess between multiple characters.
static QString pieceProject(const QString &piece, bool batch) {
    QDir dir = QFileInfo(piece).absoluteDir();
    const bool rig = QFileInfo(piece).suffix().compare("dgr", Qt::CaseInsensitive) == 0;
    do {
        // A rig belongs on the undecorated body. Other pieces still use the project.
        if (rig && dir.dirName().compare("Rigs", Qt::CaseInsensitive) == 0) {
            const QDir base(dir.absoluteFilePath("../Base"));
            const auto bodies = base.entryList({"*.dgc"}, QDir::Files);
            if (bodies.size() == 1)
                return base.absoluteFilePath(bodies.first());
            if (bodies.size() > 1)
                break;
        }
        const auto files = dir.entryList({"*.dgp", "*.dgc"}, QDir::Files);
        const auto primary = dir.dirName() + ".dgp";
        if (files.contains(primary))
            return dir.filePath(primary);
        if (files.size() == 1)
            return dir.filePath(files.first());
        if (!files.isEmpty())
            break;
    } while (dir.cdUp());
    require(!batch, "No se encontró un personaje único para la pieza");
    return QFileDialog::getOpenFileName(nullptr, "Elige un personaje para probar la pieza",
                                        QFileInfo(piece).absolutePath(), "Genesis (*.dgp *.dgc *.dgen)");
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setFont(interfaceFont());
    app.setWindowIcon(QIcon(":/assets/genesis.svg"));
    app.setApplicationName("Deylam Genesis");
    app.setOrganizationName("Deylam");
    app.setApplicationVersion(GENESIS_VERSION);
    installIconStyle(app);
    if (!applyTheme(QSettings().value("lightTheme", false).toBool()))
        return 1;
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({"studio", "Open Studio Animations with an optional .dgseq file"});
    parser.addVersionOption();
    parser.addOption({"live-mcp", "Vista en vivo para una sesión MCP", "carpeta"});
    parser.addOption({"replay", "Reproducir una secuencia de diseño", "archivo"});
    parser.addOption({"script", "Secuencia JSON", "archivo"});
    parser.addOption({"preview", "Vista previa de un documento o pieza antes de editar"});
    parser.addOption({"benchmark", "Medir durante 5 segundos"});
    parser.addOption({"quit", "Cerrar al completar"});
    parser.addPositionalArgument("archivo", "Proyecto, pieza o modelo", "[archivo]");
    parser.process(app);
    QVulkanInstance instance;
    instance.setApiVersion({1, 2, 0});
    if (instance.supportedExtensions().contains("VK_EXT_swapchain_colorspace"))
        instance.setExtensions({"VK_EXT_swapchain_colorspace"});
    if (!instance.create()) {
        qCritical("No se pudo iniciar Vulkan");
        return 1;
    }
    try {
        if (parser.isSet("live-mcp") || parser.isSet("replay")) {
            require(parser.isSet("live-mcp") != parser.isSet("replay"), "Elige solo un modo de vista");
            return liveSession(instance, parser.value("live-mcp"), parser.value("replay"));
        }
        bool batch = parser.isSet("quit") || parser.isSet("benchmark");
        const auto input = parser.positionalArguments().value(0);
        if (parser.isSet("studio") || input.endsWith(".dgseq", Qt::CaseInsensitive)) {
            require(!batch && !parser.isSet("script") && !parser.isSet("preview") &&
                    (input.isEmpty() || input.endsWith(".dgseq", Qt::CaseInsensitive)), "Studio Animations expects a .dgseq file");
            showAnimationStudio(nullptr, &instance, projectsDirectory(), input);
            return 0;
        }
        const bool piece = pieceSuffixes.contains(QFileInfo(input).suffix().toLower());
        const bool preview = parser.isSet("preview");
        if (preview)
            require(!batch && !parser.isSet("script") && (piece || isDocument(input)),
                    "La vista previa necesita un documento o pieza de Genesis");
        const QString project = piece ? pieceProject(input, batch) : QString{};
        if (piece && project.isEmpty())
            return 0;
        if (preview && !previewFile(instance, input, project))
            return 0;
        Studio w(instance, batch);
        std::unique_ptr<EditorServer> endpoint;
        if (!batch && !piece && !parser.isSet("script")) {
            const auto root = projectsDirectory();
            const QDir projects(root);
            endpoint = std::make_unique<EditorServer>(root);
            if (!endpoint->listen(w.editorEndpoint(root))) {
                editorRequest(root, "activate");
                if (parser.positionalArguments().isEmpty())
                    return 0;
                auto path = projects.relativeFilePath(
                    QFileInfo(parser.positionalArguments().first()).absoluteFilePath());
                J request{{"jsonrpc", "2.0"},
                          {"id", 1},
                          {"method", "tools/call"},
                          {"params", J{{"name", "genesis_open"}, {"arguments", J{{"path", path}}}}}};
                auto response =
                    editorRequest(root, QJsonDocument(request).toJson(QJsonDocument::Compact));
                auto result = QJsonDocument::fromJson(response).object()["result"].toObject();
                require(!result["isError"].toBool(true),
                        "No se pudo abrir el proyecto en la ventana actual");
                return 0;
            }
        }
        const QString recovery = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/recovery";
        if (endpoint && parser.positionalArguments().isEmpty()) {
            // Without a project, the first screen comes alone. The editor opens with the choice.
            app.setQuitOnLastWindowClosed(false);
            w.startRecovery(recovery);
            w.offerRecovery();
            if (!w.isVisible())
                w.openHub();
            app.setQuitOnLastWindowClosed(true);
            return app.exec();
        }
        // An unnamed copy keeps Save from overwriting the source character.
        if (piece)
            w.openDocument(load(project), {});
        w.show();
        if (parser.isSet("benchmark")) {
            w.viewportContainer->setFixedSize(1920, 1080);
            w.adjustSize();
        }
        A jobs;
        if (!input.isEmpty()) {
            const auto command = piece ? "piece.apply" : isDocument(input) ? "project.open" : "scene.import";
            jobs.append(J{{"command", command}, {"path", input}});
            if (QFileInfo(input).suffix().compare("dgr", Qt::CaseInsensitive) == 0)
                jobs.append(J{{"command", "workspace.set"}, {"name", "rig"}});
        }
        if (parser.isSet("script")) {
            QFile f(parser.value("script"));
            require(f.open(QFile::ReadOnly), "Script inaccesible");
            auto doc = QJsonDocument::fromJson(f.readAll());
            require(doc.isArray(), "Se requiere una lista de comandos");
            for (auto j : doc.array())
                jobs.append(j);
        }
        // Wayland can map the main window before the Vulkan child has
        // received its first exposure, especially on another workspace.
        QTimer startup;
        QElapsedTimer exposed;
        w.busy = true;
        QObject::connect(&startup, &QTimer::timeout, &w, [&] {
            if (!batch && !w.v->isExposed()) {
                exposed.invalidate();
                return;
            }
            if (!exposed.isValid())
                exposed.start();
            if (!w.v->isValid() || w.v->frames == 0) {
                if (exposed.elapsed() < 15000)
                    return;
                qCritical("Viewport Vulkan no disponible");
                app.exit(2);
                return;
            }
            startup.stop();
            w.busy = false;
            for (auto j : jobs)
                if (!w.dispatch(j.toObject(), true)) {
                    if (batch) {
                        app.exit(1);
                        return;
                    }
                    break;
                }
            if (!batch && jobs.isEmpty())
                w.openStage(0);
            if (endpoint) {
                w.startRecovery(recovery);
                w.offerRecovery();
            }
            if (parser.isSet("benchmark")) {
                auto *timer = new QTimer(&w);
                QObject::connect(timer, &QTimer::timeout, &w, [&] {
                    w.v->scene.cam.yaw += .4f;
                    w.v->refresh(false);
                });
                timer->start(0);
                int start = w.v->frames;
                auto time = std::make_shared<QElapsedTimer>();
                time->start();
                QTimer::singleShot(5000, &w, [&, start, time, timer] {
                    timer->stop();
                    QTextStream(stdout)
                        << w.v->physicalDeviceProperties()->deviceName << " "
                        << w.v->swapChainImageSize().width() << "x" << w.v->swapChainImageSize().height()
                        << " FPS " << (w.v->frames - start) * 1000. / time->elapsed() << Qt::endl;
                    app.quit();
                });
            } else if (batch)
                app.quit();
        });
        startup.start(50);
        return app.exec();
    } catch (std::exception &e) {
        if (parser.isSet("preview"))
            QMessageBox::warning(nullptr, "Deylam Genesis", QString::fromUtf8(e.what()));
        qCritical("%s", e.what());
        return 1;
    }
}
