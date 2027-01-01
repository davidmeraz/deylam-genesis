#include "studio/studio.h"
namespace deylam {
void Studio::resizeEvent(QResizeEvent *event) {
    QMainWindow::resizeEvent(event);
    for (auto *button : libraryTools)
        button->setToolButtonStyle(width() < (button == showLibrary ? 1200 : 1420)
                                       ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
}
void Studio::arrangeObjects() {
    comparisonDock->hide();
    for (auto *dock : {scenePanel, properties})
        dock->setFloating(false);
    addDockWidget(Qt::LeftDockWidgetArea, scenePanel);
    addDockWidget(Qt::RightDockWidgetArea, properties);
    scenePanel->setVisible(libraryOpen && !automation);
    properties->show();
    trimTitles();
    resizeDocks({scenePanel, properties}, {234, 284}, Qt::Horizontal);
}
void Studio::objectLayout(bool on) {
    if (on)
        beforeObjects = saveState(layoutVersion);
    else
        libraryOpen = !scenePanel->isHidden();
    apart->setVisible(!on);
    scenePanel->setWindowTitle(on ? "Biblioteca" : "Escena");
    v->objectMode = on;
    style->setToolTip(on ? "Modo de visualización · Z" : "Modo de visualización");
    celestial->setObjectMode(on);
    library->setVisible(on);
    tree->setMinimumWidth(on ? 0 : 260);
    tree->setColumnHidden(1, on);
    tree->setObjectName(on ? "pieceTree" : "panel");
    tree->style()->unpolish(tree);
    tree->style()->polish(tree);
    tree->setIconSize(on ? QSize(13, 13) : QSize(16, 16));
    if (on)
        arrangeObjects();
    else {
        restoreState(beforeObjects, layoutVersion);
        trimTitles();
    }
}
void Studio::animationLayout() {
    comparisonDock->hide();
    scenePanel->hide();
    for (auto *bar : findChildren<QToolBar *>(Qt::FindDirectChildrenOnly))
        bar->show();
    for (auto *dock : {studyDock, properties, clipDock})
        dock->setFloating(false);
    setCorner(Qt::BottomLeftCorner, Qt::BottomDockWidgetArea);
    setCorner(Qt::BottomRightCorner, Qt::BottomDockWidgetArea);
    // Re-adding the existing dock invalidates the restored layout while
    // showing the timeline can synchronously resize a small window.
    if (dockWidgetArea(clipDock) != Qt::LeftDockWidgetArea)
        addDockWidget(Qt::LeftDockWidgetArea, clipDock);
    if (dockWidgetArea(properties) != Qt::RightDockWidgetArea)
        addDockWidget(Qt::RightDockWidgetArea, properties);
    if (dockWidgetArea(studyDock) != Qt::BottomDockWidgetArea)
        addDockWidget(Qt::BottomDockWidgetArea, studyDock);
    for (auto *dock : {studyDock, properties, clipDock})
        dock->show();
    resizeDocks({clipDock, properties}, {292, 338}, Qt::Horizontal);
    resizeDocks({studyDock}, {height() * 3 / 10}, Qt::Vertical);
}
void Studio::syncEnvironment() {
    if (animating != v->motionMode) {
        animating = v->motionMode;
        if (animating)
            creationLayout = saveState(layoutVersion);
        animationTools->setVisible(animating);
        for (auto *action : creationMenus)
            action->setVisible(!animating);
        studyButton->setVisible(!animating);
        studyDock->setWindowTitle(animating ? "Línea de tiempo" : "Estudio");
        properties->setWindowTitle(animating ? "Propiedades de animación" : "Propiedades");
        tabs->tabBar()->setVisible(!animating);
        if (animating)
            showTimeline(true);
        for (int i = 0; i < tabs->count(); ++i)
            if (tabs->widget(i) != motion->sheet)
                tabs->setTabVisible(i, !animating);
        if (animating)
            animationLayout();
        else {
            showTimeline(false);
            restoreState(creationLayout, layoutVersion);
            clipDock->hide();
            trimTitles();
        }
    }
    const auto space = v->workspace();
    const bool dressing = v->atelierMode && !animating && !objects;
    const bool characters = !animating && !objects && !dressing;
    const bool dressed = dressing && !s.anatomy.outfit.empty() && currentMaster(s);
    outfitTools->setVisible(dressing);
    outfitTools->setEnabled(dressed);
    outfitRow->setVisible(dressing);
    onlyClothes->setEnabled(dressed);
    underClothes->setEnabled(dressed && !v->garmentsOnly);
    exportOutfit->setEnabled(dressed);
    if (!dressed) {
        atelier->stopPreview();
        v->garmentsOnly = v->showUnderClothes = false;
    }
    onlyClothes->setChecked(v->garmentsOnly);
    underClothes->setChecked(v->showUnderClothes);
    tabs->setTabVisible(tabs->indexOf(intelligence), characters);
    compare->setVisible(characters || dressing);
    comparisonDock->toggleViewAction()->setVisible(characters || dressing);
    objectPanel->setVisible(objects);
    active->setVisible(!objects);
    transforms->header->setVisible(objects);
    transforms->content->parentWidget()->setVisible(!objects || transforms->header->isChecked());
    transforms->setVisible(!objects || (s.selection.object >= 0 && !s.edit));
    uniform->setVisible(objects);
    axisLabels[0]->setText(objects ? "Pos. cm" : "Pos.");
    axisLabels[1]->setText(objects ? "Rot. °" : "Rot.");
    axisLabels[2]->setText(objects ? "Esc. ×" : "Esc.");
    vertexTools->setVisible(!objects || s.edit);
    inkMenu->setVisible(!objects);
    objectRow->setVisible(objects);
    if (objects) {
        showLibrary->setChecked(!scenePanel->isHidden());
        objectPanel->sync(s);
        auto *remove = objectPanel->findChild<QPushButton *>("removePiece");
        const auto n = v->selectedPieces.size();
        remove->setText(n ? QString("Eliminar (%1)").arg(n) : QString("Eliminar"));
        remove->setToolTip(n ? "Eliminar la selección. Ctrl+Z para recuperarla."
                             : "Eliminar solo esta pieza. Ctrl+Z para recuperarla.");
        const bool visible = s.selection.object >= 0 && s.active().visible;
        for (auto *button : pieceTools)
            button->setEnabled(visible || button->isChecked());
    }
    exportPiece->setEnabled(!objects || s.selection.object >= 0);
    exportScene->setEnabled(!objects || !s.meshes.empty());
    creationAction->setChecked(characters);
    objectAction->setChecked(!animating && objects);
    objectTools->setVisible(!animating && objects);
    for (auto *action : stageActions) {
        if (!action || action == animationAction || action == outfitAction)
            continue;
        if (characters && !primaryBar->actions().contains(action))
            primaryBar->insertAction(zoneMark, action);
        else if (!characters && primaryBar->actions().contains(action))
            primaryBar->removeAction(action);
    }
    if (!animating) {
        if (characters)
            creationSpace = space;
        return;
    }
    const bool ready = motionReady(s), active = ready && duration(s.motion);
    animationTools->setEnabled(active);
    skeletonTree->setEnabled(active);
    skeletonTree->setVisible(ready);
    skeletonTree->parentWidget()->setVisible(ready);
    clipDock->findChild<QLabel *>("skeletonTitle")->setVisible(ready);
    motionHint->setVisible(!active);
    motionHint->setText(ready ? "Elige Nueva a la izquierda para empezar desde la pose base, o importa una captura BVH."
                              : "Para animar, crea un cuerpo en Personajes o abre un proyecto con un personaje editable.");
    startBody->setVisible(s.meshes.empty());
}
void Studio::openSpace(const QString &name) {
    if (!dispatch({{"command", "workspace.set"}, {"name", name}}))
        sync();
    v->requestActivate();
}
void Studio::openStage(int i) {
    // Extremities need a linked body. Without one the stage starts over.
    openSpace(motionReady(s) ? recent[i] : stages[i].spaces.first().first);
}
bool Studio::ownsBody() {
    if (!bodyOwner || bodyPath != path) {
        const auto folder = projectFolder(projectsDirectory(), path);
        bodyOwner = folder.isEmpty() || projectKind(folder, path) != ProjectKind::Character;
        bodyPath = path;
    }
    return *bodyOwner;
}
void Studio::syncStages() {
    const auto space = v->workspace();
    for (int i = 0; i < stages.size(); ++i)
        for (const auto &[id, title] : stages[i].spaces)
            if (id == space) {
                stage = i;
                recent[i] = id;
            }
    for (int i = 0; i < stages.size(); ++i) {
        const bool active = space != "tools" && i == stage;
        if (stageActions[i])
            stageActions[i]->setChecked(active);
        const bool preview = stages[i].spaces.first().first == "preview";
        zoneRows[i]->setVisible(active && !objects && (!stages[i].menuOnly || preview) && stages[i].spaces.size() > 1);
    }
    // The menu still opens the body of a character. Its stage shows up while it is there.
    if (!objects)
        stageActions[0]->setVisible(stageActions[0]->isChecked() || ownsBody());
    zoneMark->setVisible(!v->motionMode && std::any_of(zoneRows.begin(), zoneRows.end(), [](QAction *row) { return row->isVisible(); }));
    for (auto it = spaces.begin(); it != spaces.end(); ++it)
        it.value()->setChecked(it.key() == space);
}
void Studio::syncViews() {
    const auto labels = v->viewLabels();
    for (int i = 0; i < views.size(); ++i) {
        const auto label = labels.value(i);
        views[i]->setVisible(!label.isEmpty());
        views[i]->setText(label);
        views[i]->setIconText(label == "Tres cuartos" ? "3/4" : label);
        views[i]->setChecked(i == v->viewIndex());
    }
}
QString Studio::spaceTitle() const {
    const auto space = v->workspace();
    if (objects)
        return v->celestialMode ? "Objetos  ·  Materiales" : v->sculptMode ? "Objetos  ·  Esculpir"
               : v->topologyMode ? "Objetos  ·  Topología" : s.edit ? "Objetos  ·  Vértices" : "Objetos";
    for (const auto &stage : stages)
        for (const auto &[id, title] : stage.spaces)
            if (id == space)
                return (stage.spaces.size() > 1 ? stage.title + "  ·  " : QString{}) + title +
                       (v->sculptMode ? "  ·  Esculpir" : "");
    return v->topologyMode  ? "Topología"
           : v->anatomyMode ? "Anatomía"
           : v->sculptMode  ? "Escultura"
                            : "Edición";
}
void Studio::showTimeline(bool on) {
    const int sheet = tabs->indexOf(motion->sheet);
    if (sheet < 0 || tabs->isTabVisible(sheet) == on)
        return;
    const bool front = tabs->currentIndex() == sheet;
    if (on)
        drawer = studyDock->isHidden() ? -1 : tabs->currentIndex();
    tabs->setTabVisible(sheet, on);
    if (on) {
        tabs->setCurrentIndex(sheet);
        studyDock->show();
    } else if (front) {
        tabs->setCurrentIndex(std::max(drawer, 0));
        if (drawer < 0)
            studyDock->hide();
    }
}
bool Studio::event(QEvent *e) {
    if (e->type() == QEvent::MouseButtonPress)
        dragging = isSeparator(static_cast<QMouseEvent *>(e)->position().toPoint());
    const bool handled = QMainWindow::event(e);
    if (e->type() == QEvent::MouseButtonRelease && dragging && !comparisonDock->isHidden() &&
        !comparisonDock->isFloating())
        pageWidths[guides->currentWidget()] = comparisonDock->width();
    return handled;
}
void Studio::fitGuides() {
    // The hidden pages would impose their size on the visible one.
    for (int i = 0; i < guides->count(); ++i) {
        const auto policy = i == guides->currentIndex() ? QSizePolicy::Preferred : QSizePolicy::Ignored;
        guides->widget(i)->setSizePolicy(policy, policy);
    }
    auto *page = guides->currentWidget();
    page->ensurePolished();
    guides->updateGeometry();
    // Otherwise the panel keeps the minimum of the previous page and covers the viewport.
    comparisonDock->layout()->activate();
    resizeDocks({comparisonDock}, {pageWidths.value(page, guides->sizeHint().width())}, Qt::Horizontal);
}
void Studio::arrange() {
    for (auto *bar : findChildren<QToolBar *>(Qt::FindDirectChildrenOnly))
        bar->show();
    for (auto *dock : {properties, scenePanel, studyDock, comparisonDock})
        dock->setFloating(false);
    setCorner(Qt::BottomRightCorner, Qt::RightDockWidgetArea);
    addDockWidget(Qt::LeftDockWidgetArea, comparisonDock);
    addDockWidget(Qt::BottomDockWidgetArea, studyDock);
    addDockWidget(Qt::RightDockWidgetArea, properties);
    tabifyDockWidget(properties, scenePanel);
    pageWidths.clear();
    fitGuides();
    resizeDocks({studyDock}, {175}, Qt::Vertical);
    comparisonDock->hide();
    studyDock->hide();
    for (auto *dock : {scenePanel, properties}) {
        dock->show();
        dock->raise();
    }
    trimTitles();
}
void Studio::separateScene(bool on) {
    if (on) {
        addDockWidget(Qt::RightDockWidgetArea, scenePanel);
        splitDockWidget(scenePanel, properties, Qt::Vertical);
        resizeDocks({scenePanel, properties}, {1, 3}, Qt::Vertical);
    } else
        tabifyDockWidget(properties, scenePanel);
    scenePanel->show();
    properties->show();
    properties->raise();
    trimTitles();
}
void Studio::trimTitles() {
    for (auto *dock : {properties, scenePanel}) {
        bool tabbed = false;
        if (!dock->isFloating())
            for (auto *other : tabifiedDockWidgets(dock))
                tabbed |= !other->isHidden();
        auto *blank = dock->titleBarWidget();
        if (tabbed == bool(blank))
            continue;
        dock->setTitleBarWidget(tabbed ? new QWidget(dock) : nullptr);
        delete blank;
    }
    apart->setChecked(!tabifiedDockWidgets(properties).contains(scenePanel));
}
void Studio::workspace(QString name) {
    if (name == "objects" || name == "characters") {
        switchEditor(name == "objects");
        return;
    }
    if (objects && name != "preview" && name != "material" && spaces.contains(name))
        exchangeDocuments();
    if (!objects && !animating && !v->atelierMode &&
        (name == "outfit" || name == "animation" || name == "rig")) {
        creationCamera = s.cam;
        creationQuad = s.quad;
        creationStyle = s.style;
    }
    portraitComparison = false;
    v->setWorkspace(name);
    if ((v->limb().active || v->portraitReferences()) && !automation) {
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
QList<QToolButton *> Studio::sectionHeaders() const {
    return inspector->findChildren<QToolButton *>(QRegularExpression("^section_"));
}
void Studio::updateThemeButton() {
    const QString name = lightTheme ? "Noche astral · Tema oscuro" : "Alba de plata · Tema claro";
    themeSwitch->setText("Cambiar a " + name);
    themeSwitch->setIcon(toolIcon(lightTheme
        ? "M20 15A9 9 0 0 1 9 3A9 9 0 1 0 20 15ZM16 3V9M13 6H19M21 10V12M20 11H22"
        : "M16 12A4 4 0 1 1 8 12A4 4 0 1 1 16 12ZM12 2V5M12 19V22M2 12H5M19 12H22M5 5L7 7M17 17L19 19M19 5L17 7M7 17L5 19"));
}
} // namespace deylam
