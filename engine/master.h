#pragma once
#include "scene.h"
namespace deylam {
Mesh bodyMaster(bool female, bool blank = false);
enum class Zone { Other, Torso, Leg, Arm };
struct BodyPatch {
    Zone zone = Zone::Other;
    int row = 0, column = 0;
};
// One patch per control quad, in subdivision order, shared by both profiles.
const QList<BodyPatch> &bodyPatches();
} // namespace deylam
