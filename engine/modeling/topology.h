#pragma once
#include "scene.h"
#include <array>
namespace deylam {
struct SurfaceSample {
    std::array<int, 3> vertices;
    V weights;
};
QList<SurfaceSample> surfaceSamples(const Mesh &source, const QList<V> &points);
int retopoIndex(const Scene &);
J reproject(Scene &);
J addQuad(Scene &, const J &);
// For trusted topology after a stroke or a subdivision. Validation uses Mesh::update.
void updateSurfaceNormals(Mesh &);
void subdivideSurface(Mesh &, const QList<V> &offsets = {}, float scale = 1);
J topologyStats(const Mesh &);
J topologyCommand(Scene &, const J &);
} // namespace deylam
