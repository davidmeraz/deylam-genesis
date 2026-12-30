#include "studio.h"
#include "identity.h"
#include "turnaround.h"
namespace deylam {
void Studio::exchangeDocuments() {
    v->finish(false);
    motion->play(false);
    if (animating) {
        const auto space = creationSpace;
        v->motionMode = false;
        syncEnvironment();
        creationSpace = space;
    } else if (!objects && !v->atelierMode) {
        creationCamera = s.cam;
        creationQuad = s.quad;
        creationStyle = s.style;
    }
    if (!objects)
        characterComparison = guides->currentWidget() == comparison ? !comparisonDock->isHidden()
                                                                     : restoreComparison;
    v->leaveLimb();
    std::swap(s, parked.scene);
    std::swap(history, parked.history);
    std::swap(path, parked.path);
    std::swap(dirty, parked.dirty);
    std::swap(revision, parked.revision);
    objects = !objects;
    resetView();
    objectLayout(objects);
    restoreComparison = !objects && characterComparison;
    comparisonDock->setVisible(restoreComparison);
}
void Studio::switchEditor(bool wantObjects) {
    if (!animating && !v->atelierMode && objects == wantObjects)
        return;
    // Entering a character space may frame a region and call View::moved.
    const auto camera = creationCamera;
    const auto quadView = creationQuad;
    const auto styleName = creationStyle;
    motion->play(false);
    if (objects != wantObjects)
        exchangeDocuments();
    if (wantObjects) {
        properties->show();
        properties->raise();
        v->requestActivate();
    } else {
        auto target = creationSpace;
        if (target == "tools" || (!motionReady(s) && !s.meshes.empty()))
            target = "preview";
        openSpace(target);
        if (v->motionMode)
            openSpace("preview");
        if (!styleName.isEmpty()) {
            s.cam = camera;
            s.quad = quadView;
            s.style = styleName;
        }
    }
    sync();
}
void Studio::record(Scene old, QString label) {
    history.record(old, s, label);
    changed();
    sync();
}
void Studio::generateReferences() {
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
QImage Studio::capture(const Scene &character, bool square) {
    if (!v->isExposed() || !v->isValid() || !v->supportsGrab())
        return {};
    auto restore = qScopeGuard([this, open = s] {
        s = open;
        v->plainBackground = false;
        ++v->geom;
        v->refresh(false);
    });
    v->plainBackground = square;
    s = character;
    s.grid = s.axes = s.guides = s.quad = false;
    ++v->geom;
    const auto image = v->grab();
    // The span of the camera covers the short side of the viewport.
    const int side = std::min(image.width(), image.height());
    const int width = square ? side : std::min(image.width(), image.height() * 2 / 3);
    const int height = square ? side : image.height();
    return image.copy((image.width() - width) / 2, (image.height() - height) / 2, width, height);
}
QImage Studio::portrait(const Scene &character) {
    return capture(character, false);
}
void Studio::openReferenceStudio() {
    v->finish(false);
    if (objects)
        switchEditor(false);
    motion->play(false);
    if (!nativeBody(s) || !currentMaster(s)) {
        message("Abre un personaje nativo sin cambios manuales en la malla para usar la mesa de referencias");
        return;
    }
    openSpace("preview");
    // Each project has its own table, next to its other references.
    const auto folder = path.isEmpty() ? projectsDirectory() + "/Diseños/Mesa sin título"
                                       : QFileInfo(path).absoluteDir().filePath("referencia/Mesa " + QFileInfo(path).completeBaseName());
    QNetworkAccessManager network;
    ReferenceStudio table(
        this, s, folder,
        [this](const QString &row, const QString &view) {
            Scene shot = s;
            const auto frame = turnaroundFrame(shot, row);
            execute(shot, {{"command", "camera.set"}, {"view", view}});
            shot.cam.target = frame.anchor;
            shot.cam.span = frame.height;
            shot.style = "solid";
            return capture(shot, true);
        },
        network);
    if (table.exec() != QDialog::Accepted)
        return;
    const auto old = s;
    try {
        bool head = false;
        auto next = s;
        for (const auto &drawing : table.drawings()) {
            placeDrawing(next, drawing.row, drawing.view, drawing.image);
            head = head || drawing.row == "head";
        }
        s = next;
        if (head) {
            openSpace("hair");
            v->hairOverlay = true;
        }
        execute(s, {{"command", "camera.set"}, {"view", "front"}});
        record(old, "Aplicar mesa de referencias");
        message("Dibujos colocados detrás del modelo. Guarda el proyecto para conservarlos.");
    } catch (const std::exception &e) {
        s = old;
        sync();
        message(QString::fromUtf8(e.what()));
    }
}
void Studio::newCharacter() {
    v->finish(false);
    if (objects)
        switchEditor(false);
    motion->play(false);
    openSpace("preview");
    QNetworkAccessManager network;
    CharacterDialog dialog(
        this, projectsDirectory(), [this](const Scene &character) { return portrait(character); },
        [this](const Scene &character, const QString &file, const QImage &design) {
            if (!discard())
                return false;
            const QDir folder = QFileInfo(file).dir();
            require(QDir().mkpath(folder.path()), "No se pudo crear la carpeta del personaje");
            save(character, file, portrait(character));
            // The reference window looks for its guides here.
            if (!design.isNull())
                require(folder.mkpath("referencia") && design.save(folder.filePath("referencia/Diseño.png")),
                        "No se pudo guardar el diseño");
            openDocument(character, file);
            message("Personaje creado en " + folder.path());
            return true;
        },
        network);
    dialog.exec();
}
void Studio::openPieces() {
    if (!pieces)
        pieces = new PieceLibrary(this, s, projectsDirectory() + "/Biblioteca",
                                  [this](J j) { return dispatch(j); }, [this] { return snap(); });
    pieces->show();
    pieces->raise();
}
QImage Studio::snap() {
    require(v->supportsGrab(), "Captura no disponible");
    auto img = v->grab();
    return img;
}
bool Studio::isObjectProject(const Scene &scene) const {
    return scene.meshes.empty() ? objects : scene.anatomy.profile.isEmpty();
}
void Studio::resetView() {
    cancelBox();
    v->selectedPieces.clear();
    atelier->stopPreview();
    v->corners = {};
    v->cursorVisible = false;
    v->topologyMode = v->drawing = false;
    v->celestialMode = v->atelierMode = v->strandsMode = v->identityMode = v->anatomyMode =
        v->sculptMode = false;
    v->motionMode = false;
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
    v->missing.clear();
}
void Studio::openDocument(const Scene &next, QString file) {
    motion->play(false);
    if (objects != isObjectProject(next))
        exchangeDocuments();
    if (animating) {
        v->motionMode = false;
        syncEnvironment();
    }
    v->leaveLimb();
    s = next;
    resetView();
    library->resetSearch();
    closedGroups.clear();
    if (!objects) {
        creationSpace = "preview";
        creationCamera = next.cam;
        creationQuad = next.quad;
        creationStyle = next.style;
        hands->project(file);
        feet->project(file);
        torso->project(file);
        headNeck->project(file);
        arms->project(file);
        legs->project(file);
        v->motionMode = duration(s.motion) > 0 && motionReady(s);
    }
    history = {};
    path = file;
    dirty = false;
    forgetCopy(objects);
    sync();
}
bool Studio::discard() {
    v->finish(false);
    if (!dirty)
        return true;
    QMessageBox box(QMessageBox::NoIcon, "Proyecto modificado", "¿Guardar los cambios?",
                    QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    box.setObjectName("saveChanges");
    box.setTextFormat(Qt::PlainText);
    box.setInformativeText(QString("%1 · %2\nSi descartas los cambios, perderás el trabajo sin guardar.")
                               .arg(objects ? "Objetos" : "Personajes",
                                    path.isEmpty() ? "Sin título" : QFileInfo(path).fileName()));
    const auto document = toolIcon("M11 4H6Q4 4 4 6V19Q4 21 6 21H17Q19 21 19 19V14"
                                   "M9 15L10 11L18 3Q19 2 20 3L21 4Q22 5 21 6L13 14ZM16 5L19 8");
    box.setIconPixmap(document.pixmap(QSize(36, 36), devicePixelRatioF()));
    auto *save = box.button(QMessageBox::Save);
    save->setText("Guardar");
    save->setObjectName("confirmSave");
    save->setIcon(toolIcon(savePath, "#261d0d", "#261d0d"));
    box.button(QMessageBox::Discard)->setText("Descartar");
    box.button(QMessageBox::Cancel)->setText("Cancelar");
    save->style()->unpolish(save);
    save->style()->polish(save);
    box.setDefaultButton(QMessageBox::Save);
    box.setEscapeButton(QMessageBox::Cancel);
    const auto choice = box.exec();
    return choice == QMessageBox::Discard || (choice == QMessageBox::Save && write());
}
bool Studio::write(bool as) {
    QString f = path;
    if (f.isEmpty() || as)
        f = QFileDialog::getSaveFileName(this, "Guardar proyecto", path, "Genesis (*.dgen)");
    if (f.isEmpty())
        return false;
    if (!f.endsWith(".dgen"))
        f += ".dgen";
    return dispatch({{"command", "project.save"}, {"path", f}});
}
void Studio::closeEvent(QCloseEvent *e) {
    if (!automation && !discard()) {
        e->ignore();
        return;
    }
    if (!automation) {
        if (parked.dirty) {
            switchEditor(!objects);
            if (!discard()) {
                e->ignore();
                return;
            }
        }
        // The next session starts without the timeline and the guides of a space.
        if (animating) {
            v->motionMode = false;
            syncEnvironment();
        }
        if (objects)
            objectLayout(false);
        settings.setValue("objectLibraryOpen", libraryOpen);
        if (guides->currentWidget() != comparison) {
            guides->setCurrentWidget(comparison);
            comparisonDock->setVisible(restoreComparison);
        }
        settings.setValue("geometry", saveGeometry());
        settings.setValue("layout", saveState(layoutVersion));
        settings.setValue("toolsExpanded", !modelTools->isHidden());
        settings.setValue("comparisonWidth", pageWidths.value(comparison));
        for (auto *header : sectionHeaders())
            settings.setValue("sections/" + header->objectName(), header->isChecked());
        settings.setValue("grid", s.grid);
        settings.setValue("style", s.style);
    }
    forgetCopy(false);
    forgetCopy(true);
    e->accept();
}
} // namespace deylam
