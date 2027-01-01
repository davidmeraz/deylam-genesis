#include "studio/animationstudio.h"
#include "project/formats.h"
#include "studio/studio.h"
namespace deylam {
namespace {
void toolDivider(QBoxLayout *layout) {
    auto *line = new QFrame;
    line->setObjectName("toolDivider");
    line->setFixedSize(1, 22);
    layout->addSpacing(5);
    layout->addWidget(line);
    layout->addSpacing(5);
}
} // namespace
void Studio::buildAnimationTools() {
    poseTabs = motion->findChild<QTabWidget *>("motionTabs");
    auto *row = new QWidget;
    row->setObjectName("animationTools");
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    toolDivider(layout);
    auto *group = new QButtonGroup(row);
    const QStringList names{"Pose FK", "Pose IK", "Manos", "Pies", "Física"};
    for (int i = 0; i < poseTabs->count(); ++i) {
        if (i == 2 || i == 4)
            toolDivider(layout);
        auto *button = new QPushButton(names.value(i, poseTabs->tabText(i)));
        button->setCheckable(true);
        button->setChecked(i == poseTabs->currentIndex());
        group->addButton(button, i);
        layout->addWidget(button);
    }
    connect(group, &QButtonGroup::idClicked, this, [this](int i) {
        poseTabs->setCurrentIndex(i);
        properties->show();
        properties->raise();
        motionScroll->ensureWidgetVisible(poseTabs->tabBar());
        syncStages();
    });
    connect(poseTabs, &QTabWidget::currentChanged, this, [this, group](int i) {
        if (auto *button = group->button(i))
            button->setChecked(true);
        syncStages();
    });
    toolDivider(layout);
    for (auto name : {"reviewMotion", "exportMotion"}) {
        auto *source = motion->findChild<QPushButton *>(name);
        const bool review = source->objectName() == "reviewMotion";
        auto *button = new QPushButton(review ? "Revisar…" : "Exportar GLB…");
        button->setToolTip(source->text());
        button->setAccessibleName(source->text());
        button->setIcon(toolIcon(review ? "M4 12L9 17L20 6" : "M12 16V3M7 8L12 3L17 8M4 14V21H20V14"));
        source->hide();
        layout->addWidget(button);
        connect(button, &QPushButton::clicked, source, &QPushButton::click);
    }
    animationTools = primaryBar->insertWidget(mainSpacer, row);
    animationTools->setVisible(false);

    clipDock = new QDockWidget("Animaciones", this);
    clipDock->setObjectName("animationLibrary");
    clipDock->setFeatures(QDockWidget::NoDockWidgetFeatures);
    auto *panel = new QWidget;
    panel->setObjectName("clipPanel");
    auto *column = new QVBoxLayout(panel);
    auto *split = new QSplitter(Qt::Vertical);
    split->setObjectName("clipSplit");
    split->setChildrenCollapsible(false);
    split->setHandleWidth(7);
    column->addWidget(split, 1);
    split->addWidget(motion->findChild<QWidget *>("clipBrowser"));
    auto *lower = new QWidget;
    split->addWidget(lower);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    auto *bones = new QVBoxLayout(lower);
    bones->setContentsMargins(0, 0, 0, 0);
    auto *heading = new QLabel("Esqueleto");
    heading->setObjectName("skeletonTitle");
    bones->addWidget(heading);
    skeletonTree = new QTreeWidget;
    skeletonTree->setObjectName("skeletonTree");
    skeletonTree->setHeaderHidden(true);
    skeletonTree->setIndentation(13);
    skeletonTree->setUniformRowHeights(true);
    skeletonTree->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    skeletonTree->header()->setStretchLastSection(false);
    QList<QTreeWidgetItem *> joints;
    for (int i = 0; i < JointCount; ++i) {
        auto *item = new QTreeWidgetItem({boneNames[i]});
        item->setData(0, Qt::UserRole, i);
        joints << item;
    }
    for (int i = 0; i < JointCount; ++i) {
        if (parentJoint[i] < 0)
            skeletonTree->addTopLevelItem(joints[i]);
        else
            joints[parentJoint[i]]->addChild(joints[i]);
    }
    skeletonTree->expandToDepth(2);
    auto *joint = motion->findChild<QComboBox *>("joint");
    auto select = [this, joints](int index) {
        if (index < 0 || index >= joints.size())
            return;
        QSignalBlocker guard(skeletonTree);
        skeletonTree->setCurrentItem(joints[index]);
        skeletonTree->scrollToItem(joints[index]);
    };
    select(joint->currentIndex());
    connect(joint, &QComboBox::currentIndexChanged, this, select);
    auto selectBone = [this](QTreeWidgetItem *item) {
        if (!item || !animating || !duration(s.motion))
            return;
        poseTabs->setCurrentIndex(0);
        v->selectedBone = item->data(0, Qt::UserRole).toInt();
        v->showBones = true;
        sync();
        motionScroll->ensureWidgetVisible(poseTabs->tabBar());
    };
    connect(skeletonTree, &QTreeWidget::currentItemChanged, this, selectBone);
    connect(skeletonTree, &QTreeWidget::itemClicked, this, [this, selectBone](QTreeWidgetItem *item) {
        if (!v->showBones || poseTabs->currentIndex() != 0)
            selectBone(item);
    });
    bones->addWidget(skeletonTree, 1);
    clipDock->setWidget(panel);
    addDockWidget(Qt::LeftDockWidgetArea, clipDock);
    clipDock->hide();

    auto *box = static_cast<QVBoxLayout *>(motion->layout());
    motionHint = new QLabel;
    motionHint->setWordWrap(true);
    motionHint->setObjectName("motionHint");
    box->insertWidget(0, motionHint);
    startBody = new QPushButton("Ir a Cuerpo");
    startBody->setObjectName("startBody");
    box->insertWidget(1, startBody);
    connect(startBody, &QPushButton::clicked, this, [this] { openSpace("body"); });
}
void Studio::buildMenus() {
    auto *file = new QMenu("Archivo", this);
    auto *modify = new QMenu("Editar", this);
    auto *view = new QMenu("Vista", this);
    auto *places = new QMenu("Espacios", this);
    auto *mesh = new QMenu("Malla", this);
    mesh->setObjectName("meshMenu");
    auto *tools = new QMenu("Herramientas", this);
    windows = new QMenu("Ventana", this);
    auto *help = new QMenu("Ayuda", this);
    creationAction = new QAction("Personajes", this);
    objectAction = new QAction("Objetos", this);
    objectAction->setObjectName("objectMode");
    connect(creationAction, &QAction::triggered, this, [this] { switchEditor(false); });
    connect(objectAction, &QAction::triggered, this, [this] { switchEditor(true); });
    creationAction->setObjectName("creationMode");
    creationMenus = {mesh->menuAction(), tools->menuAction()};
    auto *bar = primaryBar = addToolBar("Principal");
    bar->setObjectName("main");
    bar->setMovable(false);
    radial = new RadialMenu(this);
    v->installEventFilter(this);
    auto *brand = new QToolButton;
    brand->setObjectName("brand");
    brand->setText("Genesis");
    brand->setIcon(windowIcon());
    brand->setIconSize({26, 26});
    brand->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    brand->setToolTip("Deylam Genesis · Abrir menú circular (Tab en el visor)");
    connect(brand, &QToolButton::clicked, this, [this] { openRadial(); });
    bar->addWidget(brand);
    bar->addSeparator();
    zoneMark = bar->addSeparator();
    QHBoxLayout *previewTools = nullptr;
    for (int i = 0; i < stages.size(); ++i) {
        const auto &stage = stages[i];
        auto *row = new QWidget;
        auto *box = new QHBoxLayout(row);
        box->setContentsMargins(0, 0, 0, 0);
        box->setSpacing(2);
        if (i)
            places->addSeparator();
        if (stage.spaces.size() > 1)
            places->addAction(stage.title)->setEnabled(false); // heading of the group
        for (const auto &[id, title] : stage.spaces) {
            auto *action = places->addAction(title, [this, id] { openSpace(id); });
            action->setCheckable(true);
            action->setObjectName("workspace_" + id);
            if (id == "headNeck") { // The row has seven spaces. The menu keeps the full name.
                action->setIconText("Cabeza");
                action->setToolTip(title);
            }
            spaces[id] = action;
            auto *button = new QToolButton;
            button->setDefaultAction(action);
            button->setProperty("zone", true);
            button->setFocusPolicy(Qt::NoFocus);
            box->addWidget(button);
        }
        const auto first = stage.spaces.first().first;
        if (first == "preview") {
            previewTools = box;
            row->setObjectName("previewTools");
        }
        recent << first;
        zoneRows << bar->addWidget(row);
        if (stage.menuOnly) {
            stageActions << nullptr;
            continue;
        }
        auto *open = new QAction(stage.title, this);
        if (first == "animation") {
            animationAction = open;
        } else
            bar->insertAction(zoneMark, open);
        connect(open, &QAction::triggered, this, [this, i, open] {
            if (open != animationAction || !animating)
                openStage(i);
        });
        open->setCheckable(true);
        open->setObjectName("stage_" + first);
        stageActions << open;
    }
    outfitAction = spaces.value("outfit");
    outfitAction->setToolTip("Vestimenta · V");
    auto *focus = new QWidget;
    focus->setObjectName("outfitFocus");
    auto *focusLayout = new QHBoxLayout(focus);
    focusLayout->setContentsMargins(0, 0, 0, 0);
    focusLayout->setSpacing(3);
    for (auto [region, label] : QList<QPair<QString, QString>>{
             {"full", "Conjunto"}, {"bust", "Torso"}, {"waist", "Cintura"}, {"boots", "Botas"}}) {
        auto *button = new QToolButton;
        button->setText(label);
        button->setObjectName("frame_" + region);
        button->setFocusPolicy(Qt::NoFocus);
        connect(button, &QToolButton::clicked, this, [this, region] {
            dispatch({{"command", "atelier.frame"}, {"region", region}});
        });
        focusLayout->addWidget(button);
    }
    outfitTools = bar->addWidget(focus);
    auto *options = new QWidget;
    options->setObjectName("outfitOptions");
    auto *optionsLayout = new QHBoxLayout(options);
    optionsLayout->setContentsMargins(0, 0, 0, 0);
    optionsLayout->setSpacing(5);
    auto option = [&](QString text, QString name) {
        auto *action = new QAction(text, this);
        action->setObjectName(name);
        auto *button = new QToolButton;
        button->setDefaultAction(action);
        button->setFocusPolicy(Qt::NoFocus);
        optionsLayout->addWidget(button);
        return action;
    };
    onlyClothes = option("Solo prendas", "onlyClothes");
    onlyClothes->setCheckable(true);
    connect(onlyClothes, &QAction::triggered, this, [this](bool on) {
        v->garmentsOnly = on;
        underClothes->setEnabled(!on);
        v->refresh();
    });
    underClothes = option("Ver piel cubierta", "underClothes");
    underClothes->setCheckable(true);
    underClothes->setToolTip("Mostrar la piel bajo la ropa para revisar si atraviesa la tela");
    connect(underClothes, &QAction::triggered, this, [this](bool on) {
        v->showUnderClothes = on;
        v->refresh();
    });
    exportOutfit = option("Exportar traje…", "exportOutfit");
    outfitRow = bar->addWidget(options);
    auto *pieceRow = new QWidget;
    pieceRow->setObjectName("pieceTools");
    objectRow = bar->addWidget(pieceRow);
    objectRow->setVisible(false);
    file->addAction(toolIcon("M14 3H5V21H19V8ZM14 3V8H19M12 11V17M9 14H15"), "Nuevo", QKeySequence::New,
                    [this] {
                        if (dispatch({{"command", "project.new"}}) && !objects && s.meshes.empty())
                            openStage(0);
                    })
        ->setObjectName("new");
    file->addAction("Inicio…", QKeySequence("Ctrl+Shift+H"), [this] { openHub(); })->setObjectName("openHub");
    file->addAction("Studio Animations…", QKeySequence("Ctrl+Shift+M"), [this] {
        showAnimationStudio(this, v->vulkanInstance(), projectsDirectory());
    })->setObjectName("openAnimationStudio");
    file->addAction("Nuevo personaje…", QKeySequence("Ctrl+Shift+N"), [this] { newCharacter(); })
        ->setObjectName("newCharacter");
    file->addAction("Nueva base…", [this] { newBase(); })->setObjectName("newBase");
    file->addAction(toolIcon(folderPath), "Abrir…", QKeySequence::Open, [this] {
        auto f = QFileDialog::getOpenFileName(this, "Abrir", {}, documentFilter());
        if (!f.isEmpty())
            dispatch({{"command", "project.open"}, {"path", f}});
    });
    file->addAction("Aplicar pieza desde archivo…", [this] {
        const auto filter = "Piezas Genesis (" + patterns(pieceSuffixes).join(' ') + ")";
        auto path = QFileDialog::getOpenFileName(this, "Aplicar pieza", {}, filter);
        if (!path.isEmpty())
            dispatch({{"command", "piece.apply"}, {"path", path}});
    });
    auto *saveProject = file->addAction(toolIcon(savePath), "Guardar", QKeySequence::Save, [this] { write(); });
    file->addAction(toolIcon("M12 3H4V21H20V13M10 14L11 10L19 2L22 5L14 13ZM17 4L20 7"), "Guardar como…", QKeySequence::SaveAs, [this] { write(true); });
    auto *import = file->addAction(toolIcon("M12 3V15M7 10L12 15L17 10M4 15V20H20V15"), "Importar", QKeySequence("Ctrl+I"), [this] {
        const auto files = QFileDialog::getOpenFileNames(this, "Importar objetos o piezas", {},
            "Modelos (*.dgo *.dgx *.obj *.fbx *.glb *.gltf);;Objetos y piezas Genesis (*.dgo *.dgx)");
        if (!files.isEmpty())
            dispatch({{"command", "scene.import"}, {"paths", A::fromStringList(files)}});
    });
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
    connect(exportOutfit, &QAction::triggered, this, [exportTo] { exportTo(false, true); });
    exportScene = file->addAction("Exportar escena…", QKeySequence("Ctrl+E"), [exportTo] { exportTo(false); });
    exportPiece = file->addAction("Exportar pieza activa…", [exportTo] { exportTo(true); });
    file->addAction("Exportar cuerpo base…", [exportTo] { exportTo(false, false, true); });
    file->addAction("Exportar vestuario…", [exportTo] { exportTo(false, true); });
    auto *capture = file->addAction("Capturar PNG…", [this] {
        auto f = QFileDialog::getSaveFileName(this, "Capturar", {}, "PNG (*.png)");
        if (!f.isEmpty())
            dispatch({{"command", "view.capture"}, {"path", f}});
    });
    file->addAction("Salir", QKeySequence::Quit, [this] { close(); });
    undo = modify->addAction("Deshacer", QKeySequence::Undo,
                             [this] { dispatch({{"command", "history.undo"}}); });
    redo = modify->addAction("Rehacer", QKeySequence("Ctrl+Shift+Z"),
                             [this] { dispatch({{"command", "history.redo"}}); });
    auto *spacer = new QWidget;
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    mainSpacer = bar->addWidget(spacer);
    auto *environments = new QActionGroup(this);
    for (auto *action : {animationAction, creationAction, outfitAction, objectAction}) {
        action->setCheckable(true);
        environments->addAction(action);
        bar->addAction(action);
        auto *button = bar->widgetForAction(action);
        button->setObjectName(action->objectName() + "Button");
        button->setProperty("environment", true);
    }
    for (auto *action : {undo, redo, saveProject})
        action->setToolTip(action->text() + " (" + action->shortcut().toString(QKeySequence::NativeText) + ")");
    undo->setIcon(toolIcon("M9 5L3 11L9 17M3 11H15C19 11 21 14 21 19"));
    redo->setIcon(toolIcon("M15 5L21 11L15 17M21 11H9C5 11 3 14 3 19"));
    themeSwitch = windows->addAction(QString(), [this] {
        if (!applyTheme(!lightTheme))
            return;
        settings.setValue("lightTheme", lightTheme);
        updateThemeButton();
        v->refresh();
        message(lightTheme ? "Alba de plata · Tema claro" : "Noche astral · Tema oscuro");
    });
    themeSwitch->setObjectName("themeSwitch");
    updateThemeButton();
    windows->addSeparator();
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
    edit->setIconText("Vértices");
    edit->setCheckable(true);
    edit->setToolTip("Editar vértices (Ctrl+Tab)");
    edit->setIcon(toolIcon("M5 5H7V7H5ZM17 5H19V7H17ZM5 17H7V19H5ZM17 17H19V19H17ZM7 6H17M6 7V17M18 7V17M7 18H17"));
    const QStringList moves{"G", "R", "S"}, moveNames{"Mover", "Rotar", "Escalar"},
        moveIcons{"M12 2V22M2 12H22M9 5L12 2 15 5M9 19L12 22 15 19M5 9L2 12 5 15M19 9L22 12 19 15",
                  "M20 10A8 8 0 1 0 19 17M20 4V10H14", "M4 14V20H10M14 4H20V10M4 20L20 4"};
    auto *toolRow = new QHBoxLayout(pieceRow);
    toolRow->setContentsMargins(0, 0, 0, 0);
    toolRow->setSpacing(3);
    auto pieceButton = [&](QAction *action) {
        auto *button = new QToolButton;
        button->setDefaultAction(action);
        button->setIconSize({17, 17});
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setFocusPolicy(Qt::NoFocus);
        toolRow->addWidget(button);
        pieceTools << button;
    };
    // The keys belong to the viewport. The menu shows them after a tab.
    for (int i = 0; i < moves.size(); ++i) {
        const auto op = moves[i];
        auto *action = tools->addAction(moveNames[i] + "\t" + op, [this, op] {
            v->requestActivate();
            v->begin(op);
        });
        action->setToolTip(moveNames[i] + " (" + op + ")");
        action->setIconText(moveNames[i]);
        action->setIcon(toolIcon(moveIcons[i]));
        pieceButton(action);
    }
    sculpt = tools->addAction("Esculpir\tB", [this] {
        v->setSculpt(!v->sculptMode);
        properties->show();
        properties->raise();
        v->requestActivate();
    });
    sculpt->setToolTip("Esculpir (B)");
    sculpt->setCheckable(true);
    sculpt->setIcon(toolIcon("M9 13L17 4Q19 2 21 4Q22 6 20 8L12 16M9 13Q5 12 5 16Q5 19 3 20Q12 22 12 16ZM9 13L12 16"));
    topologyMode = tools->addAction("Topología\tT", [this] {
        v->setTopology(!v->topologyMode);
        properties->show();
        properties->raise();
        v->requestActivate();
    });
    topologyMode->setToolTip("Topología (T)");
    topologyMode->setCheckable(true);
    topologyMode->setIcon(toolIcon("M3 6L11 3L21 6V18L13 21L3 18ZM3 12L12 15L21 12M11 3L12 15L13 21M3 6L12 9L21 6"));
    sculpt->setIconText("Esculpir");
    topologyMode->setIconText("Topología");
    toolRow->addSpacing(8);
    for (auto *action : {sculpt, edit, topologyMode})
        pieceButton(action);
    tools->addSeparator();
    anatomyMode = tools->addAction("Anatomía\tA", [this] {
        if (objects)
            return openSpace("body");
        v->setAnatomy(!v->anatomyMode);
        properties->show();
        properties->raise();
        v->requestActivate();
    });
    anatomyMode->setCheckable(true);
    identityMode = tools->addAction("Rostro\tI", [this] {
        if (objects)
            return openSpace("face");
        v->setIdentity(!v->identityMode);
        properties->show();
        properties->raise();
        v->requestActivate();
    });
    identityMode->setCheckable(true);
    strandsMode = tools->addAction("Cabello\tH", [this] {
        if (objects)
            return openSpace("hair");
        v->setStrands(!v->strandsMode);
        properties->show();
        properties->raise();
        v->requestActivate();
    });
    strandsMode->setCheckable(true);
    atelierMode = tools->addAction("Vestimenta\tV", [this] {
        openSpace(v->atelierMode ? "characters" : "outfit");
    });
    atelierMode->setCheckable(true);
    celestialMode = tools->addAction("Luz y material\tC", [this] {
        v->setCelestial(!v->celestialMode);
        if (objects && v->celestialMode)
            celestial->findChild<QTabWidget *>("surfaceTabs")->setCurrentIndex(2);
        properties->show();
        properties->raise();
        v->requestActivate();
    });
    celestialMode->setCheckable(true);
    celestialMode->setIconText("Materiales");
    celestialMode->setToolTip("Luz y materiales de la pieza activa (C)");
    celestialMode->setIcon(toolIcon("M3 9L8 4H16L21 9L12 21ZM3 9H21M12 21L8 9L12 4L16 9Z"));
    motionMode = tools->addAction("Animación\tM", [this] {
        if (objects)
            return openSpace("animation");
        v->setMotion(!v->motionMode);
        properties->show();
        properties->raise();
        v->requestActivate();
    });
    motionMode->setCheckable(true);
    for (int i = 0; i < cameraLabels.size(); ++i) {
        auto *action = view->addAction(cameraLabels[i], [this, i] {
            v->lookFrom(i);
            v->requestActivate();
        });
        action->setCheckable(true);
        action->setObjectName("view_" + QString::number(i));
        views << action;
    }
    quad = view->addAction(
        "4 vistas", [this, toggle] { toggle(v->limb().active ? &v->limb().quad : &s.quad)(); });
    quad->setCheckable(true);
    quad->setToolTip("Cuatro vistas a la vez");
    quad->setIcon(toolIcon("M4 4H20V20H4ZM12 4V20M4 12H20"));
    grid = view->addAction("Cuadrícula", toggle(&s.grid));
    grid->setCheckable(true);
    grid->setIcon(toolIcon("M3 3H21V21H3ZM9 3V21M15 3V21M3 9H21M3 15H21"));
    axes = view->addAction("Ejes", toggle(&s.axes));
    axes->setCheckable(true);
    axes->setIcon(toolIcon("M12 3V14L3 19M12 14L21 19M9 6L12 3L15 6M3 15V19H7M17 19H21V15"));
    auto *fit = view->addAction("Encuadrar", QKeySequence("F"), [this] {
        if (v->limb().active) {
            v->focusLimb(v->limb().angle);
            quad->setChecked(false);
            return;
        }
        s.frame(v->topologyMode && s.selection.object >= 0);
        v->refresh(false);
    });
    fit->setToolTip("Encuadrar · F");
    fit->setIcon(toolIcon("M4 9V4H9M15 4H20V9M20 15V20H15M9 20H4V15M9 9H15V15H9Z"));
    auto *lens = view->addAction("Cambiar perspectiva y ortográfica", [this] {
        auto &camera = v->limb().active ? v->limb().camera : s.cam;
        camera.ortho = !camera.ortho;
        v->refresh(false);
    });
    // Share the viewport actions so menu, toolbar and keyboard stay in sync.
    toolDivider(previewTools);
    auto *camera = new QToolButton;
    camera->setObjectName("previewCamera");
    camera->setText("Cámara");
    camera->setPopupMode(QToolButton::InstantPopup);
    auto *angles = new QMenu(camera);
    angles->addActions(views);
    angles->addSeparator();
    angles->addAction(lens);
    camera->setMenu(angles);
    previewTools->addWidget(camera);
    for (auto *action : {fit, quad, grid, axes}) {
        auto *button = new QToolButton;
        button->setDefaultAction(action);
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setAccessibleName(action->text());
        button->setFocusPolicy(Qt::NoFocus);
        previewTools->addWidget(button);
    }
    lens->setObjectName("lens");
    lens->setToolTip("Perspectiva u ortográfica");
    lens->setIcon(toolIcon("M3 7L9 4V20L3 17ZM9 4L21 8V16L9 20M9 12H21"));
    style->addItems({"Sólido", "Alambre", "Con aristas"});

    shading = new RadialMenu(this);
    shading->setAccessibleName("Modo de visualización");
    const QList<QIcon> icons{
        toolIcon("M12 2A10 10 0 1 0 12 22A10 10 0 1 0 12 2M6 11Q7 6 12 6"),
        toolIcon("M12 2L21 7V17L12 22L3 17V7ZM3 7L12 12L21 7M12 12V22M12 2V12L3 17M12 12L21 17"),
        toolIcon("M12 2L21 7V17L12 22L3 17V7ZM3 7L12 12L21 7M12 12V22")};
    for (int i = 0; i < style->count(); ++i) {
        auto *entry = new QAction(icons.at(i), style->itemText(i), shading);
        entry->setCheckable(true);
        entry->setChecked(style->currentIndex() == i);
        connect(style, &QComboBox::currentIndexChanged, entry, [entry, i](int n) { entry->setChecked(n == i); });
        connect(entry, &QAction::triggered, this, [this, entry, i] {
            style->setCurrentIndex(i);
            entry->setChecked(true);
            v->requestActivate();
        });
        shading->addStyle(entry);
    }
    // The corner of the viewport shows them. The box keeps the value for the rest of the window.
    style->setParent(this);
    style->hide();
    auto *shade = new QAction("Modo de visualización", this);
    shade->setToolTip("Modo de visualización");
    shade->setIcon(toolIcon("M21 12A9 9 0 1 1 3 12A9 9 0 1 1 21 12M12 3V21M12 8H20M12 13H21M12 18H18"));
    connect(shade, &QAction::triggered, this, [this] { shading->popup(QCursor::pos(), animating); });
    auto *lines = lineMenu(*v, this, [this](J j) { return dispatch(j); });
    lines->hide();
    inkMenu = new QAction("Líneas", this);
    inkMenu->setToolTip("Líneas anatómicas · Ctrl + Mayús + arrastre para dibujar");
    inkMenu->setIcon(toolIcon("M4 20Q6 12 11 13Q15 14 13 9Q12 5 20 4"));
    connect(inkMenu, &QAction::triggered, this, [lines] { lines->menu()->popup(QCursor::pos()); });
    connect(style, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (!busy && i >= 0) {
            s.style = QStringList{"solid", "wire", "edges"}[i];
            v->refresh();
        }
    });
    compare = view->addAction("Comparar", [this](bool on) {
        comparisonDock->setVisible(on);
        comparisonDock->raise();
    });
    compare->setCheckable(true);
    compare->setToolTip("Comparar con los dibujos");
    compare->setIcon(toolIcon("M4 4H20V20H4ZM12 2V22M7 15L9 10M15 10L17 15"));
    v->corner = {fit, quad, lens, shade, inkMenu, compare};
    for (auto *action : v->corner)
        connect(action, &QAction::changed, v, [this] {
            ++v->revision;
            v->requestUpdate();
        });
    library = new ObjectLibrary(*tree, *mesh, [this](J j) { return dispatch(j); }, [this] {
        v->setSculpt(true);
        v->requestActivate();
    });
    library->hide();
    auto *primitives = new QWidget;
    primitives->setObjectName("primitives");
    auto *buttons = new QHBoxLayout(primitives);
    buttons->setContentsMargins(0, 0, 0, 0);
    auto addButton = [&](QString label, QIcon icon, QAction *action = nullptr) {
        auto *button = new QToolButton;
        if (action)
            button->setDefaultAction(action);
        button->setText(label);
        button->setIcon(icon);
        button->setIconSize({18, 18});
        button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        button->setAccessibleName(label);
        buttons->addWidget(button);
        libraryTools << button;
        return button;
    };
    showLibrary = addButton("Biblioteca", toolIcon("M3 3H10V10H3ZM14 3H21V10H14ZM3 14H10V21H3ZM14 17H21M17.5 14V21",
                                                   "#8cddca", "#21695d"));
    showLibrary->setObjectName("showLibrary");
    showLibrary->setToolTip("Mostrar u ocultar las formas, la poción y la lista de piezas");
    showLibrary->setCheckable(true);
    connect(showLibrary, &QToolButton::clicked, this, [this](bool on) {
        scenePanel->setVisible(on);
        if (on)
            scenePanel->raise();
    });
    auto *staff = addButton("Báculo", toolIcon("M2 22L15 9M10 3Q8 12 21 14M21 14L22 10M16 2A3 3 0 1 0 16 8A3 3 0 1 0 16 2"));
    staff->setToolTip("Crear un Báculo del Alba de 1,83 m o probar su carga");
    staff->setObjectName("staffMenu");
    auto *elements = new QMenu(staff);
    elements->addSection("Crear Báculo del Alba");
    for (const auto &element : staffElements) {
        auto *action = elements->addAction(toolIcon("M12 2L19 12L12 22L5 12Z", element.color, element.color),
                                           element.name, this, [this, id = element.id] {
            dispatch({{"command", "staff.create"}, {"element", id}});
        });
        action->setObjectName("staff_" + element.id);
    }
    elements->addSeparator();
    auto *charge = elements->addAction("Previsualizar carga");
    charge->setCheckable(true);
    connect(charge, &QAction::toggled, this, [this](bool on) { v->setProperty("orbCharge", on); });
    staff->setMenu(elements);
    staff->setPopupMode(QToolButton::InstantPopup);
    auto *materials = addButton("Materiales", celestialMode->icon(), celestialMode);
    materials->setObjectName("objectMaterials");
    addButton("Importar", import->icon(), import);
    auto *output = addButton("Exportar", toolIcon("M12 15V3M7 8L12 3L17 8M4 15V20H20V15"));
    output->setObjectName("objectExport");
    output->setToolTip("Exportar escena, pieza activa o captura PNG");
    auto *menu = new QMenu(output);
    menu->addActions({exportScene, exportPiece, capture});
    output->setMenu(menu);
    output->setPopupMode(QToolButton::InstantPopup);
    objectTools = bar->insertWidget(mainSpacer, primitives);
    objectTools->setVisible(false);
    tools->addSeparator();
    tools->addAction("Biblioteca de piezas…", QKeySequence("Ctrl+Shift+B"), [this] { openPieces(); })
        ->setObjectName("openPieces");
    tools->addAction("Anatomía · 31 zonas…", [this] {
        openAtlas(this, s, path, [this](J j) { return run(j); });
    });
    tools->addAction("Mesa de referencias…", QKeySequence("Ctrl+Shift+G"), [this] { openReferenceStudio(); })
        ->setObjectName("referenceStudio");
    tools->addAction("Armar con piezas y colores…", [this] { assembleCharacter(); })->setObjectName("assembleCharacter");
    tools->addAction("Referencia suelta o lámina 2 × 2…", [this] { generateReferences(); });
    tools->addAction("IA multivista", QKeySequence("Ctrl+Shift+I"),
                     [this] { dispatch({{"command", "intelligence.mode"}}); });
    tools->addAction("Recalcular normales y validar", [this] {
        tabs->setCurrentIndex(1);
        dispatch({{"command", "mesh.validate"}}, true);
    });
    help->addAction("Controles", [this] {
        QMessageBox::information(
            this, "Deylam Genesis " GENESIS_VERSION,
            "V para vestuario · H para cabello · I para rostro · A para anatomía · T para "
            "topología · B para "
            "esculpir · Shift "
            "suaviza · Ctrl invierte · "
            "Alt + clic cambia "
            "de pieza\nCentro "
            "para orbitar · Shift + centro para desplazar · Rueda para acercar\nTab abre el menú circular · Ctrl+Tab para "
            "editar · Shift + clic para sumar vértices\nG mover · R rotar · S escalar · X/Y/Z "
            "restringir · Esc cancelar\nTeclado numérico 1/3/7 vistas · Ctrl + 1 trasera · 5 "
            "proyección · Punto enfocar\nImportación estática sin rig ni texturas.");
    });
    radial->addCategory(file, toolIcon(folderPath));
    radial->addCategory(modify, toolIcon("M4 20L5 15L17 3L21 7L9 19ZM14 6L18 10"));
    radial->addCategory(tools, toolIcon("M14 5A5 5 0 0 0 9 11L3 17L7 21L13 15A5 5 0 0 0 20 9L16 12L12 8L15 5Z"));
    radial->addCategory(mesh, toolIcon("M12 2L21 7V17L12 22L3 17V7ZM3 7L12 12L21 7M12 12V22"));
    radial->addCategory(places, toolIcon("M3 3H10V10H3ZM14 3H21V10H14ZM3 14H10V21H3ZM14 14H21V21H14Z"));
    radial->addCategory(view, toolIcon("M2 12Q12 -3 22 12Q12 27 2 12ZM15 12A3 3 0 1 1 9 12A3 3 0 1 1 15 12"));
    radial->addCategory(windows, toolIcon("M3 4H21V20H3ZM3 9H21M15 9V20"));
    radial->addCategory(help, toolIcon(helpPath));
}
void Studio::buildPanels() {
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
    setTabPosition(Qt::RightDockWidgetArea, QTabWidget::North);
    auto *sceneContent = new QWidget;
    auto *sceneLayout = new QVBoxLayout(sceneContent);
    sceneLayout->setContentsMargins(0, 0, 0, 0);
    sceneLayout->setSpacing(0);
    sceneLayout->addWidget(library);
    tree->setObjectName("panel");
    tree->setMinimumHeight(108);
    sceneLayout->addWidget(tree, 1);
    auto *sceneScroll = new QScrollArea;
    sceneScroll->setFrameShape(QFrame::NoFrame);
    sceneScroll->setWidgetResizable(true);
    sceneScroll->setMinimumWidth(220);
    sceneScroll->setWidget(sceneContent);
    sceneScroll->viewport()->installEventFilter(library);
    scenePanel = dock("Escena", sceneScroll, Qt::RightDockWidgetArea);
    connect(scenePanel, &QDockWidget::visibilityChanged, this, [this](bool on) {
        if (objects)
            showLibrary->setChecked(on);
    });
    connect(tree, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem *item) {
        if (objects && !busy)
            closedGroups.insert(item->data(0, Qt::UserRole + 1).toString());
    });
    connect(tree, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem *item) {
        if (objects && !busy)
            closedGroups.remove(item->data(0, Qt::UserRole + 1).toString());
    });
    connect(tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *node, int) {
        if (objects && !busy && node->parent() && s.selection.object >= 0 && s.active().visible)
            dispatch({{"command", "camera.frame"}, {"activeOnly", true}});
    });
    tree->viewport()->installEventFilter(this);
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
        if (!v->selectedPieces.contains(s.meshes.at(id).name))
            v->selectedPieces.clear();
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
        v->selectedPieces.clear();
        s.meshes[i].visible = node->checkState(0) == Qt::Checked;
        history.record(old, s, "Visibilidad");
        changed();
        QTimer::singleShot(0, this, [this] { sync(); });
    });
    auto *panel = new QWidget;
    auto *layout = new QVBoxLayout(panel);
    objectPanel = new ObjectInspector(*parts, [this](J j) {
        return j["command"] == "object.delete" && !v->selectedPieces.isEmpty() ? deletePieces() : dispatch(j);
    },
                                      [this] { celestialMode->trigger(); });
    layout->addWidget(objectPanel);
    layout->addWidget(active);
    transforms = new Section("pieceTransform", "Transformación");
    layout->addWidget(transforms);
    auto *g = new QGridLayout;
    transforms->content->addLayout(g);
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
        l->setProperty("axis", i);
        g->addWidget(l, 0, i + 1);
        axisLabels[i] = new QLabel;
        g->addWidget(axisLabels[i], i + 1, 0);
    }
    for (int i = 0; i < 9; i++) {
        auto *b = fields[i] = spin(4);
        g->addWidget(b, i / 3 + 1, i % 3 + 1);
        connect(b, &QDoubleSpinBox::editingFinished, this, [this, i, b] {
            if (busy || s.edit || s.selection.object < 0)
                return;
            auto t = s.active().transform;
            V x = i < 3 ? t.position : i < 6 ? t.rotation : t.scale;
            const double units = objects && i < 3 ? 100. : 1.;
            const auto value = b->value() / units;
            if (qAbs(x[i % 3] - value) <= (objects && i >= 3 && i < 6 ? .005 : .00005))
                return;
            if (objects && i >= 6 && uniform->isChecked() && x[i % 3] != 0)
                x *= value / x[i % 3];
            else
                x[i % 3] = value;
            if (!dispatch({{"command", "object.set"},
                           {QStringList{"position", "rotation", "scale"}[i / 3], arr(x)}}))
                sync();
        });
    }
    uniform = new QCheckBox("Mantener proporciones");
    uniform->setObjectName("uniformScale");
    uniform->setChecked(true);
    uniform->setToolTip("Cambiar los tres ejes de escala en la misma proporción");
    transforms->content->addWidget(uniform);
    vertexTools = new QWidget;
    auto *vertexLayout = new QVBoxLayout(vertexTools);
    vertexLayout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(vertexTools);
    vertexLayout->addWidget(mirror);
    connect(mirror, &QCheckBox::clicked, this, [this](bool b) { s.sym = b; });
    auto *hint = new QLabel("Desplazar vértices · XYZ");
    hint->setObjectName("sub");
    vertexLayout->addWidget(hint);
    auto *row = new QHBoxLayout;
    vertexLayout->addLayout(row);
    for (auto &b : offset) {
        b = spin(4);
        row->addWidget(b);
    }
    auto *apply = new QPushButton("Aplicar desplazamiento");
    vertexLayout->addWidget(apply);
    connect(apply, &QPushButton::clicked, this, [this] {
        dispatch({{"command", "mesh.move_vertices"},
                  {"offset", A{offset[0]->value(), offset[1]->value(), offset[2]->value()}}});
    });
    layout->addStretch();
    brushes = new BrushPanel(*v);
    auto *propertyScroll = new QScrollArea;
    propertyScroll->setFrameShape(QFrame::NoFrame);
    propertyScroll->setWidgetResizable(true);
    propertyScroll->setWidget(panel);
    inspector->addWidget(propertyScroll);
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
    motionScroll = new QScrollArea;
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
    auto addReachPanel = [this](bool lower) {
        auto *panel = new ReachPanel(*v, [this](J j) { return dispatch(j); }, lower);
        auto *scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidget(panel);
        inspector->addWidget(scroll);
        return panel;
    };
    arms = addReachPanel(false);
    legs = addReachPanel(true);
    properties = dock("Propiedades", inspector, Qt::RightDockWidgetArea);
    auto *refs = new QWidget;
    auto *gridLayout = new QGridLayout(refs);
    side->addItems(cameraLabels.first(4));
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
    auto *generate = new QPushButton("Mesa de referencias…");
    generate->setToolTip("Origen, ocho vistas y su lugar en el modelo · Ctrl+Shift+G");
    connect(generate, &QPushButton::clicked, this, [this] { openReferenceStudio(); });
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
    studyDock = dock("Estudio", tabs, Qt::BottomDockWidgetArea);
    // The plates of the AI tab follow it. A closed drawer takes them out of the viewport.
    auto plates = [this] {
        v->comparePlates = !objects && !studyDock->isHidden() && tabs->currentWidget() == intelligence;
        v->refresh(false);
    };
    connect(tabs, &QTabWidget::currentChanged, this, plates);
    connect(studyDock, &QDockWidget::visibilityChanged, this, plates);
    comparison = new ComparisonPanel(*v, [this](J j) { return run(j); });
    guides->addWidget(comparison);
    const auto table = [this] { openReferenceStudio(); };
    faceRefs = new PortraitReferences(*v, [this](J j) { return dispatch(j); }, PortraitReferences::Face, table);
    guides->addWidget(faceRefs);
    expressionRefs = new PortraitReferences(*v, [this](J j) { return dispatch(j); }, PortraitReferences::Expression, table);
    guides->addWidget(expressionRefs);
    hairRefs = new PortraitReferences(*v, [this](J j) { return dispatch(j); }, PortraitReferences::Hair, table);
    guides->addWidget(hairRefs);
    garmentRefs = new PortraitReferences(*v, [this](J j) { return dispatch(j); }, PortraitReferences::Garment, table);
    guides->addWidget(garmentRefs);
    guides->addWidget(hands->reference);
    guides->addWidget(feet->reference);
    guides->addWidget(torso->reference);
    guides->addWidget(headNeck->reference);
    guides->addWidget(arms->reference);
    guides->addWidget(legs->reference);
    comparisonDock = dock("Comparación", guides, Qt::LeftDockWidgetArea);
    connect(guides, &QStackedWidget::currentChanged, this, [this] { fitGuides(); });
    connect(comparisonDock, &QDockWidget::visibilityChanged, this,
            [this] { compare->setChecked(!comparisonDock->isHidden()); });
    windows->addSeparator();
    apart = windows->addAction("Escena en un panel aparte", [this](bool on) { separateScene(on); });
    apart->setCheckable(true);
    windows
        ->addAction("Restablecer disposición",
                    [this] {
                        if (animating) {
                            animationLayout();
                            return;
                        }
                        if (objects) {
                            libraryOpen = true;
                            arrangeObjects();
                            return;
                        }
                        showTimeline(false);
                        arrange();
                        comparisonDock->setVisible(guides->currentWidget() != comparison);
                        sync();
                    })
        ->setObjectName("resetLayout");
    // Wait until the panels settle before looking at their tabs.
    for (auto *dock : {properties, scenePanel}) {
        auto later = [this] { QTimer::singleShot(0, this, [this] { trimTitles(); }); };
        connect(dock, &QDockWidget::visibilityChanged, this, later);
        connect(dock, &QDockWidget::topLevelChanged, this, later);
        connect(dock, &QDockWidget::dockLocationChanged, this, later);
    }
    arrange();
    buildAnimationTools();
    creationMenus << apart << scenePanel->toggleViewAction() << comparisonDock->toggleViewAction();
}
} // namespace deylam
