#pragma once
#include "motion.h"
namespace deylam {
struct JointRange {
    V axis;
    float minimum, maximum;
    bool hinge = false;
};
JointRange jointRange(int);
QQuaternion limitedRotation(int, QQuaternion);
J rigData(const RigOptions &);
void configureRig(RigOptions &, const J &);
void editPivot(RigOptions &, const J &);
// Normalized radii of the seven interior rings and two caps in the viewport.
inline constexpr std::array shaftProfile{0.f, .85f, 1.f, .61f, .54f, .61f, 1.f, .85f, 0.f};
struct BoneShape {
    QString name;
    int driver;
    V start, end;
    float radius;
    bool rounded;
};
QList<BoneShape> anatomyBones(const Rig &);
J skeletonData(const Rig &);
} // namespace deylam
