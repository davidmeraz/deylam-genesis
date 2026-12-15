#pragma once
#include "scene.h"
namespace deylam {
inline const QStringList bodyRegions{"all",    "neck", "shoulders", "chest", "back", "abdomen",
                                     "pelvis", "arms", "legs",      "hands", "feet", "head"};
QList<float> bodyMask(const Mesh &, int level, QString region);
QList<float> surfaceRelief(const Mesh &);
J polishBody(Scene &, const J &, Scene *candidate = nullptr);
} // namespace deylam
