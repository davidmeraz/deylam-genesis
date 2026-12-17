#pragma once
#include "scene.h"
namespace deylam {
extern const QStringList atlasFolders, atlasLabels;
inline const QStringList atlasLevels{"chin", "shoulder", "chest", "waist",
                                     "hip",  "crotch",   "knee",  "ankle"};
QString atlasKey(int zone);
J atlasMotion(Scene &, const J &);
J atlasCommand(Scene &, const J &);
} // namespace deylam
