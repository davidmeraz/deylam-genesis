#pragma once
#include "scene.h"
#include <QLineF>
namespace deylam {
// Signed curvature estimate in inverse metres on a closed oriented mesh.
QList<float> curvature(const Mesh &);
QList<QLineF> sectionXZ(const Mesh &, float y);
J sectionReport(const Scene &, const J &);
J volumeBody(Scene &, const J &, Scene *candidate = nullptr);
} // namespace deylam
