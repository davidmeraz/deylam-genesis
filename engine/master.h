#pragma once
#include "scene.h"
namespace deylam {
Mesh bodyMaster(bool female, bool blank = false);
enum class Zone { Other, Torso, Leg, Arm };
struct BodyPatch {
    Zone zone = Zone::Other;
    int row = 0, column = 0;
    int digit = -1, segment = 0;
};
// One patch per control quad, in subdivision order, shared by both profiles.
const QList<BodyPatch> &bodyPatches();
// Digits 0..4 (left) and 5..9 (right), thumb first. Along runs from the
// palm to the cap in control rings, independent of proportions and sculpting.
struct Finger {
    int digit = -1;
    float along = 0;
};
const QList<Finger> &fingerMap(const Mesh &);
} // namespace deylam
