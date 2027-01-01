#pragma once
#include "animation/motion.h"
namespace deylam {
struct JointRange {
    V axis;
    float minimum, maximum;
    bool hinge = false;
};
JointRange jointRange(int);
QQuaternion limitedRotation(int, QQuaternion);
J rigData(const RigOptions &);
RigOptions readRig(J);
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
    // The joint and both end caps stay at their original pivots. The
    // interior of a long bone can bow towards the front of the leg.
    V startBow{}, endBow{};
    V ringCenter(int k) const {
        if (k == 0)
            return start;
        if (k == 8)
            return end;
        float t = k / 8.f;
        return start + (end - start) * t + startBow * (1 - t) + endBow * t;
    }
};
QList<BoneShape> anatomyBones(const Rig &);
J skeletonData(const Rig &);
} // namespace deylam
