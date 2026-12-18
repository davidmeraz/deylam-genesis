#pragma once
#include "scene.h"
#include "quality.h"
namespace deylam {
extern const QStringList atlasFolders, atlasLabels;
inline const QStringList atlasLevels{"chin", "shoulder", "chest", "waist",
                                     "hip",  "crotch",   "knee",  "ankle"};
QString atlasKey(int zone);
J validateAtlas(const Scene &, bool suite, const ReviewProgress &progress = {});
bool supportsAtlasFit(int zone);
J fitAtlasRegion(Scene &, const J &);
J atlasMotion(Scene &, const J &);
J atlasCommand(Scene &, const J &);
} // namespace deylam
