#pragma once
#include "scene.h"
namespace deylam {
int retopoIndex(const Scene &);
J reproject(Scene &);
J addQuad(Scene &, const J &);
// For trusted topology after a stroke or a subdivision. Validation uses Mesh::update.
void updateSurfaceNormals(Mesh &);
void subdivideSurface(Mesh &, const QList<V> &offsets = {}, float scale = 1);
J topologyStats(const Mesh &);
J topologyCommand(Scene &, const J &);
} // namespace deylam
