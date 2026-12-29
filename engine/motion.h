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
    ForefootL = FirstFinger + 30,
    ForefootR,
    FirstToe,
    HeelL = FirstToe + 28,
    HeelR,
    JointCount
};
constexpr int fingerJoint(int digit, int segment = 0) { return FirstFinger + digit * 3 + segment; }
// Per foot, the hallux has two phalanges and each lesser toe has three.
constexpr int toeSegments(int digit) { return digit % 5 == 0 ? 2 : 3; }
constexpr int toeJoint(int digit, int segment = 0) {
    int local = digit % 5;
    return FirstToe + (digit / 5) * 14 + (local ? local * 3 - 1 : 0) + segment;
}
constexpr int tipParent(int tip) {
    return tip < 10 ? fingerJoint(tip, 2) : toeJoint(tip - 10, toeSegments(tip - 10) - 1);
}
inline const QStringList boneNames = [] {
    QStringList names{"Hips",       "Spine",      "Chest",     "Neck",   "Head",       "Clavicle.L",
                      "Clavicle.R", "UpperArm.L", "Forearm.L", "Hand.L", "UpperArm.R", "Forearm.R",
                      "Hand.R",     "Thigh.L",    "Shin.L",    "Foot.L", "Thigh.R",    "Shin.R",
                      "Foot.R",     "HairSwing",  "CoatSwing"};
    for (QString side : {"L", "R"})
        for (QString name : {"Thumb", "Index", "Middle", "Ring", "Little"})
            for (int k = 1; k <= 3; ++k)
                names << QString("%1.%2.%3").arg(name).arg(k).arg(side);
    names << "Forefoot.L" << "Forefoot.R";
    for (int d = 0; d < 10; ++d)
        for (int k = 0; k < toeSegments(d); ++k)
            names << QString("Toe%1.%2.%3").arg(d % 5 + 1).arg(k + 1).arg(d < 5 ? "L" : "R");
    names << "Heel.L" << "Heel.R";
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
    parents[ForefootL] = FootL;
    parents[ForefootR] = FootR;
    for (int d = 0; d < 10; ++d) {
        parents[toeJoint(d)] = d < 5 ? ForefootL : ForefootR;
        for (int k = 1; k < toeSegments(d); ++k)
            parents[toeJoint(d, k)] = toeJoint(d, k - 1);
    }
    parents[HeelL] = FootL;
    parents[HeelR] = FootR;
    return parents;
}();
// Finger and toe tips follow the distal joints. Keep them out of the skin palette
// and the keyframe indices of existing projects.
// Auxiliary palette entries are derived, never keyed or selectable. Their
// pivot and parent match the driven joint, keeping all editable IDs stable.
inline constexpr std::array supports{ArmL,  ArmR,  ElbowL, ElbowR, HandL,
                                     HandR, KneeL, KneeR,  FootL,  FootR};
inline constexpr int paletteSize = JointCount + int(supports.size());
constexpr int supportIndex(int joint) {
    for (int i = 0; i < int(supports.size()); ++i)
        if (supports[i] == joint)
            return JointCount + i;
    return -1;
}
// Appended after legacy support IDs. Helpers use the pivot and parent of their driver.
inline constexpr std::array extraDrivers{ClavicleL, ClavicleR, ArmL,   ArmR,  ElbowL,
                                         ElbowR,    ThighL,    ThighR, KneeL, KneeR};
inline constexpr int muscleStart = paletteSize + int(extraDrivers.size());
inline constexpr std::array muscleDrivers{ArmL, ArmR, ThighL, ThighR, KneeL, KneeR, HandL, HandR,
                                          ElbowL, ElbowR};
// Append derived hair channels after the existing body palette. No new editable IDs.
inline constexpr int bodyPalette = muscleStart + int(muscleDrivers.size());
inline constexpr int hairLinks = 4, maxChains = 24;
inline constexpr int hairPaletteEnd = bodyPalette + hairLinks * maxChains;
// Cloth channels follow the active hair chains. The waist uses Hips directly.
inline constexpr int clothColumns = 15, clothRows = 3, clothCount = clothColumns * clothRows;
// A panel train has more nodes, and gives the hair fewer chains so that the palette stays within
// the 256 joints of a vertex.
inline constexpr int clothLimit = 85;
inline constexpr int maxPalette = hairPaletteEnd + clothCount;
static_assert(maxPalette <= 256);
inline constexpr int panelChains = (maxPalette - bodyPalette - clothLimit) / hairLinks;
using HairChain = std::array<V, hairLinks + 1>;
constexpr bool muscleChannel(int j) { return j >= muscleStart && j < bodyPalette; }
constexpr int pivot(int j) {
    if (j >= bodyPalette)
        return HairTip;
    if (j >= muscleStart)
        return muscleDrivers[j - muscleStart];
    return j < JointCount    ? j
           : j < paletteSize ? int(supports[j - JointCount])
                             : int(extraDrivers[j - paletteSize]);
}
QString paletteName(int j);
inline constexpr int shapeCount = 2 * int(correctiveRegions.size());
struct Skin {
    std::array<quint8, 4> joints{}, weights{};
    QVector4D shape; // Pre-skin positional delta in metres and driver index.
    V normalDelta;
};
struct Pose;
struct SkinPoint {
    V point;
    Skin skin;
    V position(const Pose &) const;
};
struct ToeFit;
struct Cloth;
struct Rig : std::array<V, JointCount> {
    std::array<V, 20> tips;
    CorrectiveAmounts correctives{};
    float dualMix = 0;
    bool preserveVolume = false;
    bool twist = false;
    float muscle = 0;
    float trainLength = 0;
    bool hooded = false, hoodDown = false;
    QList<SkinPoint> soles;
    std::shared_ptr<const ToeFit> toeFit;
    QList<HairChain> hairChains;
    QHash<QString, int> lockChains;
    std::shared_ptr<const Cloth> cloth;
    int clothStart() const { return bodyPalette + hairLinks * int(hairChains.size()); }
    int clothSize() const;
    int clothWidth() const; // Columns of the simulation.
    V clothPosition(int index) const;
    int driverParent(int j) const {
        if (j >= clothStart())
            return Hips;
        if (j < bodyPalette)
            return parentJoint[pivot(j)];
        return (j - bodyPalette) % hairLinks ? j - 1 : int(HairTip);
    }
    V jointPosition(int j) const {
        if (j >= clothStart())
            return clothPosition(j - clothStart());
        if (j < bodyPalette)
            return (*this)[pivot(j)];
        return hairChains.at((j-bodyPalette)/hairLinks)[(j-bodyPalette)%hairLinks];
    }
    int jointCount() const {
        if (cloth || !hairChains.empty())
            return clothStart() + (cloth ? clothSize() : 0);
        return muscle           ? bodyPalette
               : twist          ? muscleStart
               : preserveVolume ? paletteSize
                                : int(JointCount);
    }
};
struct DualTransform {
    QQuaternion real, dual;
};
struct CurveSamples {
    int joint;
    std::array<QQuaternion, 3> rotations;
};
struct Pose {
    QList<CurveSamples> curves;
    bool hold = false; // A non-looping take holds the final sample.
    std::array<float, shapeCount> shapeWeights{};
    float dualMix = 0;
    std::array<DualTransform, maxPalette> dual;
    void updateDual();
    QMatrix4x4 transform(const Skin &) const;
    V offset;
    float distance = 0; // Integral of forward travel, in metres.
    float travel = 0; // Forward metres per frame in the camera-follow preview.
    float clearance = -1; // Negative when the clip leaves ground contact unconstrained.
    float supportInertia = 0; // Root interpolation strength over the next contact interval.
    bool supportLimits = false;
    std::array<V, muscleDrivers.size()> muscleOffsets;
    std::array<V, clothLimit> clothOffsets;
    V translation(int j) const {
        return j == Hips ? offset : muscleChannel(j) ? muscleOffsets[j - muscleStart] : V{};
    }
    V translation(const Rig &rig, int j) const {
        return j >= rig.clothStart() ? clothOffsets[j - rig.clothStart()] : translation(j);
    }
    std::array<QQuaternion, maxPalette> rotations;
    std::array<QMatrix4x4, maxPalette> skin;
};
V centerOfMass(const Rig &, const Pose &);
std::array<V, 2> soleContacts(const Rig &, const Pose &);
void supportPose(const Rig &, const Motion &, int, Pose &, const std::function<void()> &);
void bindCorrectives(const Rig &, const Mesh &, QList<Skin> &);
void driveCorrectives(const Rig &, Pose &);
void bakePose(Pose &, const Rig &, const Motion &);
void driveHelpers(const Rig &, Pose &);
void bindHelpers(const Rig &, V, Skin &);
bool motionReady(const Scene &);
Rig skeleton(const Scene &);
void fitSkeleton(Rig &, const Scene &);
QList<Skin> bindSkin(const Rig &, const Mesh &);
inline constexpr int motionFps = 30;
struct MotionAmount {
    const char *name;
    int Motion::*field;
};
inline constexpr std::array motionAmounts{
    MotionAmount{"anime", &Motion::anime},
    MotionAmount{"silhouette", &Motion::silhouette},
    MotionAmount{"anticipation", &Motion::anticipation},
    MotionAmount{"overlap", &Motion::overlap},
    MotionAmount{"hairSwing", &Motion::hairSwing},
    MotionAmount{"clothSwing", &Motion::clothSwing},
    MotionAmount{"stiffness", &Motion::stiffness},
    MotionAmount{"inertia", &Motion::inertia},
    MotionAmount{"weightShift", &Motion::weightShift},
    MotionAmount{"gazeStability", &Motion::gazeStability},
};
void stylizeMotion(const Rig &, const Motion &, QList<Pose> &);
void secondaryMotion(const Rig &, const Motion &, QList<Pose> &);
void stabilizeBody(const Rig &, const Motion &, QList<Pose> &);
inline const QStringList armTests{"normal", "down",      "rest",        "horizontal", "raised", "spread",
                                  "grip",   "wristFlex", "wristExtend", "opposition", "pinch",
                                  "elbowBend", "elbowFold"};
Pose armTestPose(const Rig &, int test);
inline Pose levelArms(const Rig &rig) { return armTestPose(rig, armTests.indexOf("horizontal")); }
inline const QStringList footGestures{"normal",  "toeCurl", "toeLift", "toeSpread",
                                      "toePush", "heelIn",  "heelOut"};
inline const QStringList footGestureLabels{
    "Reposo",           "Flexionar dedos",     "Elevar dedos",
    "Separar dedos",    "Impulso del antepié", "Talón hacia dentro",
    "Talón hacia fuera"};
inline const QStringList legTests =
    QStringList{"normal",    "strideLeft", "strideRight", "liftLeft",
                "liftRight", "squat",      "ankleFlex",   "ankleExtend"} +
    footGestures.mid(1) + QStringList{"kneeFold"};
Pose legTestPose(const Rig &, int test);
inline constexpr std::array effectors{HandL, HandR, FootL, FootR};
bool isEffector(int);
IKKey matchIK(const Rig &, const Pose &, int);
IKKey controlAt(const Motion &, int end, int frame);
void solveIK(Pose &, const Rig &, int end, const IKKey &);
int duration(const Motion &);
V keyAngles(const Motion &, int);
V curveAngles(const Motion &, int joint, float frame);
QList<Pose> sampleClip(const Rig &, const Motion &);
Pose playbackPose(const Rig &, const QList<Pose> &, int frame, float fraction);
J motionData(const Motion &);
Motion readMotion(const J &);
J motionCommand(Scene &, const J &);
void keepClip(Scene &);
void leaveClip(Scene &);
void clipCommand(Scene &, const J &);
J clipData(const Scene &);
void readClips(Scene &, const J &);
// Writes the visible meshes, one skeleton and the active clip. With `all`, the saved clips follow it
// on the same skeleton. Returns the names of the animations.
QStringList exportMotion(const Scene &, QString, bool all = false);
} // namespace deylam
