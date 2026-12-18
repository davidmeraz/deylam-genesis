#include "atlasdialog.h"
#include "connection.h"
#include "live.h"
#include "intelligencepanel.h"
#include "referencedialog.h"
#include "references.h"
#include "motionpanel.h"
#include "motion.h"
#include "celestialpanel.h"
#include "atelierpanel.h"
#include "atelier.h"
#include "anatomy.h"
#include "strandpanel.h"
#include "strands.h"
#include "identitypanel.h"
#include "brushpanel.h"
#include "anatomypanel.h"
#include "handpanel.h"
#include "torsopanel.h"
#include "topologypanel.h"
#include <QtWidgets>
#include <QSvgRenderer>
using namespace deylam;
class Studio : public QMainWindow {
  public:
    View *v = new View;
    Scene &s = v->scene;
    History history;
    QString path;
    bool busy = false, dirty = false, automation;
    QSettings settings;
    QTreeWidget *tree = new QTreeWidget;
    QListWidget *timeline = new QListWidget;
    QPlainTextEdit *log = new QPlainTextEdit;
    QLineEdit *input = new QLineEdit;
    QTabWidget *tabs = new QTabWidget;
    QComboBox *side = new QComboBox, *style = new QComboBox;
    QCheckBox *lock = new QCheckBox("Bloquear ajuste"), *guide = new QCheckBox("Guías"),
              *mirror = new QCheckBox("Simetría X");
    QSpinBox *heads = new QSpinBox;
    QDoubleSpinBox *fields[9], *offset[3], *ref[4];
    BrushPanel *brushes = nullptr;
    QStackedWidget *inspector = new QStackedWidget;
    QDockWidget *properties = nullptr;
    Qt::DockWidgetArea defaultCorner = Qt::BottomDockWidgetArea;
    IdentityPanel *identity;
    QAction *identityMode, *strandsMode;
    QAction *motionMode;
    MotionPanel *motion;
    IntelligencePanel *intelligence;
    ComparisonPanel *comparison;
    QDockWidget *comparisonDock;
    QDockWidget *studyDock;
    QAction *celestialMode;
    CelestialPanel *celestial;
    QAction *atelierMode;
    AtelierPanel *atelier;
    StrandPanel *strands;
    AnatomyPanel *anatomy;
    LimbPanel *hands, *feet;
    TorsoPanel *torso, *headNeck;
    QStackedWidget *guides = new QStackedWidget;
    bool restoreComparison = false, portraitComparison = false;
    PortraitReferences *faceRefs, *hairRefs;
    void showComparison() {
        if (v->faceReferences() || v->hairReferences()) {
            portraitComparison = true;
            guides->setCurrentWidget(comparison);
            comparisonDock->setWindowTitle("Comparación");
        }
        comparisonDock->show();
        comparisonDock->raise();
    }
    QAction *anatomyMode;
    QMap<QString, QAction *> spaces;
    void workspace(QString name) {
        portraitComparison = false;
        v->setWorkspace(name);
        if ((v->limb().active || v->faceReferences() || v->hairReferences()) && !automation) {
            comparisonDock->show();
            comparisonDock->raise();
        }
        if (!automation && (name == "animation" || name == "rig") && duration(s.motion)) {
            tabs->setCurrentWidget(motion->sheet);
            studyDock->show();
            studyDock->raise();
        }
        if (v->identityMode)
            identity->focusTraits(v->expressionMode);
        if (!automation && name != "preview") {
            properties->show();
            properties->raise();
        }
    }
    TopologyPanel *topology;
    QAction *topologyMode, *sculpt, *edit, *quad, *grid, *axes;
    QLabel *stats = new QLabel, *fps = new QLabel, *active = new QLabel;
    QTimer clock, redraw;
    double viewportFps = 0;
    QLabel *connection = new QLabel;
    bool receiving = false, comparingBody = false;
    McpHandler editorEndpoint(QString root) {
        connection->setObjectName("liveBadge");
        connection->setText("MCP disponible");
        statusBar()->addPermanentWidget(connection);
        EditorHooks hooks;
        hooks.status = [this] {
            J state{{"file", QFileInfo(path).fileName()},
                    {"modified", dirty},
                    {"pid", QCoreApplication::applicationPid()},
                    {"viewportFps", viewportFps},
                    {"device",
                     v->isValid() ? QString(v->physicalDeviceProperties()->deviceName) : QString{}},
                    {"undoSteps", history.cursor},
                    {"view", v->limb().active ? v->limb().camera.side : s.cam.side},
                    {"handSide", v->hand.left ? "left" : "right"},
                    {"footSide", v->foot.left ? "left" : "right"},
                    {"workspace", v->workspace()},
                    {"bodyPose", v->posedBody()},
                    {"armTest", armTests.at(v->armTest)},
                    {"legTest", legTests.at(v->legTest)},
                    {"reliefMap", v->reliefMap},
                    {"region", v->sculptRegion},
                    {"hideHair", v->hideHair},
                    {"hairXray", v->inspectingHair() ? v->hairXray : "off"},
                    {"xrayOpacity", v->xrayOpacity},
                    {"hairOnly", v->isolatingHair()}};
            const auto &hand = v->limb();
            if (hand.active && hand.volume) {
                J section{{"percent", hand.percent},
                          {"distanceMm", hand.distance()},
                          {"empty", hand.slice.lines.empty()}};
                if (!hand.slice.lines.empty()) {
                    section["widthMm"] = hand.slice.bounds.width();
                    section["depthMm"] = hand.slice.bounds.height();
                }
                state[hand.feet ? "footSection" : "handSection"] = section;
            }
            return state;
        };
        hooks.read = [this](QString name) {
            require(!busy && !QApplication::activeModalWidget() && v->tool.isEmpty() && !v->stroke &&
                        v->dragKnot < 0 && v->corners.empty() && !QApplication::mouseButtons(),
                    "Termina la operación en curso en el editor");
            require(name != "genesis_open" || !dirty, "Hay cambios sin guardar en el editor");
            return s;
        };
        hooks.turntable = [this](const Scene *candidate) {
            if (!candidate)
                return v->turntable();
            require(v->bodyMode, "Abre Cuerpo para comparar el pulido");
            QScopedValueRollback swap(v->body, *candidate);
            auto restore = qScopeGuard([this] {
                ++v->geom;
                v->refresh(false);
            });
            ++v->geom;
            return v->turntable();
        };
        hooks.compareHands = [this](bool show) { return compareLimb(hands, show); };
        hooks.compareHeadNeck = [this](bool show) { return compareLimb(headNeck, show); };
        hooks.compareTorso = [this](bool show) { return compareLimb(torso, show); };
        hooks.compareFeet = [this](bool show) { return compareLimb(feet, show); };
        hooks.capture = [this] {
            require(v->isExposed() && v->isValid(), "El visor debe estar visible");
            return snap();
        };
        hooks.commit = [this](const Scene &next, QString name, J args) {
            if (name == "genesis_compare") {
                showComparison();
                comparison->configure(args.value("outfit").toBool(), args.value("motion").toBool(true),
                                      args.value("head").toBool(), args.value("body").toBool());
                return;
            }
            if (name == "genesis_open") {
                openDocument(next, args["path"].toString());
                connection->setText("Codex  ·  Proyecto abierto");
                return;
            }
            if (name == "genesis_view") {
                if (args.contains("workspace"))
                    workspace(args["workspace"].toString());
                if (args.contains("reliefMap")) {
                    v->curvatureMap = false;
                    v->reliefMap = args["reliefMap"].toBool();
                }
                if (args.contains("faceOverlay"))
                    v->faceOverlay = args["faceOverlay"].toBool();
                if (args.contains("hideHair"))
                    v->hideHair = args["hideHair"].toBool();
                if (args.contains("hairXray"))
                    v->hairXray = args["hairXray"].toString();
                if (args.contains("xrayOpacity"))
                    v->xrayOpacity = args["xrayOpacity"].toInt();
                if (args.contains("hairOnly"))
                    v->hairOnly = args["hairOnly"].toBool();
                if (args.contains("bodyPose")) {
                    v->armTest = v->legTest = 0;
                    v->bodyPose = args["bodyPose"].toBool();
                }
                if (args.contains("armTest") || args.contains("legTest")) {
                    v->armTest = armTests.indexOf(args.value("armTest").toString("normal"));
                    v->legTest = legTests.indexOf(args.value("legTest").toString("normal"));
                }
                if (v->limb().upperBody) {
                    const QString prefix = v->headNeck.active ? "headNeck" : "torso";
                    if (args.contains(prefix + "View"))
                        v->focusLimb(torsoViews.indexOf(args[prefix + "View"].toString()));
                    if (args.contains(prefix + "Overlay")) {
                        bool &overlay =
                            v->headNeck.active && v->jawReference ? v->jawOverlay : v->limb().overlay;
                        overlay = args[prefix + "Overlay"].toBool();
                    }
                } else if (v->limb().active) {
                    auto &part = v->limb();
                    QString prefix = part.feet ? "foot" : "hand";
                    if (args.contains(prefix + "Side"))
                        part.left = args[prefix + "Side"] == "left";
                    if (args.contains(prefix + "Slice"))
                        part.percent = args[prefix + "Slice"].toInt();
                    if (args.contains(prefix + "View")) {
                        auto name = args[prefix + "View"].toString();
                        part.volume = (part.feet ? footVolumeViews : volumeViews).contains(name);
                        v->focusLimb(part.names().indexOf(name));
                    } else if (args.contains(prefix + "Slice") && !part.volume) {
                        part.volume = true;
                        v->focusLimb(part.feet ? 1 : 3);
                    } else if (args.contains(prefix + "Side"))
                        v->focusLimb(part.angle);
                    if (args.contains(prefix + "Overlay"))
                        part.superimpose() = args[prefix + "Overlay"].toBool();
                } else if (args.value("region").toString("current") != "current") {
                    s.cam = next.cam;
                    v->followLimb(args["region"].toString());
                    s.quad = next.quad;
                    s.style = next.style;
                } else if (args.contains("view")) {
                    execute(s, {{"command", "camera.set"}, {"view", args["view"]}});
                    s.quad = false;
                }
                sync();
                return;
            }
            auto old = s;
            motion->play(false);
            s = next;
            QStringList labels;
            for (auto entry : args["commands"].toArray()) {
                auto cmd = entry.toObject()["command"].toString();
                labels << stepName(cmd);
                if (cmd.startsWith("motion."))
                    v->motionMode = true;
            }
            if (v->bodyMode && (name == "genesis_refine" || name == "genesis_fit")) {
                v->bodyPose =
                    name == "genesis_fit" ? args["pose"].toBool() : args.value("motion").toBool(true);
            } else if (name == "genesis_refine") {
                v->motionMode = args.value("motion").toBool(true) && !s.motion.clip.isEmpty();
                v->showBones = false;
            }
            if (name == "genesis_fit" && !v->bodyMode)
                v->motionMode = args["pose"].toBool();
            if (labels.empty())
                labels << stepName(name);
            const auto label = "Codex  ·  " + labels.join(" → ");
            v->missing.clear();
            record(old, label);
            connection->setText("Codex  ·  " + labels.last());
            message(label);
        };
        auto tools = editorSession(root, hooks);
        return [this, tools](const QByteArray &line) {
            if (receiving)
                return QByteArray{};
            QScopedValueRollback guard(receiving, true);
            if (line.trimmed() == "activate") {
                if (isMinimized())
                    showNormal();
                raise();
                activateWindow();
                return QByteArray("ok");
            }
            return tools(line);
        };
    }
    QElapsedTimer elapsed;
    int lastFrame = 0;
    Studio(QVulkanInstance &instance, bool batch) : automation(batch) {
        setWindowIcon(QIcon(":/assets/genesis.svg"));
        resize(1440, 900);
        v->setVulkanInstance(&instance);
        auto devices = v->availablePhysicalDevices();
        require(!devices.empty(), "Vulkan sin dispositivos");
        for (int i = 0; i < devices.size(); i++)
            if (devices[i].deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
                v->setPhysicalDeviceIndex(i);
                break;
            }
        v->setPreferredColorFormats({VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM});
        auto *container = QWidget::createWindowContainer(v);
        container->setMinimumSize(360, 260);
        setCentralWidget(container);
        v->info = [this](QString msg) { message(msg); };
        v->changed = [this] { sync(); };
        v->commit = [this](Scene old, QString label) { record(old, label); };
        buildMenus();
        buildPanels();
        statusBar()->addWidget(stats, 1);
        statusBar()->addPermanentWidget(fps);
        if (!automation) {
            restoreGeometry(settings.value("geometry").toByteArray());
            restoreState(settings.value("layout").toByteArray());
            s.grid = settings.value("grid", true).toBool();
            s.style = settings.value("style", "solid").toString();
        }
        defaultCorner = corner(Qt::BottomRightCorner);
        fps->setText("0 FPS");
        fps->setToolTip("Fotogramas renderizados por segundo y tiempo medio por fotograma");
        elapsed.start();
        connect(&clock, &QTimer::timeout, this, [this] {
            const int n = v->frames;
            const auto ms = std::max<qint64>(1, elapsed.restart());
            viewportFps = (n - lastFrame) * 1000. / ms;
            lastFrame = n;
            if (!v->isValid())
                return;
            const auto *gpu = v->physicalDeviceProperties();
            const auto device = QString::fromUtf8(gpu->deviceName);
            const auto timing = viewportFps > 0
                                    ? QString("   ·   %1 ms").arg(1000. / viewportFps, 0, 'f', 1)
                                    : QString{};
            fps->setText(QString("Vulkan   ·   %1%2   |   %3 FPS%4    ")
                             .arg(device, gpu->deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU ? " (CPU)" : "")
                             .arg(viewportFps, 0, 'f', 1)
                             .arg(timing));
        });
        clock.start(500);
        if (!automation) {
            // Keep the counter live when stationary. Camera and brush input can
            // still request frames immediately, without rebuilding the surface.
            redraw.setTimerType(Qt::PreciseTimer);
            connect(&redraw, &QTimer::timeout, this, [this] {
                if (!v->isExposed() || !v->isValid())
                    return;
                const auto type = v->physicalDeviceProperties()->deviceType;
                const int interval = type == VK_PHYSICAL_DEVICE_TYPE_CPU ? 200 : 16;
                if (redraw.interval() != interval)
                    redraw.setInterval(interval);
                v->requestUpdate();
            });
            redraw.start(16);
        }
        sync();
    }
    void message(QString msg) {
        log->appendPlainText(msg);
        statusBar()->showMessage(msg, 5500);
    }
    void record(Scene old, QString label) {
        history.record(old, s, label);
        dirty = true;
        sync();
    }
    void sync() {
        busy = true;
        if (s.edit) {
            v->motionMode = v->celestialMode = v->atelierMode = v->strandsMode = v->identityMode =
                v->anatomyMode = v->sculptMode = false;
            v->topologyMode = v->drawing = false;
        }
        if (!v->topologyMode || s.selection.object < 0 || !s.active().visible)
            v->drawing = false;
        if (!v->drawing)
            v->corners = {};
        v->refresh();
        for (auto it = spaces.begin(); it != spaces.end(); ++it)
            it.value()->setChecked(it.key() == v->workspace());
        auto area = (v->bodyMode || v->motionMode || v->celestialMode || v->atelierMode ||
                     v->strandsMode || v->identityMode) &&
                            dockWidgetArea(properties) == Qt::RightDockWidgetArea
                        ? Qt::RightDockWidgetArea
                        : defaultCorner;
        if (corner(Qt::BottomRightCorner) != area)
            setCorner(Qt::BottomRightCorner, area);
        motionMode->setChecked(v->motionMode);
        motion->sync();
        const int sheet = tabs->indexOf(motion->sheet);
        const bool showSheet = v->motionMode && duration(s.motion) && motionReady(s);
        if (sheet >= 0 && tabs->isTabVisible(sheet) != showSheet) {
            tabs->setTabVisible(sheet, showSheet);
            if (showSheet)
                tabs->setCurrentIndex(sheet);
        }
        intelligence->sync();
        if (!v->faceReferences() && !v->hairReferences())
            portraitComparison = false;
        if ((v->faceReferences() || v->hairReferences()) && !portraitComparison) {
            auto *panel = v->hairReferences() ? hairRefs : faceRefs;
            if (guides->currentWidget() != panel) {
                if (guides->currentWidget() == comparison)
                    restoreComparison = !comparisonDock->isHidden();
                guides->setCurrentWidget(panel);
                comparisonDock->setWindowTitle(v->hairReferences() ? "Cabello · Referencias"
                                                                   : "Rostro · Referencias");
                if (!automation)
                    comparisonDock->show();
            }
            panel->sync();
        } else if (v->limb().active) {
            auto *panel = v->foot.active ? feet : hands;
            auto *upper = v->headNeck.active ? headNeck : torso;
            auto *reference = v->limb().upperBody ? upper->reference : panel->reference;
            if (guides->currentWidget() != reference) {
                if (guides->currentWidget() == comparison)
                    restoreComparison = !comparisonDock->isHidden();
                guides->setCurrentWidget(reference);
            }
            comparisonDock->setWindowTitle(QString(v->headNeck.active ? "Cabeza y cuello" :
                                               v->torso.active ? "Torso" : v->foot.active ? "Pies" : "Manos") +
                                           (v->limb().volume ? " · Volumen" : " · Referencia"));
            if (v->limb().upperBody) upper->sync();
            else panel->sync();
        } else if (guides->currentWidget() != comparison) {
            guides->setCurrentWidget(comparison);
            comparisonDock->setWindowTitle("Comparación");
            if (!restoreComparison)
                comparisonDock->hide();
        }
        if (comparingBody != v->bodyMode) {
            comparingBody = v->bodyMode;
            comparison->configure(false, true, false, comparingBody);
        } else
            comparison->schedule();
        celestialMode->setChecked(v->celestialMode);
        if (v->celestialMode)
            celestial->sync();
        atelierMode->setChecked(v->atelierMode);
        if (v->atelierMode)
            atelier->sync();
        strandsMode->setChecked(v->strandsMode);
        if (v->strandsMode)
            strands->sync();
        identityMode->setChecked(v->identityMode);
        if (v->identityMode)
            identity->sync();
        anatomyMode->setChecked(v->anatomyMode);
        if (v->anatomyMode && !v->limb().active)
            anatomy->sync();
        topologyMode->setChecked(v->topologyMode);
        if (v->topologyMode)
            topology->sync();
        sculpt->setChecked(v->sculptMode);
        inspector->setCurrentIndex(v->motionMode                        ? 8
                                   : v->celestialMode                   ? 7
                                   : v->atelierMode                     ? 6
                                   : v->strandsMode                     ? 5
                                   : v->identityMode                    ? 4
                                   : v->headNeck.active && !v->sculptMode ? 12
                                   : v->torso.active && !v->sculptMode ? 11
                                   : v->limb().active && !v->sculptMode ? (v->foot.active ? 10 : 9)
                                   : v->anatomyMode                     ? 3
                                   : v->topologyMode                    ? 2
                                   : v->sculptMode                      ? 1
                                                                        : 0);
        properties->setWindowTitle(
            v->motionMode      ? "Motion"
            : v->celestialMode ? "Celestial"
            : v->atelierMode   ? "Vestuario"
            : v->strandsMode   ? "Cabello"
            : v->identityMode  ? "Identidad"
            : v->headNeck.active ? (v->sculptMode ? "Cabeza · Pinceles" : "Cabeza y cuello")
            : v->torso.active ? (v->sculptMode ? "Torso · Pinceles" : "Torso · Anatomía")
            : v->foot.active   ? (v->sculptMode ? "Pies · Pinceles" : "Pies · Corrección")
            : v->limb().active ? (v->sculptMode ? "Manos · Pinceles" : "Manos · Corrección")
            : v->bodyMode      ? (v->sculptMode ? "Cuerpo · Pinceles" : "Cuerpo · Proporciones")
            : v->anatomyMode   ? "Anatomía"
            : v->topologyMode  ? "Topología"
            : v->sculptMode    ? "Pinceles"
                               : "Transformación");
        brushes->sync();
        setWindowTitle(
            QString("%1%2  —  Deylam Genesis  " GENESIS_VERSION)
                .arg(dirty ? "* " : "", path.isEmpty() ? "Sin título" : QFileInfo(path).fileName()));
        tree->clear();
        QMap<QString, QTreeWidgetItem *> roots;
        const int firstObject = v->isolatingHair() ? firstLock(s) - 1 : 0;
        const auto &displayed = v->display().meshes;
        int vertices = 0, faces = 0;
        for (int i = firstObject; i < displayed.size(); i++) {
            const auto &m = s.meshes.at(i);
            auto key = m.parent.isEmpty() ? QString("Escena") : m.parent;
            if (!roots.contains(key)) {
                auto *root = new QTreeWidgetItem(tree, {key.section('/', -1)});
                root->setData(0, Qt::UserRole, -1);
                root->setExpanded((key != "Vestuario" && key != "Identidad" && key != "Cabello") ||
                                  (s.selection.object > 0 && s.active().parent == key));
                roots[key] = root;
            }
            auto count = displayed.at(i).points.size();
            vertices += count;
            faces += displayed.at(i).faces.size();
            auto *node = new QTreeWidgetItem(roots[key], {m.name, QString::number(count)});
            node->setData(0, Qt::UserRole, i);
            if (!v->bodyMode)
                node->setCheckState(0, m.visible ? Qt::Checked : Qt::Unchecked);
            if (i == s.selection.object)
                tree->setCurrentItem(node);
        }
        timeline->clear();
        for (int i = 0; i < history.items.size(); i++)
            timeline->addItem((i < history.cursor ? "✓  " : "    ") + history.items[i].label);
        timeline->setCurrentRow(history.cursor - 1);
        bool has = s.selection.object >= 0;
        active->setText(has ? s.active().name : "Sin selección");
        Transform t = has ? s.active().transform : Transform{};
        for (int i = 0; i < 9; i++) {
            fields[i]->setEnabled(has && !s.edit);
            fields[i]->setValue((i < 3 ? t.position : i < 6 ? t.rotation : t.scale)[i % 3]);
        }
        grid->setChecked(s.grid);
        axes->setChecked(s.axes);
        quad->setChecked(v->limb().active ? v->limb().quad : s.quad);
        edit->setChecked(s.edit);
        mirror->setChecked(s.sym);
        guide->setChecked(s.guides);
        heads->setValue(s.divisions);
        style->setCurrentIndex(QStringList{"solid", "wire", "edges"}.indexOf(s.style));
        const auto objectCount = displayed.size() - firstObject;
        stats->setText(
            QString("   %1    ·    %2    |    %3 vértices    |    %4 caras    |    %5 seleccionados")
                .arg(v->motionMode      ? "Motion"
                     : v->celestialMode ? "Celestial"
                     : v->atelierMode   ? "Vestuario"
                     : v->isolatingHair() ? "Solo cabello"
                     : v->strandsMode   ? "Cabello"
                     : v->identityMode  ? "Identidad"
                     : v->headNeck.active ? "Cabeza y cuello"
                     : v->torso.active ? "Torso"
                     : v->foot.active   ? "Pies"
                     : v->limb().active ? "Manos"
                     : v->bodyMode      ? (v->sculptMode ? "Escultura corporal" : "Cuerpo")
                     : v->anatomyMode   ? "Anatomía"
                     : v->topologyMode  ? "Topología"
                     : v->sculptMode    ? "Escultura"
                     : s.edit           ? "Edición"
                                        : "Objeto")
                .arg(objectCount == 1 ? "1 objeto" : QString("%1 objetos").arg(objectCount))
                .arg(vertices)
                .arg(faces)
                .arg(s.selection.vertices.size()));
        syncRef();
        busy = false;
    }
    QString refKey() const { return (v->bodyMode ? bodyReferencePrefix(s) : QString{}) + key(); }
    QString key() const { return QStringList{"front", "side", "back", "top"}[side->currentIndex()]; }
    void syncRef() {
        auto r = s.refs.value(refKey());
        double vals[] = {r.opacity, r.scale, r.x, r.y};
        for (int i = 0; i < 4; i++) {
            QSignalBlocker block(ref[i]);
            ref[i]->setValue(vals[i]);
            ref[i]->setEnabled(!lock->isChecked() && !r.image.isNull());
        }
    }
    void generateReferences() {
        v->finish(false);
        motion->play(false);
        QNetworkAccessManager network;
        std::function<QImage()> capture;
        if (v->isExposed() && v->isValid() && v->supportsGrab())
            capture = [this] { return snap(); };
        ReferenceDialog dialog(this, s, path, v->workspace(), capture, network);
        if (dialog.exec() != QDialog::Accepted)
            return;
        const auto proposal = dialog.proposal();
        const auto view = proposal.view == "sheet" ? QString("front") : proposal.view;
        const auto old = s;
        try {
            workspace(proposal.target == "general" ? "preview" : proposal.target);
            applyReference(s, proposal.target, proposal.view, proposal.image, proposal.splitY,
                           proposal.splitX);
            execute(s, {{"command", "camera.set"}, {"view", view}});
            if (proposal.target == "face")
                v->faceOverlay = true;
            else if (proposal.target == "hair")
                v->hairOverlay = true;
            else {
                if (proposal.target == "body")
                    v->bodyOverlay = true;
                side->setCurrentIndex(sheetViews.indexOf(view));
                if (proposal.target == "general" && s.celestial.value("clean").toBool())
                    tabs->setCurrentWidget(intelligence);
                else
                    tabs->setCurrentIndex(0);
                studyDock->show();
            }
            record(old, "Aplicar referencias");
            message("Referencias aplicadas. Guarda el proyecto para conservarlas.");
        } catch (const std::exception &e) {
            s = old;
            sync();
            message(QString::fromUtf8(e.what()));
        }
    }
    QImage snap() {
        require(v->supportsGrab(), "Captura no disponible");
        auto img = v->grab();
        return img;
    }
    void openDocument(const Scene &next, QString file) {
        motion->play(false);
        v->leaveLimb();
        s = next;
        hands->project(file);
        feet->project(file);
        torso->project(file);
        headNeck->project(file);
        v->topologyMode = v->drawing = false;
        v->celestialMode = v->atelierMode = v->strandsMode = v->identityMode = v->anatomyMode =
            v->sculptMode = false;
        v->motionMode = duration(s.motion) > 0 && motionReady(s);
        v->showBones = false;
        v->trackedBone = -1;
        v->sculptRegion = "all";
        v->curvatureMap = v->reliefMap = false;
        v->armTest = v->legTest = 0;
        v->hideHair = v->bodyPose = v->bodyOverlay = v->faceOverlay = v->hairOverlay = false;
        v->hairOnly = false;
        v->hairXray = "off";
        v->xrayOpacity = 45;
        v->faceOpacity = v->hairOpacity = 38;
        history = {};
        path = file;
        dirty = false;
        v->missing.clear();
        sync();
    }
    Comparison compareLimb(auto *panel, bool show) {
        auto result = panel->compare(show);
        if (show) {
            comparisonDock->show();
            comparisonDock->raise();
        }
        return result;
    }
    J run(J j) {
        v->finish(false);
        auto c = j["command"].toString(), file = j["path"].toString();
        require(!c.isEmpty(), "Falta command");
        if (c == "workspace.set") {
            workspace(j["name"].toString());
            return {{"workspace", v->workspace()}};
        }
        if (v->bodyMode && !j.contains("body") && !j["head"].toBool() && !j["outfit"].toBool() &&
            j["region"] != "head" && c.startsWith("intelligence."))
            j["body"] = true;
        if (v->limb().active && (c == "camera.frame" || c == "camera.set")) {
            int index = QStringList{"front", "back", "side", "top"}.indexOf(j["view"].toString());
            v->focusLimb(index < 0 ? v->limb().angle : index);
            sync();
            return {};
        }
        if (c == "camera.frame") {
            s.frame(j.value("activeOnly").toBool(false));
            v->refresh(false);
            return {};
        }
        if (c == "intelligence.mode") {
            tabs->setCurrentWidget(j.value("enabled").toBool(true) ? static_cast<QWidget *>(intelligence)
                                                                   : tabs->widget(0));
            studyDock->show();
            studyDock->raise();
            return {};
        }
        if (c == "headNeck.compare")
            return compareLimb(headNeck, j.value("show").toBool(true)).report;
        if (c == "torso.compare")
            return compareLimb(torso, j.value("show").toBool(true)).report;
        if (c == "hands.compare" || c == "feet.compare")
            return compareLimb(c == "feet.compare" ? feet : hands, j.value("show").toBool(true)).report;
        if (c == "intelligence.compare") {
            if (automation || j.contains("outfit") || j.contains("motion"))
                return execute(s, j);
            showComparison();
            comparison->configure(false, true, j["head"].toBool(), j["body"].toBool());
            auto report = comparison->refresh();
            require(!report.empty(), "Revisa las tres referencias en Comparación");
            return report;
        }
        if (c == "intelligence.analyze") {
            auto report = execute(s, j);
            tabs->setCurrentWidget(intelligence);
            intelligence->report(report);
            return report;
        }
        if (c == "motion.mode") {
            require(!j.contains("strain") || j["strain"].isBool(), "strain requiere un booleano");
            require(!j.contains("contacts") || j["contacts"].isBool(), "contacts requiere un booleano");
            v->showContacts = j.value("contacts").toBool();
            v->showStrain = j.value("strain").toBool(false);
            v->showBones = j.value("bones").toBool(false);
            v->setMotion(j.value("enabled").toBool(true));
            return {};
        }
        if (c == "motion.play") {
            bool play = j.value("enabled").toBool(true);
            require(!play || (duration(s.motion) > 0 && motionReady(s)),
                    "Crea un clip antes de reproducir");
            if (play && !v->motionMode)
                v->setMotion(true);
            motion->play(play);
            return {};
        }
        if (c == "atlas.validate" && !automation && QApplication::activeModalWidget())
            return runAtlasJob(QApplication::activeModalWidget(), s, j);
        if (c == "atlas.validate" || c == "motion.footRig" || c == "motion.quality" || c == "motion.contacts" || c == "motion.stats" ||
            c == "motion.strain" || c == "motion.skeleton" || c == "motion.export")
            return execute(s, j);
        if (c == "motion.seek") {
            auto result = execute(s, j);
            if (!v->motionMode)
                v->setMotion(true);
            motion->play(false);
            motion->timeline();
            comparison->schedule();
            v->updatePose();
            return result;
        }
        if (c == "celestial.mode") {
            v->setCelestial(j.value("enabled").toBool(true));
            return {};
        }
        if (c == "atelier.mode") {
            v->setAtelier(j.value("enabled").toBool(true));
            return {};
        }
        if (c == "strands.mode") {
            const auto mode = j.value("hairXray").toString(v->hairXray);
            const int opacity = j.value("xrayOpacity").toInt(v->xrayOpacity);
            require((!j.contains("hairXray") || j.value("hairXray").isString()) &&
                        QStringList{"off", "character", "hair"}.contains(mode),
                    "Usa off, character o hair en hairXray");
            require(opacity >= 5 && opacity <= 95 &&
                        (!j.contains("xrayOpacity") || j.value("xrayOpacity").toInt(-1) == opacity),
                    "Opacidad entre 5 y 95");
            v->hairXray = mode;
            v->xrayOpacity = opacity;
            v->showGuide = j.value("guides").toBool(true);
            v->hairOnly = j.value("hairOnly").toBool(v->hairOnly);
            v->setStrands(j.value("enabled").toBool(true));
            return {};
        }
        if (c == "identity.mode") {
            v->setIdentity(j.value("enabled").toBool(true));
            return {};
        }
        if (c == "anatomy.mode") {
            v->setAnatomy(j.value("enabled").toBool(true));
            return {};
        }
        if (c == "topology.mode") {
            v->setTopology(j.value("enabled").toBool(true), j.value("draw").toBool(false));
            return {};
        }
        if (c == "sculpt.mode") {
            v->setSculpt(j.value("enabled").toBool(true));
            return {};
        }
        if (c == "view.capture")
            require(file.endsWith(".png", Qt::CaseInsensitive), "Usa .png");
        if (c == "project.save") {
            require(file.endsWith(".dgen"), "Usa .dgen");
            save(s, file, v->supportsGrab() ? snap() : QImage());
            path = file;
            dirty = false;
            sync();
            return {};
        }
        if (c == "project.open" || c == "project.new") {
            if (!automation && !discard())
                return {};
            openDocument(c == "project.open" ? load(file) : Scene{}, file);
            return s.stats();
        }
        if (c == "scene.export") {
            if (j.value("bodyOnly").toBool()) {
                require(!j["activeOnly"].toBool() && !j["wardrobeOnly"].toBool(),
                        "Elige una sola exportación");
                exportModel(bodyStudy(s), file);
            } else if (j.value("wardrobeOnly").toBool()) {
                require(!j.value("activeOnly").toBool() && !s.anatomy.outfit.empty() && currentMaster(s),
                        "Selecciona el vestuario completo de una base activa");
                Scene part = s;
                part.meshes = s.meshes.mid(wardrobeStart(s), wardrobeEnd(s) - wardrobeStart(s));
                exportModel(part, file);
            } else if (j.value("activeOnly").toBool()) {
                Scene part = s;
                part.meshes = {s.active()};
                exportModel(part, file);
            } else
                exportModel(s, file);
            return {};
        }
        if (c == "view.capture") {
            require(snap().save(file), "No se pudo guardar la captura");
            return {};
        }
        if (c == "history.undo" || c == "history.redo") {
            v->corners = {};
            history.step(s, c.endsWith("undo") ? -1 : 1);
            dirty = true;
            v->missing.clear();
            sync();
            return {};
        }
        Scene next = s;
        J result;
        if (c == "reference.load") {
            QString k = j["view"].toString();
            require(QStringList{"front", "side", "back", "top"}.contains(k), "Vista incorrecta");
            Reference r;
            r.anchor = s.cam.target;
            r.height = s.cam.span / 1.28f;
            require(r.image.load(file), "Imagen ilegible");
            if (v->bodyMode) {
                next.refs["body_" + k] = r;
                v->bodyOverlay = true;
            } else
                next.refs[k] = r;
            execute(next, {{"command", "camera.set"}, {"view", k}});
        } else if (c == "view.set") {
            next.quad = j["quad"].toBool(s.quad);
            next.guides = j["guides"].toBool(s.guides);
            next.grid = j["grid"].toBool(s.grid);
            next.style = j["style"].toString(s.style);
            require(QStringList{"wire", "solid", "edges"}.contains(next.style), "Estilo desconocido");
        } else if (c.startsWith("atlas.") && !automation && QApplication::activeModalWidget())
            result = runAtlasJob(QApplication::activeModalWidget(), next, j);
        else
            result = execute(next, j);
        if (c == "strands.diagnose" || c == "strands.compare" || c == "strands.coverage" ||
            ((c == "strands.fill" || c == "strands.fit" || c == "strands.anchor" ||
              c == "strands.hairline") &&
             (j["preview"].toBool() || result["changed"].toInt() == 0)))
            return result;
        if (c == "anatomy.handCheck" || c == "anatomy.handRepair" || c == "anatomy.footCheck" ||
            c == "anatomy.footRepair") {
            bool foot = c.startsWith("anatomy.foot");
            if (result["applied"].toBool()) {
                auto old = s;
                s = std::move(next);
                record(old, foot ? "Corregir cruces del pie" : "Corregir cruces de la mano");
            }
            if (!v->limb().upperBody && v->limb().active && v->foot.active == foot &&
                result["side"] == (v->limb().left ? "left" : "right") &&
                result["pose"] == (foot ? legTests.at(v->legTest) : armTests.at(v->armTest)))
                (foot ? feet : hands)->report(result, c.endsWith("Repair"));
            return result;
        }
        if ((c == "atlas.correct" || c == "atlas.fitRegion") && !result["applied"].toBool())
            return result;
        if (c == "anatomy.section")
            return result;
        if (c == "anatomy.volume") {
            if (result["applied"].toBool()) {
                auto old = s;
                s = std::move(next);
                record(old, "Anatomía volumétrica");
            }
            return result;
        }
        if (c == "anatomy.diagnose" || c == "anatomy.polish") {
            if (result["applied"].toBool()) {
                auto old = s;
                s = std::move(next);
                record(old, "Pulido anatómico");
            }
            if (v->headNeck.active) headNeck->report(result);
            else if (v->torso.active) torso->report(result);
            else anatomy->report(result);
            return result;
        }
        if (c == "intelligence.refine") {
            if (!result["applied"].toBool())
                return result;
            motion->play(false);
            if (v->bodyMode)
                v->bodyPose = result["after"].toObject()["posed"].toBool();
            else
                v->motionMode = result["after"].toObject()["posed"].toBool();
            v->showBones = false;
        }
        auto old = s;
        if (c == "anatomy.create" || c == "anatomy.bind" || c == "atlas.build") {
            next.edit = false;
            v->sculptMode = v->drawing = v->topologyMode = false;
            v->anatomyMode = true;
            v->motionMode = v->celestialMode = v->atelierMode = v->strandsMode = v->identityMode = false;
            v->corners = {};
        }
        if (c == "identity.create") {
            v->motionMode = v->celestialMode = v->atelierMode = v->strandsMode = false;
            v->identityMode = true;
            v->anatomyMode = v->sculptMode = v->drawing = v->topologyMode = false;
        }
        if (c == "strands.create") {
            v->motionMode = v->celestialMode = v->atelierMode = false;
            v->strandsMode = true;
            v->showGuide = !automation;
            v->identityMode = v->anatomyMode = v->sculptMode = v->drawing = v->topologyMode = false;
        }
        if (c == "atelier.create") {
            v->motionMode = v->celestialMode = false;
            v->atelierMode = true;
            v->strandsMode = v->identityMode = v->anatomyMode = v->sculptMode = v->drawing =
                v->topologyMode = false;
        }
        if (s.selection.object != next.selection.object || c.startsWith("topology.") ||
            c == "object.set" || c == "sculpt.dab")
            v->corners = {};
        s = next;
        v->missing.clear();
        for (auto i : result.value("unmatched").toArray())
            v->missing.insert(i.toInt());
        if (c == "intelligence.fit" || c == "intelligence.load")
            tabs->setCurrentWidget(intelligence);
        if (c == "intelligence.fit") {
            v->motionMode = !v->bodyMode && j["pose"].toBool();
            if (v->bodyMode)
                v->bodyPose = j["pose"].toBool();
            v->showBones = false;
            v->celestialMode = v->atelierMode = v->strandsMode = v->identityMode = v->anatomyMode =
                v->sculptMode = v->drawing = v->topologyMode = false;
            if (v->bodyMode)
                v->anatomyMode = true;
            v->corners = {};
        }
        if (c == "motion.create" || c == "motion.import") {
            execute(s, {{"command", "celestial.frame"}, {"region", "full"}});
            s.edit = false;
            v->motionMode = true;
            v->celestialMode = v->atelierMode = v->strandsMode = v->identityMode = v->anatomyMode =
                v->sculptMode = v->drawing = v->topologyMode = false;
            v->corners = {};
        }
        if (c == "celestial.apply") {
            v->motionMode = false;
            v->celestialMode = true;
            v->atelierMode = v->strandsMode = v->identityMode = v->anatomyMode = v->sculptMode =
                v->drawing = v->topologyMode = false;
            v->corners = {};
            s.edit = false;
        }
        if (c == "celestial.frame")
            v->followLimb(j["region"].toString());
        if (c == "celestial.frame" || c == "celestial.stats" || c == "atelier.frame" ||
            c == "atelier.stats" || c == "strands.frame" || c == "strands.stats" ||
            c == "identity.stats" || c == "identity.frame" || c == "anatomy.stats" ||
            c == "camera.set" || c == "scene.select" || c == "scene.stats" || c == "mesh.validate" ||
            c == "topology.stats" || c == "view.set" ||
            ((c == "sculpt.dab" || c == "anatomy.sculpt") && result.value("modified").toInt() == 0))
            sync();
        else
            record(old, c);
        if (c == "intelligence.fit")
            intelligence->report(result);
        if (result.contains("warning"))
            message(result["warning"].toString());
        if (!v->missing.empty())
            message(QString("%1 vértices sin pareja simétrica").arg(v->missing.size()));
        return result;
    }
    bool dispatch(J j, bool verbose = false) {
        try {
            auto r = run(j);
            r["ok"] = true;
            auto text = QString::fromUtf8(QJsonDocument(r).toJson(QJsonDocument::Compact));
            if (verbose || automation)
                log->appendPlainText(text);
            if (automation)
                QTextStream(stdout) << text << Qt::endl;
            return true;
        } catch (std::exception &e) {
            auto text = QString::fromUtf8(
                QJsonDocument(J{{"ok", false}, {"error", e.what()}}).toJson(QJsonDocument::Compact));
            message(text);
            if (automation)
                QTextStream(stderr) << text << Qt::endl;
            return false;
        }
    }
    bool discard() {
        v->finish(false);
        if (!dirty)
            return true;
        auto b = QMessageBox::question(this, "Proyecto modificado", "¿Guardar los cambios?",
                                       QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        return b == QMessageBox::Discard || (b == QMessageBox::Save && write());
    }
    bool write(bool as = false) {
        QString f = path;
        if (f.isEmpty() || as)
            f = QFileDialog::getSaveFileName(this, "Guardar proyecto", path, "Genesis (*.dgen)");
        if (f.isEmpty())
            return false;
        if (!f.endsWith(".dgen"))
            f += ".dgen";
        return dispatch({{"command", "project.save"}, {"path", f}});
    }
    void closeEvent(QCloseEvent *e) override {
        if (!automation && !discard()) {
            e->ignore();
            return;
        }
        if (!automation) {
            setCorner(Qt::BottomRightCorner, defaultCorner);
            settings.setValue("geometry", saveGeometry());
            settings.setValue("layout", saveState());
            settings.setValue("grid", s.grid);
            settings.setValue("style", s.style);
        }
        e->accept();
    }
    QMenu *windows;
    void buildMenus() {
        auto *file = menuBar()->addMenu("Archivo");
        auto *modify = menuBar()->addMenu("Editar");
        auto *view = menuBar()->addMenu("Vista");
        auto *mesh = menuBar()->addMenu("Malla");
        auto *tools = menuBar()->addMenu("Herramientas");
        windows = menuBar()->addMenu("Ventana");
        auto *help = menuBar()->addMenu("Ayuda");
        auto *bar = addToolBar("Principal");
        bar->setObjectName("main");
        bar->setMovable(false);
        auto *brand = new QLabel("Deylam Genesis");
        brand->setObjectName("brand");
        auto *logo = new QLabel;
        logo->setPixmap(windowIcon().pixmap(26));
        bar->addWidget(logo);
        bar->addWidget(brand);
        auto *menu = menuBar()->addMenu("Espacios");
        for (auto [id, title] :
             std::initializer_list<std::pair<QString, QString>>{{"body", "Cuerpo"},
                                                                {"torso", "Torso"},
                                                                {"headNeck", "Cabeza y cuello"},
                                                                {"hands", "Manos"},
                                                                {"feet", "Pies"},
                                                                {"face", "Rostro"},
                                                                {"hair", "Cabello"},
                                                                {"expression", "Expresión"},
                                                                {"outfit", "Vestuario"},
                                                                {"material", "Material"},
                                                                {"rig", "Rig"},
                                                                {"animation", "Animación"},
                                                                {"preview", "Vista final"}}) {
            auto *action = menu->addAction(title, [this, id] {
                if (!dispatch({{"command", "workspace.set"}, {"name", id}}))
                    sync();
                v->requestActivate();
            });
            action->setCheckable(true);
            action->setObjectName("workspace_" + id);
            spaces[id] = action;
            bar->addAction(action);
        }
        bar->addSeparator();
        file->addAction("Nuevo", QKeySequence::New, [this] { dispatch({{"command", "project.new"}}); });
        file->addAction("Abrir…", QKeySequence::Open, [this] {
            auto f = QFileDialog::getOpenFileName(this, "Abrir", {}, "Genesis (*.dgen)");
            if (!f.isEmpty())
                dispatch({{"command", "project.open"}, {"path", f}});
        });
        file->addAction("Guardar", QKeySequence::Save, [this] { write(); });
        file->addAction("Guardar como…", QKeySequence::SaveAs, [this] { write(true); });
        bar->addAction(file->addAction("Importar", QKeySequence("Ctrl+I"), [this] {
            auto f = QFileDialog::getOpenFileName(this, "Importar geometría estática", {},
                                                  "Modelos (*.obj *.fbx *.glb *.gltf)");
            if (!f.isEmpty())
                dispatch({{"command", "scene.import"}, {"path", f}});
        }));
        auto exportTo = [this](bool activeOnly, bool wardrobeOnly = false, bool bodyOnly = false) {
            QString filter;
            auto f = QFileDialog::getSaveFileName(this, "Exportar geometría", {},
                                                  "GLB (*.glb);;OBJ (*.obj)", &filter);
            if (!f.isEmpty()) {
                if (QFileInfo(f).suffix().isEmpty())
                    f += filter.startsWith("GLB") ? ".glb" : ".obj";
                dispatch({{"command", "scene.export"},
                          {"path", f},
                          {"activeOnly", activeOnly},
                          {"bodyOnly", bodyOnly},
                          {"wardrobeOnly", wardrobeOnly}});
            }
        };
        file->addAction("Exportar escena…", QKeySequence("Ctrl+E"), [exportTo] { exportTo(false); });
        file->addAction("Exportar pieza activa…", [exportTo] { exportTo(true); });
        file->addAction("Exportar cuerpo base…", [exportTo] { exportTo(false, false, true); });
        file->addAction("Exportar vestuario…", [exportTo] { exportTo(false, true); });
        file->addAction("Capturar PNG…", [this] {
            auto f = QFileDialog::getSaveFileName(this, "Capturar", {}, "PNG (*.png)");
            if (!f.isEmpty())
                dispatch({{"command", "view.capture"}, {"path", f}});
        });
        file->addAction("Salir", QKeySequence::Quit, [this] { close(); });
        modify->addAction("Deshacer", QKeySequence::Undo,
                          [this] { dispatch({{"command", "history.undo"}}); });
        modify->addAction("Rehacer", QKeySequence("Ctrl+Shift+Z"),
                          [this] { dispatch({{"command", "history.redo"}}); });
        auto toggle = [this](bool *value) {
            return [this, value] {
                if (!busy) {
                    v->finish(false);
                    *value = !*value;
                    sync();
                    v->requestActivate();
                }
            };
        };
        edit = modify->addAction("Editar vértices", [this] {
            v->finish(false);
            if (s.selection.object >= 0)
                s.edit = !s.edit;
            sync();
            v->requestActivate();
        });
        edit->setCheckable(true);
        bar->addAction(edit);
        sculpt = tools->addAction("Esculpir", [this] {
            v->setSculpt(!v->sculptMode);
            properties->show();
            properties->raise();
            v->requestActivate();
        });
        sculpt->setToolTip("Esculpir (B)");
        sculpt->setCheckable(true);
        bar->addAction(sculpt);
        topologyMode = tools->addAction("Topología", [this] {
            v->setTopology(!v->topologyMode);
            properties->show();
            properties->raise();
            v->requestActivate();
        });
        topologyMode->setToolTip("Topología (T)");
        topologyMode->setCheckable(true);
        bar->addAction(topologyMode);
        anatomyMode = tools->addAction("Anatomía", [this] {
            v->setAnatomy(!v->anatomyMode);
            properties->show();
            properties->raise();
            v->requestActivate();
        });
        anatomyMode->setToolTip("Anatomía (A)");
        anatomyMode->setCheckable(true);
        identityMode = tools->addAction("Identidad", [this] {
            v->setIdentity(!v->identityMode);
            properties->show();
            properties->raise();
            v->requestActivate();
        });
        identityMode->setToolTip("Identidad (I)");
        identityMode->setCheckable(true);
        strandsMode = tools->addAction("Cabello", [this] {
            v->setStrands(!v->strandsMode);
            properties->show();
            properties->raise();
            v->requestActivate();
        });
        strandsMode->setToolTip("Cabello (H)");
        strandsMode->setCheckable(true);
        atelierMode = tools->addAction("Vestuario", [this] {
            v->setAtelier(!v->atelierMode);
            properties->show();
            properties->raise();
            v->requestActivate();
        });
        atelierMode->setToolTip("Vestuario (V)");
        atelierMode->setCheckable(true);
        celestialMode = tools->addAction("Celestial", [this] {
            v->setCelestial(!v->celestialMode);
            properties->show();
            properties->raise();
            v->requestActivate();
        });
        celestialMode->setToolTip("Materiales y sombreado anime (C)");
        celestialMode->setCheckable(true);
        motionMode = tools->addAction("Motion", [this] {
            v->setMotion(!v->motionMode);
            properties->show();
            properties->raise();
            v->requestActivate();
        });
        motionMode->setToolTip("Esqueleto y animación (M)");
        motionMode->setCheckable(true);
        QStringList labels = {"Frontal", "Lateral", "Trasera", "Superior", "Perspectiva"};
        int idx = 0;
        for (QString side : QStringList{"front", "side", "back", "top", "orbit"})
            view->addAction(labels[idx++],
                            [this, side] { dispatch({{"command", "camera.set"}, {"view", side}}); });
        quad = view->addAction(
            "4 vistas", [this, toggle] { toggle(v->limb().active ? &v->limb().quad : &s.quad)(); });
        quad->setCheckable(true);
        bar->addAction(quad);
        grid = view->addAction("Cuadrícula", toggle(&s.grid));
        grid->setCheckable(true);
        axes = view->addAction("Ejes", toggle(&s.axes));
        axes->setCheckable(true);
        bar->addAction(view->addAction("Encuadrar", QKeySequence("F"), [this] {
            if (v->limb().active) {
                v->focusLimb(v->limb().angle);
                quad->setChecked(false);
                return;
            }
            s.frame(v->topologyMode && s.selection.object >= 0);
            v->refresh(false);
        }));
        style->addItems({"Sólido", "Alambre", "Con aristas"});
        bar->addWidget(style);
        bar->addWidget(lineMenu(*v, this, [this](J j) { return dispatch(j); }));
        connect(style, &QComboBox::currentIndexChanged, this, [this](int i) {
            if (!busy && i >= 0) {
                s.style = QStringList{"solid", "wire", "edges"}[i];
                v->refresh();
            }
        });
        auto *add = new QToolButton;
        add->setText("+ Añadir");
        add->setMenu(mesh);
        add->setPopupMode(QToolButton::InstantPopup);
        bar->addWidget(add);
        idx = 0;
        for (QString type : QStringList{"cube", "plane", "sphere", "cylinder"})
            mesh->addAction(QStringList{"Cubo", "Plano", "Esfera", "Cilindro"}[idx++],
                            [this, type] { dispatch({{"command", "mesh.create"}, {"type", type}}); });
        mesh->addAction("Esfera de escultura", [this] {
            if (dispatch({{"command", "mesh.create"}, {"type", "sculpt_sphere"}})) {
                v->setSculpt(true);
                properties->show();
                v->requestActivate();
            }
        });
        tools->addAction("Anatomía · 31 zonas…", [this] {
            openAtlas(this, s, path, [this](J j) { return run(j); });
        });
        tools->addAction("Generar referencias…", QKeySequence("Ctrl+Shift+G"),
                         [this] { generateReferences(); });
        tools->addAction("IA multivista", QKeySequence("Ctrl+Shift+I"),
                         [this] { dispatch({{"command", "intelligence.mode"}}); });
        tools->addAction("Recalcular normales y validar", [this] {
            tabs->setCurrentIndex(1);
            dispatch({{"command", "mesh.validate"}}, true);
        });
        auto *left = new QToolBar("Transformación");
        left->setObjectName("tools");
        left->setMovable(false);
        addToolBar(Qt::LeftToolBarArea, left);
        idx = 0;
        for (QString op : QStringList{"G", "R", "S"}) {
            auto name = QStringList{"Mover", "Rotar", "Escalar"}[idx] + " (" + op + ")";
            auto *a = tools->addAction(name, [this, op] {
                v->requestActivate();
                v->begin(op);
            });
            QString shape = QStringList{
                "M12 2V22M2 12H22M9 5L12 2 15 5M9 19L12 22 15 19M5 9L2 12 5 15M19 9L22 12 19 15",
                "M20 10A8 8 0 1 0 19 17M20 4V10H14", "M4 14V20H10M14 4H20V10M4 20L20 4"}[idx++];
            QPixmap pix(48, 48);
            pix.fill(Qt::transparent);
            QPainter p(&pix);
            QSvgRenderer icon(
                QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><path fill='none' "
                        "stroke='#cebaff' stroke-width='1.7' d='%1'/></svg>")
                    .arg(shape)
                    .toUtf8());
            icon.render(&p);
            p.end();
            a->setIcon(QIcon(pix));
            left->addAction(a);
        }
        help->addAction("Controles", [this] {
            QMessageBox::information(
                this, "Deylam Genesis " GENESIS_VERSION,
                "V para vestuario · H para cabello · I para identidad · A para anatomía · T para "
                "topología · B para "
                "esculpir · Shift "
                "suaviza · Ctrl invierte · "
                "Alt + clic cambia "
                "de pieza\nCentro "
                "para orbitar · Shift + centro para desplazar · Rueda para acercar\nTab para "
                "editar · Shift + clic para sumar vértices\nG mover · R rotar · S escalar · X/Y/Z "
                "restringir · Esc cancelar\nTeclado numérico 1/3/7 vistas · Ctrl + 1 trasera · 5 "
                "proyección · Punto enfocar\nImportación estática sin rig ni texturas.");
        });
    }
    void buildPanels() {
        auto dock = [this](QString title, QWidget *body, Qt::DockWidgetArea area) {
            auto *d = new QDockWidget(title, this);
            d->setObjectName(title);
            body->setObjectName("panel");
            d->setWidget(body);
            addDockWidget(area, d);
            windows->addAction(d->toggleViewAction());
            return d;
        };
        tree->setHeaderHidden(true);
        tree->setColumnCount(2);
        tree->setColumnWidth(0, 158);
        tree->setColumnWidth(1, 76);
        tree->setMinimumWidth(260);
        tree->setIndentation(13);
        dock("Escena", tree, Qt::RightDockWidgetArea);
        connect(tree, &QTreeWidget::itemSelectionChanged, this, [this] {
            if (busy || !tree->currentItem())
                return;
            if (!v->tool.isEmpty()) {
                QTimer::singleShot(0, this, [this] { v->finish(false); });
                return;
            }
            int id = tree->currentItem()->data(0, Qt::UserRole).toInt();
            if (id < 0 || id >= s.meshes.size())
                return;
            v->corners = {};
            v->drawing = false;
            s.selection = {id, {}};
            v->missing.clear();
            QTimer::singleShot(0, this, [this] { sync(); });
        });
        connect(tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *node, int) {
            if (busy)
                return;
            if (!v->tool.isEmpty()) {
                QTimer::singleShot(0, this, [this] { v->finish(false); });
                return;
            }
            int i = node->data(0, Qt::UserRole).toInt();
            if (i < 0)
                return;
            auto old = s;
            s.meshes[i].visible = node->checkState(0) == Qt::Checked;
            history.record(old, s, "Visibilidad");
            dirty = true;
            QTimer::singleShot(0, this, [this] { sync(); });
        });
        auto *panel = new QWidget;
        auto *layout = new QVBoxLayout(panel);
        layout->addWidget(active);
        auto *g = new QGridLayout;
        layout->addLayout(g);
        auto spin = [](int decimals = 3) {
            auto *b = new QDoubleSpinBox;
            b->setDecimals(decimals);
            b->setRange(-10000, 10000);
            b->setSingleStep(.01);
            b->setButtonSymbols(QAbstractSpinBox::NoButtons);
            b->setMaximumWidth(93);
            b->setMinimumWidth(54);
            return b;
        };
        for (int i = 0; i < 3; i++) {
            auto *l = new QLabel(QString("XYZ")[i]);
            l->setStyleSheet("color:" + QStringList{"#fd939e", "#72d7aa", "#8fb5ff"}[i]);
            g->addWidget(l, 0, i + 1);
            g->addWidget(new QLabel(QStringList{"Pos.", "Rot.", "Esc."}[i]), i + 1, 0);
        }
        for (int i = 0; i < 9; i++) {
            auto *b = fields[i] = spin(4);
            g->addWidget(b, i / 3 + 1, i % 3 + 1);
            connect(b, &QDoubleSpinBox::editingFinished, this, [this, i, b] {
                if (busy || s.selection.object < 0)
                    return;
                auto t = s.active().transform;
                V x = i < 3 ? t.position : i < 6 ? t.rotation : t.scale;
                if (qAbs(x[i % 3] - b->value()) < .00005)
                    return;
                x[i % 3] = b->value();
                if (!dispatch({{"command", "object.set"},
                               {QStringList{"position", "rotation", "scale"}[i / 3], arr(x)}}))
                    sync();
            });
        }
        layout->addWidget(mirror);
        connect(mirror, &QCheckBox::clicked, this, [this](bool b) { s.sym = b; });
        auto *hint = new QLabel("Desplazar vértices · XYZ");
        hint->setObjectName("sub");
        layout->addWidget(hint);
        auto *row = new QHBoxLayout;
        layout->addLayout(row);
        for (auto &b : offset) {
            b = spin(4);
            row->addWidget(b);
        }
        auto *apply = new QPushButton("Aplicar desplazamiento");
        layout->addWidget(apply);
        connect(apply, &QPushButton::clicked, this, [this] {
            dispatch({{"command", "mesh.move_vertices"},
                      {"offset", A{offset[0]->value(), offset[1]->value(), offset[2]->value()}}});
        });
        layout->addStretch();
        brushes = new BrushPanel(*v);
        inspector->addWidget(panel);
        inspector->addWidget(brushes);
        topology = new TopologyPanel(*v, [this](J j) {
            bool result = dispatch(j);
            if (result) {
                v->setTopology(true);
                v->requestActivate();
            }
            return result;
        });
        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidget(topology);
        inspector->addWidget(scroll);
        anatomy = new AnatomyPanel(*v, [this](J j) { return dispatch(j); });
        auto *bodyScroll = new QScrollArea;
        bodyScroll->setWidgetResizable(true);
        bodyScroll->setFrameShape(QFrame::NoFrame);
        bodyScroll->setWidget(anatomy);
        inspector->addWidget(bodyScroll);
        identity = new IdentityPanel(*v, [this](J j) { return dispatch(j); });
        auto *faceScroll = new QScrollArea;
        faceScroll->setWidgetResizable(true);
        faceScroll->setFrameShape(QFrame::NoFrame);
        faceScroll->setWidget(identity);
        inspector->addWidget(faceScroll);
        strands = new StrandPanel(*v, [this](J j) { return dispatch(j); });
        auto *hairScroll = new QScrollArea;
        hairScroll->setWidgetResizable(true);
        hairScroll->setFrameShape(QFrame::NoFrame);
        hairScroll->setWidget(strands);
        inspector->addWidget(hairScroll);
        atelier = new AtelierPanel(*v, [this](J j) { return dispatch(j); });
        auto *outfitScroll = new QScrollArea;
        outfitScroll->setWidgetResizable(true);
        outfitScroll->setFrameShape(QFrame::NoFrame);
        outfitScroll->setWidget(atelier);
        inspector->addWidget(outfitScroll);
        celestial = new CelestialPanel(*v, [this](J j) { return dispatch(j); });
        auto *lightScroll = new QScrollArea;
        lightScroll->setWidgetResizable(true);
        lightScroll->setFrameShape(QFrame::NoFrame);
        lightScroll->setWidget(celestial);
        inspector->addWidget(lightScroll);
        motion = new MotionPanel(*v, [this](J j) { return dispatch(j); });
        auto *motionScroll = new QScrollArea;
        motionScroll->setWidgetResizable(true);
        motionScroll->setFrameShape(QFrame::NoFrame);
        motionScroll->setWidget(motion);
        inspector->addWidget(motionScroll);
        hands = new LimbPanel(*v, [this](J j) { return dispatch(j); });
        auto *handScroll = new QScrollArea;
        handScroll->setWidgetResizable(true);
        handScroll->setFrameShape(QFrame::NoFrame);
        handScroll->setWidget(hands);
        inspector->addWidget(handScroll);
        feet = new LimbPanel(*v, [this](J j) { return dispatch(j); }, true);
        auto *footScroll = new QScrollArea;
        footScroll->setWidgetResizable(true);
        footScroll->setFrameShape(QFrame::NoFrame);
        footScroll->setWidget(feet);
        inspector->addWidget(footScroll);
        auto addUpperPanel = [this](bool head) {
            auto *panel = new TorsoPanel(*v, [this](J j) { return dispatch(j); }, head);
            auto *scroll = new QScrollArea;
            scroll->setWidgetResizable(true);
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setWidget(panel);
            inspector->addWidget(scroll);
            return panel;
        };
        torso = addUpperPanel(false);
        headNeck = addUpperPanel(true);
        properties = dock("Transformación", inspector, Qt::RightDockWidgetArea);
        auto *refs = new QWidget;
        auto *gridLayout = new QGridLayout(refs);
        side->addItems({"Frontal", "Lateral", "Trasera", "Superior"});
        gridLayout->addWidget(side, 0, 0);
        auto *load = new QPushButton("Cargar imagen…");
        gridLayout->addWidget(load, 1, 0);
        connect(load, &QPushButton::clicked, this, [this] {
            auto f = QFileDialog::getOpenFileName(this, "Referencia", {}, "Imagen (*.png *.jpg *.jpeg)");
            if (!f.isEmpty())
                dispatch({{"command", "reference.load"}, {"view", key()}, {"path", f}});
        });
        connect(side, &QComboBox::activated, this,
                [this] { dispatch({{"command", "camera.set"}, {"view", key()}}); });
        for (int i = 0; i < 4; i++) {
            auto *b = ref[i] = spin(2);
            b->setButtonSymbols(QAbstractSpinBox::UpDownArrows);
            b->setRange(i == 0 ? 0 : i == 1 ? .01 : -5, i == 0 ? 1 : 5);
            gridLayout->addWidget(new QLabel(QStringList{"Opacidad", "Escala", "Pos. X", "Pos. Y"}[i]),
                                  i % 2, 1 + 2 * (i / 2));
            gridLayout->addWidget(b, i % 2, 2 + 2 * (i / 2));
            b->setKeyboardTracking(false);
            connect(b, &QDoubleSpinBox::valueChanged, this, [this, i](double val) {
                if (busy || !s.refs.contains(refKey()))
                    return;
                auto old = s;
                auto &r = s.refs[refKey()];
                float *values[] = {&r.opacity, &r.scale, &r.x, &r.y};
                *values[i] = val;
                record(old, "Ajustar referencia");
            });
        }
        gridLayout->addWidget(lock, 0, 5);
        connect(lock, &QCheckBox::clicked, this, [this] { syncRef(); });
        gridLayout->addWidget(guide, 1, 5);
        heads->setRange(2, 16);
        heads->setSuffix(" cabezas");
        gridLayout->addWidget(heads, 1, 6);
        auto *generate = new QPushButton("Generar referencias…");
        generate->setToolTip("GPT-Image-2.6 Sunburst · Ctrl+Shift+G");
        connect(generate, &QPushButton::clicked, this, [this] { generateReferences(); });
        gridLayout->addWidget(generate, 0, 7, 2, 1, Qt::AlignLeft);
        gridLayout->setColumnStretch(7, 1);
        connect(guide, &QCheckBox::clicked, this, [this](bool b) {
            s.guides = b;
            v->refresh(false);
        });
        connect(heads, &QSpinBox::valueChanged, this, [this](int x) {
            if (!busy) {
                s.divisions = x;
                v->refresh(false);
            }
        });
        tabs->addTab(refs, "Referencias");
        auto *console = new QWidget;
        auto *box = new QVBoxLayout(console);
        box->addWidget(log);
        log->setReadOnly(true);
        log->setMaximumBlockCount(500);
        box->addWidget(input);
        input->setPlaceholderText(R"({"command":"scene.stats"})");
        connect(input, &QLineEdit::returnPressed, this, [this] {
            auto j = QJsonDocument::fromJson(input->text().toUtf8());
            if (!j.isObject()) {
                message("Se requiere un objeto JSON");
                return;
            }
            if (dispatch(j.object(), true))
                input->clear();
        });
        tabs->addTab(console, "Consola");
        tabs->addTab(timeline, "Historial");
        intelligence = new IntelligencePanel(*v, [this](J j) { return dispatch(j, true); });
        tabs->addTab(intelligence, "IA multivista");
        tabs->setTabVisible(tabs->addTab(motion->sheet, "Línea de tiempo"), false);
        connect(tabs, &QTabWidget::currentChanged, this, [this] {
            v->comparePlates = tabs->currentWidget() == intelligence;
            v->refresh(false);
        });
        auto *d = studyDock = dock("Estudio", tabs, Qt::BottomDockWidgetArea);
        comparison = new ComparisonPanel(*v, [this](J j) { return run(j); });
        guides->addWidget(comparison);
        faceRefs = new PortraitReferences(*v, [this](J j) { return dispatch(j); });
        guides->addWidget(faceRefs);
        hairRefs = new PortraitReferences(*v, [this](J j) { return dispatch(j); }, true);
        guides->addWidget(hairRefs);
        guides->addWidget(hands->reference);
        guides->addWidget(feet->reference);
        guides->addWidget(torso->reference);
        guides->addWidget(headNeck->reference);
        comparisonDock = dock("Comparación", guides, Qt::LeftDockWidgetArea);
        comparisonDock->hide();
        resizeDocks({d}, {175}, Qt::Vertical);
    }
};
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Deylam Genesis");
    app.setOrganizationName("Deylam");
    app.setApplicationVersion(GENESIS_VERSION);
    app.setStyle("Fusion");
    QFile css(":/assets/theme.qss");
    if (!css.open(QFile::ReadOnly))
        return 1;
    app.setStyleSheet(css.readAll());
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"live-mcp", "Vista en vivo para una sesión MCP", "carpeta"});
    parser.addOption({"replay", "Reproducir una secuencia de diseño", "archivo"});
    parser.addOption({"script", "Secuencia JSON", "archivo"});
    parser.addOption({"benchmark", "Medir durante 5 segundos"});
    parser.addOption({"quit", "Cerrar al completar"});
    parser.addPositionalArgument("archivo", "Proyecto o modelo", "[archivo]");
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
        Studio w(instance, batch);
        std::unique_ptr<EditorServer> endpoint;
        if (!batch && !parser.isSet("script")) {
            QDir projects(app.applicationDirPath() + "/../../projects");
            require(projects.mkpath("."), "No se pudo crear la carpeta de proyectos");
            const auto root = projects.canonicalPath();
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
        w.show();
        if (parser.isSet("benchmark")) {
            w.centralWidget()->setFixedSize(1920, 1080);
            w.adjustSize();
        }
        A jobs;
        if (!parser.positionalArguments().empty()) {
            auto path = parser.positionalArguments().first();
            jobs.append(J{{"command", path.endsWith(".dgen") ? "project.open" : "scene.import"},
                          {"path", path}});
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
                    if (batch)
                        app.exit(1);
                    return;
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
        qCritical("%s", e.what());
        return 1;
    }
}
