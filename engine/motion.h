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
    FirstFinger,
    JointCount = FirstFinger + 30
};
constexpr int fingerJoint(int digit, int segment = 0) { return FirstFinger + digit * 3 + segment; }
inline const QStringList boneNames = [] {
    QStringList names{"Hips",       "Spine",      "Chest",     "Neck",   "Head",       "Clavicle.L",
                      "Clavicle.R", "UpperArm.L", "Forearm.L", "Hand.L", "UpperArm.R", "Forearm.R",
                      "Hand.R",     "Thigh.L",    "Shin.L",    "Foot.L", "Thigh.R",    "Shin.R",
                      "Foot.R",     "HairSwing",  "CoatSwing"};
    for (QString side : {"L", "R"})
        for (QString name : {"Thumb", "Index", "Middle", "Ring", "Little"})
            for (int k = 1; k <= 3; ++k)
                names << QString("%1.%2.%3").arg(name).arg(k).arg(side);
    return names;
}();
inline constexpr auto parentJoint = [] {
    std::array<int, JointCount> parents{-1,        Hips,  Spine,  Chest,     Neck,  Chest,  Chest,
                                        ClavicleL, ArmL,  ElbowL, ClavicleR, ArmR,  ElbowR, Hips,
                                        ThighL,    KneeL, Hips,   ThighR,    KneeR, Head,   Hips};
    for (int i = 0; i < 10; i++) {
        int base = fingerJoint(i);
        parents[base] = i < 5 ? HandL : HandR;
        parents[base + 1] = base;
        parents[base + 2] = base + 1;
    }
    return parents;
}();
// Fingertips follow the distal joints. Keep them out of the skin palette
// and the keyframe indices of existing projects.
struct Rig : std::array<V, JointCount> {
    std::array<V, 10> tips;
};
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
inline const QStringList armTests{"normal", "down",      "rest",        "horizontal", "raised", "spread",
                                  "grip",   "wristFlex", "wristExtend", "opposition", "pinch"};
Pose armTestPose(const Rig &, int test);
inline const QStringList legTests{"normal",    "strideLeft", "strideRight", "liftLeft",
                                  "liftRight", "squat",      "ankleFlex",   "ankleExtend"};
Pose legTestPose(const Rig &, int test);
int duration(const Motion &);
V keyAngles(const Motion &, int);
QList<Pose> sampleClip(const Rig &, const Motion &);
J motionData(const Motion &);
Motion readMotion(const J &);
J motionCommand(Scene &, const J &);
void exportMotion(const Scene &, QString);
} // namespace deylam
