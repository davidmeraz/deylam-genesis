#pragma once
#include "scene.h"
namespace deylam {
int retopoIndex(const Scene &);
J reproject(Scene &);
J addQuad(Scene &, const J &);
void subdivideSurface(Mesh &);
J topologyStats(const Mesh &);
J topologyCommand(Scene &, const J &);
} // namespace deylam
