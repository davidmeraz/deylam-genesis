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
