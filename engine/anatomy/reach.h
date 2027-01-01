#pragma once
#include "anatomy/hands.h"
#include "references/intelligence.h"
#include "anatomy/torso.h"

namespace deylam {
inline const QStringList armViews{"front", "back", "top", "bottom", "oblique"};
inline const QStringList armViewLabels{"Frente", "Espalda", "Superior", "Inferior", "Tres cuartos"};
inline const QStringList armZones{"arms",   "deltoids", "axillae", "upperArms",
                                  "elbows", "forearms", "wrists"};
inline const QStringList armParts{"shoulder", "upperArm", "elbow", "forearm", "wrist"};
inline const QStringList legZones{"legs", "pelvis", "glutes", "thighs", "knees", "calves", "ankles"};
inline const QStringList legParts{"pelvis", "thigh", "knee", "calf", "ankle"};
// One whole arm, from the shoulder to the wrist, or both legs, from the pelvis
// to the ankles. The first four views have a drawing.
struct Reach {
    bool legs = false, left = true;
    QString name() const { return legs ? "legs" : "arms"; }
    const QStringList &views() const { return legs ? torsoViews : armViews; }
    const QStringList &labels() const { return legs ? torsoLabels : armViewLabels; }
    const QStringList &parts() const { return legs ? legParts : armParts; }
};
// Camera on the posed joints. The size is the rectangle that a drawing covers.
struct ReachFrame : HandFrame {
    QSizeF size;
};
std::array<ReachFrame, 5> reachFrames(const Rig &, const Reach &, const Pose & = {});
// Test of arms that repeats the pose of the body drawings. Level arms when there are none.
int drawnArms(const Scene &);
// The four drawings of a zone placed in the scene. A detail replaces the body
// drawing of its view, and serves both arms.
std::array<Reference, 4> reachDrawings(const Scene &study, const Reach &, bool details = true);
// What a view shows of a drawing, as wide as asked. The background continues to the edges.
QImage reachCrop(const Reference &, const ReachFrame &, int width);
// Fits a detail over the body drawing of the same view and reports how much they agree.
struct ReachFit {
    Reference plate;
    double match = 0, scale = 1;
    V shift;
};
inline constexpr double detailMatch = 85; // Below this the proportions are no longer the same.
ReachFit fitDetail(const Scene &, const Reach &, int view, const QImage &);
// Part of the limb at a point of a view, or -1 outside of it.
struct ReachBands {
    bool legs;
    double length;
    QList<QPointF> joints;
    ReachBands(const Rig &, const Pose &, const Reach &, const ReachFrame &);
    int at(QPointF) const;
};
// Each part of the limb is measured in the pose of the drawings.
Comparison compareReach(const Scene &study, const Reach &, bool details = true);
J reachCommand(Scene &, const J &);
} // namespace deylam
