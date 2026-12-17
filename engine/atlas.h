#pragma once
#include "scene.h"
namespace deylam {
extern const QStringList atlasFolders, atlasLabels;
QString atlasKey(int zone);
J atlasCommand(Scene &, const J &);
} // namespace deylam
