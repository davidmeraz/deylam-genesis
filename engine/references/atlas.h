#pragma once
#include "scene.h"
#include "rig/quality.h"
namespace deylam {
extern const QStringList atlasFolders, atlasLabels;
inline const QStringList atlasLevels{"chin", "shoulder", "chest", "waist",
                                     "hip",  "crotch",   "knee",  "ankle"};
QString atlasKey(int zone);
// Path of a view (1-8) relative to the atlas folder. Prefers Vista-0N.png and
// falls back to the named files (01_Frente.png...) when only those exist.
QString atlasViewFile(const QString &root, int zone, int view);
J validateAtlas(const Scene &, bool suite, const ReviewProgress &progress = {});
bool supportsAtlasFit(int zone);
J fitAtlasRegion(Scene &, const J &);
J atlasMotion(Scene &, const J &);
J atlasCommand(Scene &, const J &);
} // namespace deylam
