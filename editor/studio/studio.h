#pragma once
#include "ui/uifont.h"
#include "studio/recovery.h"
#include <optional>
#include "references/atlasdialog.h"
#include "connection.h"
#include "studio/live.h"
#include "panels/comparisonpanel.h"
#include "panels/intelligencepanel.h"
#include "references/referencedialog.h"
#include "references/referencestudio.h"
#include "references/references.h"
#include "animation/motionpanel.h"
#include "animation/motion.h"
#include "panels/celestialpanel.h"
#include "panels/objectpanel.h"
#include "studio/piecelibrary.h"
#include "projects/characterdialog.h"
#include "projects/hub.h"
#include "projects/basedialog.h"
#include "modeling/staff.h"
#include "ui/section.h"
#include "panels/atelierpanel.h"
#include "wardrobe/atelier.h"
#include "anatomy/anatomy.h"
#include "panels/strandpanel.h"
#include "appearance/strands.h"
#include "panels/identitypanel.h"
#include "panels/brushpanel.h"
#include "panels/anatomypanel.h"
#include "panels/handpanel.h"
#include "panels/torsopanel.h"
#include "panels/reachpanel.h"
#include "ui/appearance.h"
#include "ui/iconstyle.h"
#include "ui/radialmenu.h"
#include "panels/topologypanel.h"
#include <QtWidgets>
#include <QtConcurrent>
namespace deylam {
// Stages of the work with their spaces, in the order of the toolbars.
struct Stage {
    QString title;
    QList<std::pair<QString, QString>> spaces;
    bool menuOnly = false;
};
inline const QList<Stage> stages{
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
// Main window. Its parts live in studio*.cpp: window, layout, menus, documents and commands.
class Studio : public QMainWindow {
  public:
    View *v = new View;
    Scene &s = v->scene;
    History history;
    QString path;
    bool busy = false, dirty = false, automation;
    int revision = 0; // Grows with every change of the document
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
    PortraitReferences *faceRefs, *expressionRefs, *hairRefs, *garmentRefs;
    void showComparison();
    QAction *anatomyMode;
    QMap<QString, QAction *> spaces;
    int stage = 0;
    QStringList recent; // space where each stage was left
    QList<QAction *> stageActions, zoneRows, views;
    QAction *compare, *apart, *undo, *redo;
    QAction *creationAction, *animationAction, *objectAction, *animationTools, *objectTools, *mainSpacer;
    QAction *outfitAction, *outfitTools, *outfitRow, *onlyClothes, *underClothes, *exportOutfit;
    bool comparingOutfit = false;
    QToolBar *primaryBar;
    QAction *zoneMark; // the spaces of the stage follow it
    QAction *themeSwitch;
    QLabel *unsaved = new QLabel("●  Sin guardar");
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
        int revision = 0;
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
    void resizeEvent(QResizeEvent *event) override;
    QByteArray beforeObjects;
    bool libraryOpen = true;
    QSet<QString> closedGroups;
    void arrangeObjects();
    void objectLayout(bool on);
    void exchangeDocuments();
    void switchEditor(bool wantObjects);
    void buildAnimationTools();
    void animationLayout();
    void syncEnvironment();
    void openSpace(const QString &name);
    // The body of a character comes from its base. Its stage is only for bases and new scenes.
    bool ownsBody();
    std::optional<bool> bodyOwner; // for the path below
    QString bodyPath;
    void openStage(int i);
    // Keep the last character space for each stage while editing a mesh.
    void syncStages();
    void syncViews();
    QString spaceTitle() const;
    // The timeline opens the lower drawer and leaves it as it was.
    void showTimeline(bool on);
    // The comparison takes more room than the guide of a zone. Each page opens with its own width,
    // or with the one that the user gave it by dragging the edge.
    QMap<QWidget *, int> pageWidths;
    bool dragging = false;
    bool event(QEvent *e) override;
    void fitGuides();
    // First layout of the window, also used to recover it.
    void arrange();
    void separateScene(bool on);
    // A tab already names its panel. The title bar returns when the panel stands alone.
    void trimTitles();
    void workspace(QString name);
    TopologyPanel *topology;
    QAction *topologyMode, *sculpt, *edit, *quad, *grid, *axes;
    QLabel *stats = new QLabel, *fps = new QLabel, *active = new QLabel;
    QTimer clock, redraw;
    double viewportFps = 0;
    QLabel *connection = new QLabel;
    bool receiving = false, comparingBody = false;
    McpHandler editorEndpoint(QString root);
    QElapsedTimer elapsed;
    int lastFrame = 0;
    // Raise it when the panels change. A saved layout of another version is discarded.
    static constexpr int layoutVersion = 1;
    QList<QToolButton *> sectionHeaders() const;
    // Hiding the panels calls back into the window. Do it while its members are alive.
    ~Studio() override {
        hide();
        copying.waitForFinished();
    }
    Studio(QVulkanInstance &instance, bool batch);
    void message(QString msg);
    void record(Scene old, QString label);
    void changed();
    // Nothing is being dragged, drawn or asked.
    bool idle() const;
    // Copies of the unsaved documents, written in the background. Automation does not use them.
    std::unique_ptr<Recovery> recovery;
    QFutureWatcher<QString> copying;
    QTimer copyTimer;
    static constexpr int copyInterval = 2 * 60 * 1000;
    std::array<int, 2> copied{-1, -1}; // Revision in the copy of the character and of the objects
    void startRecovery(const QString &folder);
    void copyUnsaved();
    void forgetCopy(bool ofObjects);
    void offerRecovery();
    void sync();
    QString refKey() const { return (v->bodyMode ? bodyReferencePrefix(s) : QString{}) + key(); }
    QString key() const { return QStringList{"front", "side", "back", "top"}[side->currentIndex()]; }
    void syncRef();
    void generateReferences();
    // The three return true to go on with the way of a new character.
    void openReferenceStudio();
    void assembleCharacter();
    // Draws and assembles a saved character inside the hub, and opens the editor at the end.
    void followCharacter(const QString &file, int step);
    // Created the first time it opens. It has no parent, because it can be alone on the screen.
    std::unique_ptr<Hub> hub;
    void openHub(const QString &select = {});
    void reveal(); // Shows the editor and waits until its viewport can draw
    PieceLibrary *pieces = nullptr; // Created the first time it opens
    void openPieces();
    void newCharacter(const QString &base = {});
    void newBase();
    QImage snap();
    bool isObjectProject(const Scene &scene) const;
    void resetView();
    void openDocument(const Scene &next, QString file);
    Comparison compareLimb(auto *panel, bool show) {
        auto result = panel->compare(show);
        if (show) {
            comparisonDock->show();
            comparisonDock->raise();
        }
        return result;
    }
    J run(J j);
    bool dispatch(J j, bool verbose = false);
    bool discard();
    bool write(bool as = false);
    void closeEvent(QCloseEvent *e) override;
    void changeEvent(QEvent *e) override;
    QMenu *windows;
    RadialMenu *radial, *shading;
    void openRadial();
    bool canDeletePiece() const;
    std::optional<QPoint> boxStart;
    void cancelBox();
    QString pieceLabel() const;
    bool deletePieces();
    void pieceMenu(QPoint pos);
    bool eventFilter(QObject *watched, QEvent *event) override;
    void updateThemeButton();
    void buildMenus();
    void buildPanels();
};
} // namespace deylam
