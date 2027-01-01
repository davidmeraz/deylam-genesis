#pragma once
#include <vulkan/vulkan.h>
#include <QVulkanWindow>
#include <QElapsedTimer>
#include "modeling/sculpt.h"
#include "anatomy/handvolume.h"
#include "anatomy/feet.h"
#include "anatomy/torso.h"
#include "anatomy/reach.h"
#include <memory>
class QAction;
namespace deylam {
struct Pose;
struct Rig;
struct RigDrag;
struct Pane {
    QRect rect;
    QMatrix4x4 vp;
    QString label, side;
    V right, up;
    float pixel;
    QList<int> subset;
};
SurfaceHit surface(const Scene &, const Pane &, QPointF, int skip = -1);
inline const QStringList cameraViews{"front", "side", "back", "top", "orbit"};
inline const QStringList cameraLabels{"Frente", "Perfil", "Espalda", "Arriba", "3D"};
class View : public QVulkanWindow {
    int compassHot = -1;
    bool compassInside = false, compassHeld = false, compassTurned = false;
    QPointF compassStart;
    void hoverCompass(QPointF);
    bool pressCompass(QPointF);
    bool dragCompass(QPointF, QPointF delta);
    bool releaseCompass(QPointF);

  public:
    Scene scene, base;
    bool studioLighting = false;
    QList<QList<V>> stageRigs;
    bool stageMarks = false;      // Metre lines that make travel visible.
    std::optional<V> stageCenter; // The floor accompanies a followed character.
    int revision = 1, geom = 1, posed = 0, frames = 0;
    bool anatomyMode = false, measurements = true;
    bool bodyMode = false, expressionMode = false, bodyPose = false, bodyOverlay = false;
    struct LimbStudy {
        bool feet = false, upperBody = false, reach = false;
        bool active = false, left = false, overlay = false, quad = false;
        int angle = 0;
        Camera camera;
        std::array<HandFrame, 5> frames;
        std::array<Reference, 4> refs;
        bool volume = false, volumeOverlay = false, showSlice = true;
        int percent = 33;
        HandVolume geometry;
        HandSection slice;
        std::array<std::array<Reference, 4>, 2> photos;
        float distance() const { return geometry.length * percent / 100; }
        const QStringList &names() const {
            if (upperBody) return torsoViews;
            if (reach) return zone().views();
            if (feet)
                return volume ? footVolumeViews : footViews;
            return volume ? volumeViews : handViews;
        }
        const HandFrame &frame(int i) const { return volume ? geometry.cameras[i] : frames[i]; }
        Reference &reference(int i) { return volume ? photos[left][i] : refs[i]; }
        bool &superimpose() { return volume ? volumeOverlay : overlay; }
        // Arms and legs keep their drawings in the scene, so these only match one test.
        Reach zone() const { return {feet, left}; }
        int drawnTest = 0;
        bool details = true;
        std::array<ReachFrame, 5> plates;
        QList<V> markers;
        QString previousMask;
        bool previousPose = false, previousRelief = false;
    } hand, foot{true}, torso{false, true}, headNeck{false, true}, arms{false, false, true, false, true},
        legs{true, false, true};
    LimbStudy &limb() {
        return headNeck.active ? headNeck
               : torso.active  ? torso
               : arms.active   ? arms
               : legs.active   ? legs
               : foot.active   ? foot
                               : hand;
    }
    const LimbStudy &limb() const { return const_cast<View *>(this)->limb(); }
    bool drawnPose() const { return !limb().reach || (limb().feet ? legTest : armTest) == limb().drawnTest; }
    void showDrawnPose();
    QList<float> sculptMask(const Mesh &mesh, bool mirror) const;
    void focusLimb(int angle);
    // Fixed cameras of the current space. An empty label marks one that it lacks.
    QStringList viewLabels() const;
    // Orientation control of the corner. Off for captures and for a viewport without a window.
    struct CompassBall {
        V axis;
        QPointF at;
        float depth;
        QString letter, label;
        QColor color;
        bool active;
    };
    bool compass = false;
    QList<QAction *> corner; // round buttons below it
    QList<CompassBall> compassBalls() const;
    QPointF compassCenter() const;
    QPointF cornerPoint(int index) const;
    QList<QAction *> cornerActions() const;
    int compassHit(QPointF) const;
    bool overDisc(QPointF) const;
    bool overCompass(QPointF) const;
    // Room that the round buttons take from what is drawn at the left edge.
    int columnWidth(const Pane &pane) const { return compass && !pane.rect.left() ? 46 : 0; }
    bool compassBusy() const { return compassHeld; }
    int compassTarget(int ball) const; // the opposite one when it is already in view
    void lookAlong(int ball);
    void orbit(QPointF delta);
    void paintCompass(QPainter &) const;
    int viewIndex() const; // -1 with a free camera or several panes
    void lookFrom(int index);
    void setLimbVolume(bool enabled, int angle);
    void leaveLimb();
    int armTest = 0, legTest = 0;
    bool posedBody() const {
        return !limb().active && bodyMode && anatomyMode && bodyPose && !armTest && !legTest;
    }
    // Track an extremity while switching between rest, clip and temporary tests.
    void followLimb(const QString &region);
    int trackedBone = -1;
    V restTarget, lastTarget;
    QString sculptRegion = "all";
    bool reliefMap = false, curvatureMap = false;
    inline static const std::array<V, 5> jawColors{V(.98, .38, .24), V(.98, .78, .22), V(.67, .45, 1),
                                                   V(.18, .82, .74), V(.26, .55, 1)};
    int jawMap = 0; // off, composite, then individual fields
    int jawShadowPreview = -1;
    void turn(int step);
    QList<QImage> turntable();
    bool includeHeadEars = true;
    bool jawReference = false, jawOverlay = false;
    JawPlates jawRefs;
    const Mesh *headEars() const;
    Scene body;
    Mesh previewCage;
    void updateCharacter();
    Mesh strokeOrigin;
    Scene &display() { return body.meshes.empty() ? scene : body; }
    QString workspace() const;
    void setWorkspace(QString);
    void updateBody();
    void setAnatomy(bool);
    bool comparePlates = false, hideHair = false;
    bool faceOverlay = false;
    int faceOpacity = 38;
    bool faceReferences() const {
        return identityMode && !expressionMode &&
               (scene.refs.contains("face_front") || scene.refs.contains("face_side") ||
                scene.refs.contains("face_sideRight") || scene.refs.contains("face_top"));
    }
    QString expressionShown = "neutral"; // Drawing next to the model in Expresión
    static QString expressionKey(const QString &name) { return name == "neutral" ? "face_front" : "expression_" + name; }
    bool expressionReferences() const {
        return identityMode && expressionMode &&
               std::ranges::any_of(scene.refs.keys(), [](const auto &k) { return k == "face_front" || k.startsWith("expression_"); });
    }
    bool portraitReferences() const { return faceReferences() || hairReferences() || expressionReferences() || garmentReferences(); }
    bool motionMode = false, showBones = false, showStrain = false, showContacts = false;
    bool anatomyRig = false, rigAxes = true, weightMap = false;
    int skinOpacity = 32;
    bool footSections = false;
    int footSectionSide = 0, footSectionIndex = 16;
    bool inspectRig() const { return motionMode && showBones && anatomyRig; }
    float motionFraction = 0;
    std::shared_ptr<const Pose> posePreview;
    int selectedBone = 4;
    bool ikMode = false, fkHandles = false;
    int effector = 0; // index into effectors
    std::shared_ptr<RigDrag> rigDrag;
    std::function<void()> pauseRig;
    std::function<void(J)> keyRig;
    void paintRig(QPainter &, const Pane &, const Rig &, const Pose &) const;
    bool pressRig(const Pane &, const Rig &, const Pose &);
    void moveRig(QPointF);
    void finishRig(bool);
    void setMotion(bool);
    std::function<void()> togglePlay;
    void updatePose() {
        if (showBones || showStrain || showContacts)
            refresh(false);
        else
            requestUpdate();
    }
    bool objectMode = false;
    QSet<QString> selectedPieces;
    QRect selectionBox;
    void selectPieces(const QSet<QString> &names);
    void selectBox(const Pane &pane, QRect box, bool additive);
    bool celestialMode = false;
    void setCelestial(bool);
    bool atelierMode = false, garmentsOnly = false, showUnderClothes = false;
    // Local fitting room transport. Never seek or replace a saved animation.
    Motion fittingMotion;
    float fittingFrame = 0;
    int fittingArm = 0, fittingLeg = 0;
    void setAtelier(bool);
    bool hairReferences() const {
        return strandsMode && (scene.refs.contains("hair_front") || scene.refs.contains("hair_side") ||
                               scene.refs.contains("hair_back") || scene.refs.contains("hair_top"));
    }
    bool hairOverlay = false;
    int hairOpacity = 38;
    bool garmentOverlay = false;
    int garmentOpacity = 38;
    QString garmentShown = "full"; // Drawing next to the model in Vestimenta: the whole outfit or one garment
    static QString garmentKey(const QString &garment, const QString &side) { return garment == "full" ? side : "wear_" + garment + "_" + side; }
    bool garmentReferences() const {
        return atelierMode && std::ranges::any_of(scene.refs.keys(), [](const auto &k) { return k == "front" || k.startsWith("wear_"); });
    }
    QMap<int, QColor> rootColors;
    bool strandsMode = false, showGuide = true, hairOnly = false;
    QString hairXray = "off";
    int xrayOpacity = 45;
    bool inspectingHair() const {
        return strandsMode && !hairOnly && hairXray != "off" && scene.style != "wire" &&
               !scene.anatomy.hair.locks.isEmpty();
    }
    bool isolatingHair() const {
        return strandsMode && hairOnly && !scene.anatomy.hair.locks.isEmpty();
    }
    bool combHair = false;
    int combRadius = 48;
    int dragKnot = -1;
    void setStrands(bool);
    void paintGuide(QPainter &, const Pane &) const;
    void pressGuide(QPointF);
    void dragGuide(QPointF);
    bool identityMode = false;
    void setIdentity(bool);
    bool topologyMode = false, drawing = false;
    A corners;
    void setTopology(bool, bool draw = false);
    void placeCorner(QPointF);
    void paintTopology(QPainter &, const Pane &) const;
    bool clay = true, sculptMode = false, negative = false, cursorVisible = false;
    int radius = 56, intensity = 42;
    Brush brush = Brush::Draw;
    std::unique_ptr<Sculpt> stroke;
    Dab dab;
    QPointF sample;
    void setSculpt(bool);
    void startStroke(Qt::KeyboardModifiers);
    void stamp(const Pane &, SurfaceHit);
    void continueStroke(QPointF);
    void mouseReleaseEvent(QMouseEvent *) override;
    bool event(QEvent *) override;
    QString tool;
    int axis = -1;
    QPointF start, last;
    QSet<int> missing;
    std::function<void(QString)> info;
    std::function<void(Scene, QString)> commit;
    std::function<void()> changed, moved;
    QList<Pane> panes() const;
    Pane at(QPointF pos) const;
    QVulkanWindowRenderer *createRenderer() override;
    void refresh(bool mesh = true) {
        if (mesh && !stroke)
            updateBody();
        revision++;
        geom += mesh;
        if (moved)
            moved();
        requestUpdate();
    }
    // The same meshes moved. Colors, faces and, without visible rigs, the overlay stay as they are.
    void refreshPose() {
        posed++;
        revision += !stageRigs.empty();
        requestUpdate();
    }
    A inkPath;
    void inkSample(QPointF pos);
    void begin(QString op);
    void finish(bool accept);
    void pick(QPointF, bool);
    void keyPressEvent(QKeyEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
};
} // namespace deylam
