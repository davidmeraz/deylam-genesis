#pragma once
#include "animation/motion.h"
namespace deylam {
void editLayer(const Scene &, Motion &, const J &);
void readLayer(Motion &, const J &);
J layerData(const MotionLayer &);
float layerWeight(const MotionLayer &, float frame);
QList<Pose> blendClip(const Rig &, const Motion &);
} // namespace deylam
