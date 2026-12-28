#include "uifont.h"
#include <optional>
#include "atlasdialog.h"
#include "connection.h"
#include "live.h"
#include "comparisonpanel.h"
#include "intelligencepanel.h"
#include "referencedialog.h"
#include "references.h"
#include "motionpanel.h"
#include "motion.h"
#include "celestialpanel.h"
#include "objectpanel.h"
#include "staff.h"
#include "section.h"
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
#include "reachpanel.h"
#include "appearance.h"
#include "iconstyle.h"
#include "radialmenu.h"
#include "topologypanel.h"
#include <QtWidgets>
using namespace deylam;
// Stages of the work with their spaces, in the order of the toolbars.
struct Stage {
    QString title;
    QList<std::pair<QString, QString>> spaces;
    bool menuOnly = false;
};
static const QList<Stage> stages{
    {"Cuerpo",
     {{"body", "Proporciones"},
      {"torso", "Torso"},
      {"headNeck", "Cabeza y cuello"},
      {"arms", "Brazos"},
      {"hands", "Manos"},
      {"legs", "Piernas"},
      {"feet", "Pies"}}},
    {"Cabeza", {{"face", "Rostro"}, {"expression", "Expresión"}, {"hair", "Cabello"}}},
    {"Vestimenta", {{"outfit", "Vestimenta"}}, true},
    {"Animación", {{"animation", "Movimiento"}, {"rig", "Rig"}}},
    {"Vista final", {{"preview", "Personaje"}, {"material", "Luz y material"}}, true}};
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
    QDockWidget *properties = nullptr, *scenePanel = nullptr;
    IdentityPanel *identity;
    QAction *identityMode, *strandsMode;
    QAction *motionMode;
    MotionPanel *motion;
    IntelligencePanel *intelligence;
    ComparisonPanel *comparison;
    QDockWidget *comparisonDock;
    QDockWidget *studyDock;
    int drawer = -1; // tab of the study before the timeline, -1 when it was closed
    QAction *celestialMode;
    CelestialPanel *celestial;
    QAction *atelierMode;
    AtelierPanel *atelier;
    StrandPanel *strands;
    AnatomyPanel *anatomy;
    LimbPanel *hands, *feet;
    TorsoPanel *torso, *headNeck;
    ReachPanel *arms, *legs;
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
    int stage = 0;
    QStringList recent; // space where each stage was left
    QList<QAction *> stageActions, zoneRows, views;
    QAction *compare, *apart, *undo, *redo;
    QAction *creationAction, *animationAction, *objectAction, *animationTools, *objectTools, *mainSpacer;
    QAction *outfitAction, *outfitTools, *outfitRow, *onlyClothes, *underClothes, *exportOutfit;
    bool comparingOutfit = false;
    QToolBar *primaryBar, *modelTools;
    QToolButton *toggleTools, *themeSwitch;
    QWidget *viewportContainer;
    QDockWidget *clipDock;
    QTreeWidget *skeletonTree;
    QScrollArea *motionScroll;
    QTabWidget *poseTabs;
    QToolButton *studyButton;
    QLabel *motionHint;
    QPushButton *startBody;
    QList<QAction *> creationMenus;
    bool animating = false;
    QByteArray creationLayout;
    QString creationSpace = "body";
    Camera creationCamera;
    QString creationStyle;
    bool creationQuad = false;
    // View and the panels keep references to the active scene. Exchange its
    // contents and the corresponding document state, never the View itself.
    struct Document {
        Scene scene;
        History history;
        QString path;
        bool dirty = false;
    } parked;
    bool objects = false;
    bool characterComparison = false;
    QComboBox *parts = new QComboBox;
    ObjectInspector *objectPanel;
    ObjectLibrary *library;
    Section *transforms;
    QWidget *vertexTools;
    QCheckBox *uniform;
    QLabel *axisLabels[3];
    QAction *objectRow, *inkMenu, *exportPiece, *exportScene;
    QToolButton *showLibrary;
    QList<QToolButton *> pieceTools, libraryTools;
    void resizeEvent(QResizeEvent *event) override {
        QMainWindow::resizeEvent(event);
        for (auto *button : pieceTools)
            button->setToolButtonStyle(width() < 1330 ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
        for (auto *button : libraryTools)
            button->setToolButtonStyle(width() < (button == showLibrary ? 1080 : 1220)
                                           ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    }
    QByteArray beforeObjects;
    bool libraryOpen = true;
    QSet<QString> closedGroups;
    void arrangeObjects() {
        modelTools->hide();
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
    void objectLayout(bool on) {
        if (on)
            beforeObjects = saveState(layoutVersion);
        else
            libraryOpen = !scenePanel->isHidden();
        modelTools->toggleViewAction()->setVisible(!on);
        apart->setVisible(!on);
        toggleTools->setVisible(!on && !automation);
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
    void exchangeDocuments() {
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
        objects = !objects;
        resetView();
        objectLayout(objects);
        restoreComparison = !objects && characterComparison;
        comparisonDock->setVisible(restoreComparison);
    }
    void switchEditor(bool wantObjects) {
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
    void buildAnimationTools() {
        poseTabs = motion->findChild<QTabWidget *>("motionTabs");
        auto *row = new QWidget;
        row->setObjectName("animationTools");
        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(4);
        auto *group = new QButtonGroup(row);
        const QStringList names{"Pose FK", "Pose IK", "Manos", "Pies", "Física"};
        for (int i = 0; i < poseTabs->count(); ++i) {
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
        for (auto name : {"reviewMotion", "exportMotion"}) {
            auto *source = motion->findChild<QPushButton *>(name);
            auto *button = new QPushButton(source->text());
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
        column->addWidget(motion->findChild<QWidget *>("clipBrowser"));
        auto *heading = new QLabel("Esqueleto");
        heading->setObjectName("skeletonTitle");
        column->addWidget(heading);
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
        column->addWidget(skeletonTree, 1);
        column->setAlignment(Qt::AlignTop);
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
    void animationLayout() {
        modelTools->hide();
        comparisonDock->hide();
        scenePanel->hide();
        for (auto *bar : findChildren<QToolBar *>(Qt::FindDirectChildrenOnly))
            if (bar != modelTools)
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
        resizeDocks({clipDock, properties}, {265, 338}, Qt::Horizontal);
        resizeDocks({studyDock}, {height() / 4}, Qt::Vertical);
    }
    void syncEnvironment() {
        if (animating != v->motionMode) {
            animating = v->motionMode;
            if (animating)
                creationLayout = saveState(layoutVersion);
            animationTools->setVisible(animating);
            for (auto *action : creationMenus)
                action->setVisible(!animating);
            toggleTools->setVisible(!animating && !automation);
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
                primaryBar->insertAction(mainSpacer, action);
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
        clipDock->findChild<QLabel *>("skeletonTitle")->setVisible(ready);
        motionHint->setVisible(!active);
        motionHint->setText(ready ? "Elige Crear clip a la izquierda para empezar desde la pose base, o importa una captura BVH."
                                  : "Para animar, crea un cuerpo en Personajes o abre un proyecto con un personaje editable.");
        startBody->setVisible(s.meshes.empty());
    }
    void openSpace(const QString &name) {
        if (!dispatch({{"command", "workspace.set"}, {"name", name}}))
            sync();
        v->requestActivate();
    }
    void openStage(int i) {
        // Extremities need a linked body. Without one the stage starts over.
        openSpace(motionReady(s) ? recent[i] : stages[i].spaces.first().first);
    }
    // Keep the last character space for each stage while editing a mesh.
    void syncStages() {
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
            zoneRows[i]->setVisible(active && !stages[i].menuOnly && stages[i].spaces.size() > 1);
        }
        for (auto it = spaces.begin(); it != spaces.end(); ++it)
            it.value()->setChecked(it.key() == space);
    }
    void syncViews() {
        const auto labels = v->viewLabels();
        for (int i = 0; i < views.size(); ++i) {
            const auto label = labels.value(i);
            views[i]->setVisible(!label.isEmpty());
            views[i]->setText(label);
            views[i]->setIconText(label == "Tres cuartos" ? "3/4" : label);
            views[i]->setChecked(i == v->viewIndex());
        }
    }
    QString spaceTitle() const {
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
    // The timeline opens the lower drawer and leaves it as it was.
    void showTimeline(bool on) {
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
    // The comparison takes more room than the guide of a zone. Each page opens with its own width,
    // or with the one that the user gave it by dragging the edge.
    QMap<QWidget *, int> pageWidths;
    bool dragging = false;
    bool event(QEvent *e) override {
        if (e->type() == QEvent::MouseButtonPress)
            dragging = isSeparator(static_cast<QMouseEvent *>(e)->position().toPoint());
        const bool handled = QMainWindow::event(e);
        if (e->type() == QEvent::MouseButtonRelease && dragging && !comparisonDock->isHidden() &&
            !comparisonDock->isFloating())
            pageWidths[guides->currentWidget()] = comparisonDock->width();
        return handled;
    }
    void fitGuides() {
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
    // First layout of the window, also used to recover it.
    void arrange() {
        for (auto *bar : findChildren<QToolBar *>(Qt::FindDirectChildrenOnly))
            bar->show();
        for (auto *dock : {properties, scenePanel, studyDock, comparisonDock})
            dock->setFloating(false);
        modelTools->hide();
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
    void separateScene(bool on) {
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
    // A tab already names its panel. The title bar returns when the panel stands alone.
    void trimTitles() {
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
    void workspace(QString name) {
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
            require(!busy && !QApplication::activeModalWidget() && v->tool.isEmpty() && !v->stroke &&
                        v->dragKnot < 0 && v->corners.empty() && !QApplication::mouseButtons(),
                    "Termina la operación en curso en el editor");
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
    // Raise it when the panels change. A saved layout of another version is discarded.
    static constexpr int layoutVersion = 1;
    QList<QToolButton *> sectionHeaders() const {
        return inspector->findChildren<QToolButton *>(QRegularExpression("^section_"));
    }
    // Hiding the panels calls back into the window. Do it while its members are alive.
    ~Studio() override { hide(); }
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
        auto *canvas = new QWidget;
        toggleTools = new QToolButton(canvas);
        auto *row = new QHBoxLayout(canvas);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(0);
        toggleTools->setObjectName("toggleTools");
        toggleTools->setFocusPolicy(Qt::NoFocus);
        toggleTools->setFixedSize(22, 24);
        toggleTools->setIconSize({14, 14});
        toggleTools->setVisible(!automation);
        auto *edge = new QVBoxLayout;
        edge->addSpacing(10);
        edge->addWidget(toggleTools);
        edge->addStretch();
        row->addLayout(edge);
        viewportContainer = QWidget::createWindowContainer(v);
        viewportContainer->setMinimumSize(360, 260);
        row->addWidget(viewportContainer, 1);
        setCentralWidget(canvas);
        v->info = [this](QString msg) { message(msg); };
        v->changed = [this] { sync(); };
        v->moved = [this] {
            syncViews();
            if (!objects && !animating && !v->motionMode && !v->atelierMode) {
                creationCamera = s.cam;
                creationQuad = s.quad;
                creationStyle = s.style;
            }
        };
        v->commit = [this](Scene old, QString label) { record(old, label); };
        buildMenus();
        buildPanels();
        statusBar()->addWidget(stats, 1);
        auto *study = studyButton = new QToolButton;
        study->setDefaultAction(studyDock->toggleViewAction());
        study->setToolTip("Referencias, consola, historial, IA multivista y línea de tiempo");
        study->setFocusPolicy(Qt::NoFocus);
        statusBar()->addPermanentWidget(study);
        statusBar()->addPermanentWidget(fps);
        if (!automation) {
            restoreGeometry(settings.value("geometry").toByteArray());
            restoreState(settings.value("layout").toByteArray(), layoutVersion);
            libraryOpen = settings.value("objectLibraryOpen", true).toBool();
            // Older layouts always included the full modelling toolbar.
            modelTools->setVisible(settings.value("toolsExpanded", false).toBool());
            if (const int width = settings.value("comparisonWidth").toInt())
                pageWidths[comparison] = width;
            trimTitles();
            for (auto *header : sectionHeaders())
                header->setChecked(
                    settings.value("sections/" + header->objectName(), header->isChecked()).toBool());
            s.grid = settings.value("grid", true).toBool();
            s.style = settings.value("style", "solid").toString();
        }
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
        if (!canDeletePiece() || s.selection.object < 0 || !v->selectedPieces.contains(s.active().name))
            v->selectedPieces.clear();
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
        syncStages();
        syncViews();
        motionMode->setChecked(v->motionMode);
        motion->sync();
        syncEnvironment();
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
            auto *whole = v->legs.active ? legs : arms;
            const bool reach = v->limb().reach;
            auto *reference = reach                   ? whole->reference
                              : v->limb().upperBody ? upper->reference
                                                    : panel->reference;
            if (guides->currentWidget() != reference) {
                if (guides->currentWidget() == comparison)
                    restoreComparison = !comparisonDock->isHidden();
                guides->setCurrentWidget(reference);
            }
            comparisonDock->setWindowTitle(QString(v->headNeck.active ? "Cabeza y cuello" :
                                               v->torso.active ? "Torso" : v->arms.active ? "Brazos" :
                                               v->legs.active ? "Piernas" : v->foot.active ? "Pies" : "Manos") +
                                           (v->limb().volume ? " · Volumen" : " · Referencia"));
            if (reach) whole->sync();
            else if (v->limb().upperBody) upper->sync();
            else panel->sync();
        } else if (guides->currentWidget() != comparison) {
            guides->setCurrentWidget(comparison);
            comparisonDock->setWindowTitle("Comparación");
            if (!restoreComparison)
                comparisonDock->hide();
        }
        if (comparingBody != v->bodyMode || comparingOutfit != v->atelierMode) {
            comparingOutfit = v->atelierMode;
            comparingBody = v->bodyMode;
            comparison->configure(comparingOutfit, {}, false, comparingBody);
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
        const int page = v->motionMode                          ? 8
                         : v->celestialMode                     ? 7
                         : v->atelierMode                       ? 6
                         : v->strandsMode                       ? 5
                         : v->identityMode                      ? 4
                         : v->headNeck.active && !v->sculptMode ? 12
                         : v->torso.active && !v->sculptMode    ? 11
                         : v->limb().reach && !v->sculptMode    ? (v->legs.active ? 14 : 13)
                         : v->limb().active && !v->sculptMode   ? (v->foot.active ? 10 : 9)
                         : v->anatomyMode                       ? 3
                         : v->topologyMode                      ? 2
                         : v->sculptMode                        ? 1
                                                                : 0;
        if (inspector->currentIndex() != page) {
            inspector->setCurrentIndex(page);
            properties->raise();
        }
        brushes->sync();
        setWindowTitle(
            QString("%1%2  —  Deylam Genesis  " GENESIS_VERSION)
                .arg(dirty ? "* " : "", path.isEmpty() ? "Sin título" : QFileInfo(path).fileName()));
        const int scrollPosition = objects ? tree->verticalScrollBar()->value() : 0;
        const auto selected = objects && tree->currentItem() ? tree->currentItem()->text(0) : QString{};
        tree->clear();
        QMap<QString, QTreeWidgetItem *> roots;
        const int firstObject = v->isolatingHair() ? firstLock(s) : 0;
        const auto &displayed = v->display().meshes;
        int vertices = 0, faces = 0;
        for (int i = firstObject; i < displayed.size(); i++) {
            const auto &m = s.meshes.at(i);
            auto key = m.parent.isEmpty() ? QString("Escena") : m.parent;
            if (!roots.contains(key)) {
                // Projects keep the first name of this group.
                auto *root = new QTreeWidgetItem(tree, {key == "Identidad" ? "Rostro" : key.section('/', -1)});
                root->setData(0, Qt::UserRole, -1);
                if (objects)
                    root->setData(0, Qt::UserRole + 1, key);
                root->setExpanded(objects ? !closedGroups.contains(key)
                                          : (key != "Vestuario" && key != "Identidad" && key != "Cabello") ||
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
            if (i == s.selection.object) {
                if (objects && selected != m.name) {
                    roots[key]->setExpanded(true);
                    closedGroups.remove(key);
                }
                tree->setCurrentItem(node);
            }
        }
        if (objects) {
            library->sync(s);
            if (tree->currentItem() && selected != tree->currentItem()->text(0))
                tree->scrollToItem(tree->currentItem());
            else
                tree->verticalScrollBar()->setValue(scrollPosition);
        }
        timeline->clear();
        for (int i = 0; i < history.items.size(); i++)
            timeline->addItem((i < history.cursor ? "✓  " : "    ") + history.items[i].label);
        timeline->setCurrentRow(history.cursor - 1);
        undo->setEnabled(history.cursor > 0);
        redo->setEnabled(history.cursor < history.items.size());
        bool has = s.selection.object >= 0;
        active->setText(has ? s.active().name : "Sin selección");
        Transform t = has ? s.active().transform : Transform{};
        for (int i = 0; i < 9; i++) {
            fields[i]->setEnabled(has && !s.edit);
            fields[i]->setDecimals(objects && i < 6 ? 2 : 4);
            const auto limit = objects && i < 3 ? 1000000 : 10000;
            fields[i]->setRange(-limit, limit);
            fields[i]->setSingleStep(objects ? (i < 3 ? .1 : i < 6 ? 1 : .05) : .01);
            fields[i]->setValue((i < 3 ? t.position * (objects ? 100.f : 1.f) : i < 6 ? t.rotation : t.scale)[i % 3]);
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
        const auto selectedText = !v->selectedPieces.isEmpty()
                                    ? QString("%1 piezas seleccionadas").arg(v->selectedPieces.size())
                                    : objects && !s.edit
                                    ? (has ? "Pieza activa  ·  " + s.active().name : QString("Sin selección"))
                                    : QString("%1 seleccionados").arg(s.selection.vertices.size());
        stats->setText(
            QString("   %1    |    %2    |    %3 vértices    |    %4 caras    |    %5")
                .arg(v->isolatingHair() ? "Solo cabello" : spaceTitle())
                .arg(objects ? (objectCount == 1 ? "1 pieza" : QString("%1 piezas").arg(objectCount))
                             : (objectCount == 1 ? "1 objeto" : QString("%1 objetos").arg(objectCount)))
                .arg(vertices)
                .arg(faces)
                .arg(selectedText));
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
    bool isObjectProject(const Scene &scene) const {
        return scene.meshes.empty() ? objects : scene.anatomy.profile.isEmpty();
    }
    void resetView() {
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
    void openDocument(const Scene &next, QString file) {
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
            return {{"workspace", objects ? "objects" : v->workspace()}};
        }
        // Importing into a blank character document still allows a custom body
        // to be bound. Never append primitives or props to a linked character.
        if (!objects && (c == "mesh.create" || c == "staff.create" || c == "potion.create" ||
                         (c == "scene.import" && !s.anatomy.profile.isEmpty())))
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
            require(file.endsWith(".dgen"), "Usa .dgen");
            require(parked.path.isEmpty() || QFileInfo(parked.path) != QFileInfo(file),
                    "El otro espacio usa ese archivo. Guarda el proyecto con otro nombre.");
            save(s, file, v->supportsGrab() ? snap() : QImage());
            path = file;
            dirty = false;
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
            record(old, objects ? labels.value(c, c) : c);
        }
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
        e->accept();
    }
    QMenu *windows;
    RadialMenu *radial, *shading;
    void openRadial() {
        if (!v->tool.isEmpty() || v->stroke)
            return;
        const auto cursor = QCursor::pos();
        const QRect area(v->mapToGlobal(QPoint()), v->size());
        radial->popup(area.contains(cursor) ? cursor : area.center(), animating);
    }
    bool canDeletePiece() const {
        return objects && !s.edit && !v->sculptMode && !v->topologyMode && !v->drawing &&
               !v->stroke && v->tool.isEmpty();
    }
    std::optional<QPoint> boxStart;
    void cancelBox() {
        boxStart.reset();
        v->selectionBox = {};
        v->refresh(false);
    }
    QString pieceLabel() const {
        return v->selectedPieces.isEmpty() ? QString("«%1»").arg(s.meshes.at(s.selection.object).name)
                                            : QString("%1 piezas").arg(v->selectedPieces.size());
    }
    bool deletePieces() {
        if (!canDeletePiece() || s.selection.object < 0)
            return false;
        if (v->selectedPieces.isEmpty())
            return dispatch({{"command", "object.delete"}, {"object", s.active().name}});
        return dispatch({{"command", "object.delete"},
                         {"objects", QJsonArray::fromStringList(v->selectedPieces.values())}});
    }
    void pieceMenu(QPoint pos) {
        if (s.selection.object < 0)
            return;
        const auto name = s.active().name;
        const auto group = v->selectedPieces;
        auto *menu = new QMenu(this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        menu->addAction(QMainWindow::style()->standardIcon(QStyle::SP_DialogDiscardButton),
                        "Eliminar " + pieceLabel().replace("&", "&&"), this, [this, name, group] {
            if (s.selection.object >= 0 && s.active().name == name && v->selectedPieces == group)
                deletePieces();
        });
        menu->popup(pos);
    }
    bool eventFilter(QObject *watched, QEvent *event) override {
        if (watched == v && boxStart) {
            if (!canDeletePiece() || event->type() == QEvent::FocusOut ||
                event->type() == QEvent::KeyPress || event->type() == QEvent::MouseButtonPress) {
                cancelBox();
                if (event->type() == QEvent::KeyPress || event->type() == QEvent::MouseButtonPress)
                    return true;
            } else if (event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonRelease) {
                auto *mouse = static_cast<QMouseEvent *>(event);
                const auto start = *boxStart;
                const auto end = mouse->position().toPoint();
                const auto pane = v->at(start);
                const bool drag = (end - start).manhattanLength() >= QApplication::startDragDistance();
                const auto box = QRect(start, end).normalized().intersected(pane.rect);
                if (event->type() == QEvent::MouseMove) {
                    v->selectionBox = drag ? box : QRect{};
                    v->refresh(false);
                } else if (mouse->button() == Qt::LeftButton) {
                    cancelBox();
                    const bool shift = mouse->modifiers().testFlag(Qt::ShiftModifier);
                    if (drag)
                        v->selectBox(pane, box, shift);
                    else if (shift) {
                        auto names = v->selectedPieces;
                        if (s.selection.object >= 0)
                            names.insert(s.active().name);
                        const int hit = surface(v->display(), pane, start).object;
                        if (hit >= 0) {
                            const auto name = s.meshes.at(hit).name;
                            if (!names.remove(name))
                                names.insert(name);
                        }
                        v->selectPieces(names);
                    } else {
                        v->selectedPieces.clear();
                        v->pick(start, false);
                    }
                }
                return true;
            }
        }
        if (watched == v && event->type() == QEvent::KeyPress && canDeletePiece() &&
            static_cast<QKeyEvent *>(event)->matches(QKeySequence::SelectAll)) {
            QSet<QString> names;
            for (const auto &mesh : std::as_const(s.meshes))
                if (mesh.visible)
                    names.insert(mesh.name);
            v->selectPieces(names);
            return true;
        }
        if (event->type() == QEvent::MouseButtonPress && canDeletePiece() &&
            (watched == v || watched == tree->viewport())) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (watched == v && mouse->button() == Qt::LeftButton && mouse->buttons() == Qt::LeftButton &&
                (!mouse->modifiers() || mouse->modifiers() == Qt::ShiftModifier)) {
                v->requestActivate();
                boxStart = mouse->position().toPoint();
                return true;
            }
            if (mouse->button() == Qt::RightButton && mouse->buttons() == Qt::RightButton) {
                if (watched == v) {
                    v->requestActivate();
                    const auto hit = surface(v->display(), v->at(mouse->position()), mouse->position()).object;
                    if (hit < 0 || !v->selectedPieces.contains(s.meshes.at(hit).name)) {
                        v->selectedPieces.clear();
                        v->pick(mouse->position(), false);
                    }
                } else {
                    auto *item = tree->itemAt(mouse->position().toPoint());
                    if (!item || !item->parent())
                        return true;
                    tree->setCurrentItem(item);
                    if (s.selection.object != item->data(0, Qt::UserRole).toInt())
                        return true;
                }
                pieceMenu(mouse->globalPosition().toPoint());
                return true;
            }
        }
        if (watched == v && event->type() == QEvent::KeyPress) {
            auto *key = static_cast<QKeyEvent *>(event);
            if (!key->modifiers() && v->tool.isEmpty() &&
                (key->key() == Qt::Key_V || (v->atelierMode && key->key() == Qt::Key_Escape))) {
                if (!key->isAutoRepeat())
                    openSpace(v->atelierMode ? "characters" : "outfit");
                return true;
            }
            if (objects && !key->modifiers() && v->tool.isEmpty() && !v->stroke && !v->drawing) {
                if (key->key() == Qt::Key_Z) {
                    if (!key->isAutoRepeat()) {
                        const QRect area(v->mapToGlobal(QPoint()), v->size());
                        const auto pos = QCursor::pos();
                        shading->popup(area.contains(pos) ? pos : area.center(), animating);
                    }
                    return true;
                }
                if (canDeletePiece() &&
                    (key->key() == Qt::Key_Delete || key->key() == Qt::Key_X)) {
                    if (key->isAutoRepeat() || s.selection.object < 0 || !s.active().visible)
                        return true;
                    if (key->key() == Qt::Key_Delete ||
                        QMessageBox::question(this, "Eliminar pieza", QString("¿Eliminar %1?").arg(pieceLabel()),
                                              QMessageBox::Yes | QMessageBox::Cancel,
                                              QMessageBox::Cancel) == QMessageBox::Yes)
                        deletePieces();
                    return true;
                }
            }
            if (objects && !key->modifiers() && v->tool.isEmpty()) {
                static const QMap<int, QString> spacesByKey{{Qt::Key_M, "animation"}, {Qt::Key_A, "body"},
                                                            {Qt::Key_I, "face"},
                                                            {Qt::Key_H, "hair"}};
                if (spacesByKey.contains(key->key())) {
                    if (!key->isAutoRepeat())
                        openSpace(spacesByKey.value(key->key()));
                    return true;
                }
            }
            if (key->key() == Qt::Key_Tab && !key->modifiers()) {
                if (!key->isAutoRepeat())
                    openRadial();
                return true;
            }
        }
        return QMainWindow::eventFilter(watched, event);
    }
    void updateThemeButton() {
        const QString name = lightTheme ? "Noche astral · Tema oscuro" : "Alba de plata · Tema claro";
        themeSwitch->setToolTip("Cambiar a " + name);
        themeSwitch->setAccessibleName(themeSwitch->toolTip());
        themeSwitch->setIcon(toolIcon(lightTheme
            ? "M20 15A9 9 0 0 1 9 3A9 9 0 1 0 20 15ZM16 3V9M13 6H19M21 10V12M20 11H22"
            : "M16 12A4 4 0 1 1 8 12A4 4 0 1 1 16 12ZM12 2V5M12 19V22M2 12H5M19 12H22M5 5L7 7M17 17L19 19M19 5L17 7M7 17L5 19"));
    }
    void buildMenus() {
        auto *file = new QMenu("Archivo", this);
        auto *modify = new QMenu("Editar", this);
        auto *view = new QMenu("Vista", this);
        auto *places = new QMenu("Espacios", this);
        auto *mesh = new QMenu("Malla", this);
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
        auto *zones = new QToolBar("Zonas y vistas");
        zones->setObjectName("zones");
        zones->setMovable(false);
        addToolBarBreak();
        addToolBar(zones);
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
            recent << first;
            zoneRows << zones->addWidget(row);
            if (stage.menuOnly) {
                stageActions << nullptr;
                continue;
            }
            auto *open = new QAction(stage.title, this);
            if (first == "animation") {
                animationAction = open;
            } else
                bar->addAction(open);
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
        outfitRow = zones->addWidget(options);
        auto *pieceRow = new QWidget;
        pieceRow->setObjectName("pieceTools");
        objectRow = zones->addWidget(pieceRow);
        objectRow->setVisible(false);
        auto *gap = new QWidget;
        gap->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        zones->addWidget(gap);
        file->addAction(toolIcon("M14 3H5V21H19V8ZM14 3V8H19M12 11V17M9 14H15"), "Nuevo", QKeySequence::New,
                        [this] {
                            if (dispatch({{"command", "project.new"}}) && !objects && s.meshes.empty())
                                openStage(0);
                        })
            ->setObjectName("new");
        file->addAction(toolIcon(folderPath), "Abrir…", QKeySequence::Open, [this] {
            auto f = QFileDialog::getOpenFileName(this, "Abrir", {}, "Genesis (*.dgen)");
            if (!f.isEmpty())
                dispatch({{"command", "project.open"}, {"path", f}});
        });
        auto *saveProject = file->addAction(toolIcon(savePath), "Guardar", QKeySequence::Save, [this] { write(); });
        file->addAction(toolIcon("M12 3H4V21H20V13M10 14L11 10L19 2L22 5L14 13ZM17 4L20 7"), "Guardar como…", QKeySequence::SaveAs, [this] { write(true); });
        auto *import = file->addAction(toolIcon("M12 3V15M7 10L12 15L17 10M4 15V20H20V15"), "Importar", QKeySequence("Ctrl+I"), [this] {
            auto f = QFileDialog::getOpenFileName(this, "Importar geometría estática", {},
                                                  "Modelos (*.obj *.fbx *.glb *.gltf)");
            if (!f.isEmpty())
                dispatch({{"command", "scene.import"}, {"path", f}});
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
        bar->addSeparator();
        themeSwitch = new QToolButton;
        themeSwitch->setObjectName("themeSwitch");
        themeSwitch->setIconSize({19, 19});
        updateThemeButton();
        connect(themeSwitch, &QToolButton::clicked, this, [this] {
            if (!applyTheme(!lightTheme))
                return;
            settings.setValue("lightTheme", lightTheme);
            updateThemeButton();
            v->refresh();
            message(lightTheme ? "Alba de plata · Tema claro" : "Noche astral · Tema oscuro");
        });
        bar->addWidget(themeSwitch);
        for (auto *action : {undo, redo, saveProject})
            action->setToolTip(action->text() + " (" + action->shortcut().toString(QKeySequence::NativeText) + ")");
        undo->setIcon(toolIcon("M9 5L3 11L9 17M3 11H15C19 11 21 14 21 19"));
        redo->setIcon(toolIcon("M15 5L21 11L15 17M21 11H9C5 11 3 14 3 19"));
        bar->addActions({undo, redo, saveProject});
        bar->widgetForAction(undo)->setObjectName("undoButton");
        bar->widgetForAction(redo)->setObjectName("redoButton");
        auto *saveButton = qobject_cast<QToolButton *>(bar->widgetForAction(saveProject));
        saveButton->setObjectName("saveButton");
        saveButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        saveButton->setIconSize({18, 18});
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
        auto *left = modelTools = new QToolBar("Herramientas");
        left->setObjectName("tools");
        left->setMovable(false);
        left->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        left->setIconSize({21, 21});
        auto *addMesh = new QToolButton;
        addMesh->setObjectName("addMesh");
        addMesh->setText("Añadir");
        addMesh->setToolTip("Añadir una malla a la escena");
        addMesh->setIcon(toolIcon("M12 4V20M4 12H20"));
        addMesh->setIconSize(left->iconSize());
        addMesh->setToolButtonStyle(left->toolButtonStyle());
        addMesh->setMenu(mesh);
        addMesh->setPopupMode(QToolButton::InstantPopup);
        left->addWidget(addMesh);
        left->addSeparator();
        addToolBar(Qt::LeftToolBarArea, left);
        toggleTools->setCheckable(true);
        connect(toggleTools, &QToolButton::clicked, left, &QToolBar::setVisible);
        auto updateToggle = [this](bool expanded) {
            toggleTools->setChecked(expanded);
            toggleTools->setIcon(toolIcon(expanded ? "M15 5L8 12L15 19" : "M9 5L16 12L9 19", themeSilver, "#575771"));
            const QString label = expanded ? "Contraer herramientas" : "Mostrar herramientas";
            toggleTools->setToolTip(label);
            toggleTools->setAccessibleName(label);
        };
        connect(left->toggleViewAction(), &QAction::toggled, toggleTools, updateToggle);
        updateToggle(false);
        auto *toolRow = new QHBoxLayout(pieceRow);
        toolRow->setContentsMargins(0, 0, 0, 0);
        toolRow->setSpacing(3);
        auto pieceButton = [&](QAction *action) {
            auto *button = new QToolButton;
            button->setDefaultAction(action);
            button->setIconSize({17, 17});
            button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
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
            left->addAction(action);
            pieceButton(action);
        }
        left->addSeparator();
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
        left->addActions({sculpt, edit, topologyMode});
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
            zones->addAction(action);
            views << action;
        }
        quad = view->addAction(
            "4 vistas", [this, toggle] { toggle(v->limb().active ? &v->limb().quad : &s.quad)(); });
        quad->setCheckable(true);
        zones->addAction(quad);
        zones->addSeparator();
        grid = view->addAction("Cuadrícula", toggle(&s.grid));
        grid->setCheckable(true);
        axes = view->addAction("Ejes", toggle(&s.axes));
        axes->setCheckable(true);
        zones->addAction(view->addAction("Encuadrar", QKeySequence("F"), [this] {
            if (v->limb().active) {
                v->focusLimb(v->limb().angle);
                quad->setChecked(false);
                return;
            }
            s.frame(v->topologyMode && s.selection.object >= 0);
            v->refresh(false);
        }));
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
        zones->addWidget(style);
        inkMenu = zones->addWidget(lineMenu(*v, this, [this](J j) { return dispatch(j); }));
        connect(style, &QComboBox::currentIndexChanged, this, [this](int i) {
            if (!busy && i >= 0) {
                s.style = QStringList{"solid", "wire", "edges"}[i];
                v->refresh();
            }
        });
        zones->addSeparator();
        compare = zones->addAction("Comparar", [this](bool on) {
            comparisonDock->setVisible(on);
            comparisonDock->raise();
        });
        compare->setCheckable(true);
        compare->setToolTip("Muestra el personaje junto a sus dibujos");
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
            dirty = true;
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
        faceRefs = new PortraitReferences(*v, [this](J j) { return dispatch(j); });
        guides->addWidget(faceRefs);
        hairRefs = new PortraitReferences(*v, [this](J j) { return dispatch(j); }, true);
        guides->addWidget(hairRefs);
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
        creationMenus << apart << scenePanel->toggleViewAction() << comparisonDock->toggleViewAction()
                      << modelTools->toggleViewAction();
    }
};
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setFont(interfaceFont());
    app.setApplicationName("Deylam Genesis");
    app.setOrganizationName("Deylam");
    app.setApplicationVersion(GENESIS_VERSION);
    installIconStyle(app);
    if (!applyTheme(QSettings().value("lightTheme", false).toBool()))
        return 1;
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
            w.viewportContainer->setFixedSize(1920, 1080);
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
            if (!batch && jobs.isEmpty())
                w.openStage(0);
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
