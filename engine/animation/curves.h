#pragma once
#include "animation/motion.h"
namespace deylam {
QQuaternion curveRotation(const Motion &, int joint, float frame);
void editTangent(Motion &, const J &, bool replace);
A tangentData(const Motion &);
void sampleCurves(const Motion &, QList<Pose> &);
} // namespace deylam
