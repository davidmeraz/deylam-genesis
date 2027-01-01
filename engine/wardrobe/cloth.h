#pragma once
#include "animation/motion.h"
namespace deylam {
// The cut and all of its trims use the same material coordinates. u runs
// around the wearer, v goes from the pinned waistband to the free hem.
enum class Panel { Coat, Lining, Hem, Piping };
struct PatchGrid {
    Panel panel;
    int nx, ny;
    float u, width, v, height, lift;
    // For the panel train: which panel, a strip measured from the hem in thousandths, and a seam.
    int sheet = 0;
    float low = 0, high = 0;
    int seam = -1;
};
QList<PatchGrid> coatPattern(bool train, bool closed);
void attachCloth(const Scene &, Rig &);
QList<Skin> clothWeights(const Rig &, const Mesh &);
void simulateCloth(const Rig &, const Motion &, QList<Pose> &);
} // namespace deylam
