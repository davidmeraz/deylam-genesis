#include "project/formats.h"
#include "studio/studio.h"
namespace deylam {
McpHandler Studio::editorEndpoint(QString root) {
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
                {"armsSide", v->arms.left ? "left" : "right"},
                {"workspace", objects ? "objects" : v->workspace()},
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
    hooks.read = [this](QString) {
        require(idle(), "Termina la operación en curso en el editor");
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
    hooks.compareArms = [this](bool show) { return compareLimb(arms, show); };
    hooks.compareLegs = [this](bool show) { return compareLimb(legs, show); };
    hooks.capture = [this] {
        require(v->isExposed() && v->isValid(), "El visor debe estar visible");
        return snap();
    };
    hooks.commit = [this](const Scene &next, QString name, J args) {
        reveal(); // Work from outside is always seen
        if (name == "genesis_compare") {
            showComparison();
            // The window repeats the pose of the report.
            comparison->configure(args.value("outfit").toBool(),
                                  args.value("tpose").toBool()        ? "tpose"
                                  : args.value("motion").toBool(true) ? "frame"
                                                                      : "rest",
                                  args.value("head").toBool(), args.value("body").toBool());
            return;
        }
        if (name == "genesis_open") {
            require(!(isObjectProject(next) == objects ? dirty : parked.dirty),
                    "Hay cambios sin guardar en el proyecto de destino");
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
            } else if (v->limb().reach) {
                auto &part = v->limb();
                const auto prefix = part.zone().name();
                if (args.contains("armsSide"))
                    part.left = args["armsSide"] == "left";
                if (args.contains(prefix + "View"))
                    v->focusLimb(part.names().indexOf(args[prefix + "View"].toString()));
                if (args.contains(prefix + "Overlay"))
                    part.overlay = args[prefix + "Overlay"].toBool();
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
            if (!isVisible()) {
                openHub();
                return QByteArray("ok");
            }
            if (isMinimized())
                showNormal();
            raise();
            activateWindow();
            return QByteArray("ok");
        }
        return tools(line);
    };
}
J Studio::run(J j) {
    v->finish(false);
    auto c = j["command"].toString(), file = j.value("path").toString();
    require(!c.isEmpty(), "Falta command");
    if (c == "workspace.set") {
        workspace(j["name"].toString());
        return {{"workspace", objects ? "objects" : v->workspace()}};
    }
    const auto objectFile = [](const QJsonValue &entry) {
        const auto suffix = QFileInfo(entry.toString()).suffix().toLower();
        return suffix == "dgo" || suffix == "dgx";
    };
    const bool nativeImport = c == "scene.import" &&
        (objectFile(file) || std::ranges::any_of(j.value("paths").toArray(), objectFile));
    // Importing into a blank character document still allows a custom body
    // to be bound. Never append primitives or props to a linked character.
    if (!objects && (c == "mesh.create" || c == "staff.create" || c == "potion.create" ||
                     (c == "scene.import" && (nativeImport || !s.anatomy.profile.isEmpty()))))
        switchEditor(true);
    if (objects && (c == "anatomy.create" || c == "atlas.build" || c == "identity.create" ||
                    c == "motion.mode" || c == "identity.mode" || c == "strands.mode" ||
                    c == "atelier.mode" || c == "atelier.create" || c == "anatomy.mode"))
        switchEditor(false);
    // Reading a missing key with [] would add it, and the command would reject the empty value.
    if (v->bodyMode && !j.contains("body") && !j.value("head").toBool() && !j.value("outfit").toBool() &&
        j.value("region") != "head" && c.startsWith("intelligence."))
        j["body"] = true;
    if (v->limb().active && (c == "camera.frame" || c == "camera.set")) {
        const auto fixed = v->limb().reach ? v->limb().names() : QStringList{"front", "back", "side", "top"};
        int index = fixed.indexOf(j["view"].toString());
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
    if (c == "arms.compare" || c == "legs.compare")
        return compareLimb(c == "legs.compare" ? legs : arms, j.value("show").toBool(true)).report;
    if (c == "arms.guide" || c == "legs.guide")
        return execute(s, j);
    if (c == "hands.compare" || c == "feet.compare")
        return compareLimb(c == "feet.compare" ? feet : hands, j.value("show").toBool(true)).report;
    if (c == "intelligence.compare") {
        if (automation || j.contains("outfit") || j.contains("motion") || j.contains("tpose"))
            return execute(s, j);
        showComparison();
        comparison->configure(false, {}, j["head"].toBool(), j["body"].toBool());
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
    if (c == "atelier.preview") {
        require(v->atelierMode, "Abre Vestimenta para probar el conjunto");
        return atelier->preview(j);
    }
    if (c == "atelier.mode") {
        if (j.value("enabled").toBool(true))
            workspace("outfit");
        else if (v->atelierMode)
            switchEditor(false);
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
        require(isDocument(file), "Usa .dgp, .dgs, .dgc, .dgx, .dgo o .dgen");
        // QFileInfo takes two missing files for the same one.
        const QFileInfo other(parked.path), target(file);
        require(parked.path.isEmpty() || (other.absoluteFilePath() != target.absoluteFilePath() &&
                                          (!other.exists() || other != target)),
                "El otro espacio usa ese archivo. Guarda el proyecto con otro nombre.");
        save(s, file, v->supportsGrab() ? snap() : QImage());
        path = file;
        dirty = false;
        forgetCopy(objects);
        sync();
        return {};
    }
    if (c == "project.open" || c == "project.new") {
        const auto next = c == "project.open" ? load(file) : Scene{};
        if (isObjectProject(next) != objects)
            switchEditor(!objects);
        if (!automation && !discard())
            return {};
        openDocument(next, file);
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
        v->selectedPieces.clear();
        v->corners = {};
        history.step(s, c.endsWith("undo") ? -1 : 1);
        changed();
        v->missing.clear();
        sync();
        return {};
    }
    if (c == "piece.save")
        return execute(s, j);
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
        if (!v->limb().upperBody && !v->limb().reach && v->limb().active && v->foot.active == foot &&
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
        else if (v->limb().reach) (v->legs.active ? legs : arms)->report(result);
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
    if (c == "scene.select" || c == "object.set" || c == "object.delete")
        v->selectedPieces.clear();
    auto old = s;
    if (c == "mesh.create" || c == "staff.create" || c == "potion.create" || c == "scene.import" || c == "object.duplicate") {
        library->resetSearch();
        v->selectedPieces.clear();
        if (c == "scene.import" && next.meshes.size() > s.meshes.size() + 1)
            for (auto i = s.meshes.size(); i < next.meshes.size(); ++i)
                if (next.meshes[i].visible)
                    v->selectedPieces.insert(next.meshes[i].name);
        motion->play(false);
        next.edit = false;
        v->motionMode = v->celestialMode = v->atelierMode = v->strandsMode = v->identityMode =
            v->anatomyMode = v->sculptMode = v->topologyMode = v->drawing = false;
        v->leaveLimb();
        v->showBones = v->hideHair = v->cursorVisible = false;
        v->sculptRegion = "all";
        if (!automation) {
            properties->show();
            properties->raise();
            v->requestActivate();
        }
    }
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
        v->leaveLimb();
        atelier->stopPreview();
        v->motionMode = v->celestialMode = false;
        v->hideHair = v->showBones = false;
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
    else {
        static const QMap<QString, QString> labels{{"staff.create", "Crear Báculo del Alba"}, {"potion.create", "Crear poción mágica"},
            {"mesh.create", "Crear forma"}, {"object.duplicate", "Duplicar pieza"},
            {"object.delete", "Eliminar pieza"}, {"celestial.material", "Cambiar material"}};
        record(old, c == "piece.apply" ? "Pieza · " + result["name"].toString()
                    : objects        ? labels.value(c, c)
                                     : c);
    }
    if (c == "intelligence.fit")
        intelligence->report(result);
    if (result.contains("warning"))
        message(result["warning"].toString());
    if (!v->missing.empty())
        message(QString("%1 vértices sin pareja simétrica").arg(v->missing.size()));
    return result;
}
bool Studio::dispatch(J j, bool verbose) {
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
} // namespace deylam
