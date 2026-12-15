#pragma once
#include "scene.h"
#include <QQuaternion>
#include <array>
namespace deylam {
enum Joint {
    Hips,
    Spine,
    Chest,
    Neck,
    Head,
    ClavicleL,
    ClavicleR,
    ArmL,
    ElbowL,
    HandL,
    ArmR,
    ElbowR,
    HandR,
    ThighL,
    KneeL,
    FootL,
    ThighR,
    KneeR,
    FootR,
    HairTip,
    CoatTip,
    JointCount
};
inline const QStringList boneNames{
    "Hips",       "Spine",     "Chest",   "Neck",       "Head",      "Clavicle.L", "Clavicle.R",
    "UpperArm.L", "Forearm.L", "Hand.L",  "UpperArm.R", "Forearm.R", "Hand.R",     "Thigh.L",
    "Shin.L",     "Foot.L",    "Thigh.R", "Shin.R",     "Foot.R",    "HairSwing",  "CoatSwing"};
inline constexpr std::array<int, JointCount> parentJoint{
    -1,   Hips,   Spine, Chest,  Neck,  Chest, Chest,  ClavicleL, ArmL, ElbowL, ClavicleR,
    ArmR, ElbowR, Hips,  ThighL, KneeL, Hips,  ThighR, KneeR,     Head, Hips};
using Rig = std::array<V, JointCount>;
struct Skin {
    std::array<quint8, 4> joints{}, weights{};
};
struct Pose {
    V offset;
    std::array<QQuaternion, JointCount> rotations;
    std::array<QMatrix4x4, JointCount> skin;
};
bool motionReady(const Scene &);
Rig skeleton(const Scene &);
QList<Skin> bindSkin(const Rig &, const Mesh &);
inline constexpr int motionFps = 30;
inline const QStringList armTests{"normal", "down", "rest", "horizontal", "raised"};
Pose armTestPose(const Rig &, int test);
inline const QStringList legTests{"normal",   "strideLeft", "strideRight",
                                  "liftLeft", "liftRight",  "squat"};
Pose legTestPose(const Rig &, int test);
int duration(const Motion &);
V keyAngles(const Motion &, int);
QList<Pose> sampleClip(const Rig &, const Motion &);
J motionData(const Motion &);
Motion readMotion(const J &);
J motionCommand(Scene &, const J &);
void exportMotion(const Scene &, QString);
} // namespace deylam
