#pragma once
#include "motion.h"

namespace deylam {
inline constexpr int strideFrames = 20;
inline constexpr int runFrames = 3 * strideFrames;
V runOffset(const Rig &, float phase);
void arcRunFlight(const Rig &, QList<Pose> &);
void rollToes(Pose &, const Motion &);
void keyRun(Motion &, const Rig &);
} // namespace deylam
