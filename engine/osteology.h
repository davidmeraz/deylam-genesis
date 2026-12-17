#pragma once
#include "motion.h"
namespace deylam {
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
