#include "studio.h"
#include "identity.h"
#include "turnaround.h"
#include "cover.h"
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
    auto restore = qScopeGuard([this, open = s, moving = v->motionMode] {
        s = open;
        v->motionMode = moving;
        v->plainBackground = false;
        v->updateBody();
        ++v->geom;
        v->refresh(false);
    });
    v->plainBackground = square;
    v->motionMode = false; // At rest, whatever is playing
    s = character;
    s.grid = s.axes = s.guides = s.quad = false;
    // A sculpted character is drawn from its own copy in full detail.
    v->updateBody();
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
QString Studio::tableFolder() const {
    // Each project has its own table, next to its other references.
    return path.isEmpty() ? projectsDirectory() + "/Diseños/Mesa sin título"
                          : QFileInfo(path).absoluteDir().filePath("referencia/Mesa " + QFileInfo(path).completeBaseName());
}
bool Studio::openReferenceStudio(bool guided) {
    v->finish(false);
    if (objects)
        switchEditor(false);
    motion->play(false);
    if (!nativeBody(s) || !currentMaster(s)) {
        message("Abre un personaje nativo sin cambios manuales en la malla para usar la mesa de referencias");
        return false;
    }
    openSpace("preview");
    QNetworkAccessManager network;
    ReferenceStudio table(
        this, s, tableFolder(),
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
    if (guided)
        table.guide(journeyText(ReferenceStep));
    if (table.exec() != QDialog::Accepted)
        return false;
    if (table.drawings().isEmpty())
        return true;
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
        return true;
    } catch (const std::exception &e) {
        s = old;
        sync();
        message(QString::fromUtf8(e.what()));
        return false;
    }
}
bool Studio::assembleCharacter(bool guided) {
    v->finish(false);
    if (objects)
        switchEditor(false);
    motion->play(false);
    if (!nativeBody(s) || !currentMaster(s)) {
        message("Abre un personaje nativo sin cambios manuales en la malla para armarlo");
        return false;
    }
    openSpace("preview");
    QList<CharacterDialog::Drawing> drawings;
    if (const auto origin = tableOrigin(tableFolder()); !origin.isNull())
        drawings << CharacterDialog::Drawing{"Origen", origin};
    for (auto [key, label] : {std::pair{"front", "Cuerpo · frente"}, {"face_front", "Cabeza · frente"}, {"side", "Cuerpo · perfil izquierdo"},
                              {"sideRight", "Cuerpo · perfil derecho"}, {"back", "Cuerpo · espalda"}, {"hair_back", "Cabeza · espalda"}})
        if (const auto image = s.refs.value(key).image; !image.isNull())
            drawings << CharacterDialog::Drawing{label, image};
    CharacterDialog dialog(this, s, projectsDirectory() + "/Biblioteca", drawings, [this](const Scene &character) { return portrait(character); });
    if (guided)
        dialog.guide(journeyText(AssemblyStep));
    if (dialog.exec() != QDialog::Accepted)
        return false;
    const auto old = s;
    s = dialog.character();
    record(old, "Armar personaje");
    message("Personaje armado. Guarda el proyecto para conservarlo.");
    return true;
}
void Studio::continueCharacter(int step) {
    const auto folder = QFileInfo(path).absolutePath();
    // Each step is saved before the next one. Closing a window leaves the way there.
    const auto finished = [&](int next) {
        if (dirty && !write())
            return false;
        setJourneyStep(folder, next);
        return true;
    };
    try {
        if (step <= ReferenceStep && (!openReferenceStudio(true) || !finished(AssemblyStep)))
            return;
        if (step <= AssemblyStep && (!assembleCharacter(true) || !finished(ModelingStep)))
            return;
        message("Personaje listo para modelar. Los dibujos están detrás del modelo.");
    } catch (const std::exception &e) {
        message(QString::fromUtf8(e.what()));
    }
}
void Studio::newCharacter(const QString &base) {
    v->finish(false);
    if (objects)
        switchEditor(false);
    motion->play(false);
    if (isVisible())
        openSpace("preview");
    BaseDialog dialog(isVisible() ? static_cast<QWidget *>(this) : hub.get(), projectsDirectory(), base,
                      [this](const Scene &character, const QString &file) {
                          if (!discard())
                              return false;
                          reveal();
                          const auto folder = QFileInfo(file).absolutePath();
                          require(QDir().mkpath(folder), "No se pudo crear la carpeta del personaje");
                          const auto tidy = qScopeGuard([&] { QDir().rmdir(folder); }); // Only when nothing was saved
                          save(character, file, coverImage(character, {480, 480}));
                          setProjectKind(folder, ProjectKind::Character);
                          setJourneyStep(folder, ReferenceStep);
                          openDocument(character, file);
                          return true;
                      });
    if (dialog.exec() == QDialog::Accepted)
        continueCharacter(ReferenceStep);
}
void Studio::newBase() {
    QString made;
    BodyDialog dialog(isVisible() ? static_cast<QWidget *>(this) : hub.get(), projectsDirectory(),
                      [&](const Scene &body, const QString &file) {
                          const auto folder = QFileInfo(file).absolutePath();
                          require(QDir().mkpath(folder), "No se pudo crear la carpeta de la base");
                          const auto tidy = qScopeGuard([&] { QDir().rmdir(folder); }); // Only when nothing was saved
                          save(body, file, coverImage(body, {480, 480}));
                          setProjectKind(folder, ProjectKind::Base);
                          made = folder;
                          return true;
                      });
    if (dialog.exec() == QDialog::Accepted)
        openHub(made);
}
void Studio::reveal() {
    if (isVisible())
        return;
    const QScopedValueRollback<bool> starting(busy, true);
    if (hub)
        hub->setEnabled(false);
    show();
    // Wayland can map the window before the Vulkan child is exposed, above all on another workspace.
    QEventLoop loop;
    QTimer watch;
    QElapsedTimer exposed;
    connect(&watch, &QTimer::timeout, &loop, [&] {
        if (!v->isExposed()) {
            exposed.invalidate();
            return;
        }
        if (!exposed.isValid())
            exposed.start();
        if (v->isValid() && v->frames > 0)
            loop.quit();
        else if (exposed.elapsed() > 15000) {
            qCritical("Viewport Vulkan no disponible");
            QCoreApplication::exit(2);
            loop.quit();
        }
    });
    watch.start(50);
    loop.exec();
    if (hub)
        hub->setEnabled(true);
}
void Studio::openHub(const QString &select) {
    if (!hub) {
        const auto open = [this](const QString &file) {
            try {
                run({{"command", "project.open"}, {"path", file}});
                return path == file;
            } catch (const std::exception &e) {
                hub->say(QString::fromUtf8(e.what()));
                return false;
            }
        };
        hub = std::make_unique<Hub>(
            projectsDirectory(),
            Hub::Actions{[this, open](const QString &file, int step) {
                             if (open(file) && !objects && step < ModelingStep)
                                 continueCharacter(step);
                         },
                         [this](const QString &base) { newCharacter(base); },
                         [this] { newBase(); },
                         [this] {
                             reveal();
                             if (!objects)
                                 switchEditor(true);
                             if (dispatch({{"command", "project.new"}}) && s.meshes.isEmpty())
                                 hub->hide();
                         },
                         [this] {
                             const auto file = QFileDialog::getOpenFileName(hub.get(), "Importar modelo", {}, "Modelos (*.obj *.fbx *.glb *.gltf)");
                             if (file.isEmpty())
                                 return;
                             reveal();
                             if (!objects)
                                 switchEditor(true);
                             if (dispatch({{"command", "project.new"}}) && s.meshes.isEmpty() && dispatch({{"command", "scene.import"}, {"path", file}}))
                                 hub->hide();
                         },
                         [this, open] {
                             const auto file = QFileDialog::getOpenFileName(hub.get(), "Abrir", projectsDirectory(), "Genesis (*.dgen)");
                             if (!file.isEmpty())
                                 open(file);
                         },
                         [this] {
                             if (!isVisible()) {
                                 reveal();
                                 openStage(0);
                             }
                             hub->hide();
                         },
                         [this](const QString &folder) {
                             return path.startsWith(folder + "/") || parked.path.startsWith(folder + "/");
                         }});
        // Alone on the screen, closing it closes Genesis.
        connect(hub.get(), &QDialog::rejected, this, [this] {
            if (!isVisible())
                QCoreApplication::quit();
        });
    }
    hub->reload(select);
    hub->winId();
    hub->windowHandle()->setTransientParent(isVisible() ? windowHandle() : nullptr);
    hub->show();
    hub->raise();
    hub->activateWindow();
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
    if (hub && hub->isVisible())
        reveal();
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
    if (hub)
        hub->hide();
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
        if (hub)
            hub->hide(); // It would keep Genesis running without the editor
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
