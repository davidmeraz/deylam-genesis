#pragma once
#include "animation/motion.h"

namespace deylam {
inline constexpr int strideFrames = 20;
inline constexpr int runFrames = 3 * strideFrames;
void walkSteps(const Rig &, Pose &, float phase);
V runOffset(const Rig &, float phase);
void arcRunFlight(const Rig &, QList<Pose> &);
void rollToes(Pose &, const Motion &);
void keyRun(Motion &, const Rig &);
} // namespace deylam
