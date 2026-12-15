#pragma once
#include "scene.h"
namespace deylam {
int retopoIndex(const Scene &);
J addQuad(Scene &, const J &);
J topologyStats(const Mesh &);
J topologyCommand(Scene &, const J &);
} // namespace deylam
