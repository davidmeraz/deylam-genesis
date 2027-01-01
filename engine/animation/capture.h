#pragma once
#include "animation/motion.h"
namespace deylam {
J importBvh(Scene &, const J &);
void sampleCapture(Pose &, const Motion &, int frame);
Capture readCapture(const J &);
J captureData(const Capture &);
} // namespace deylam
