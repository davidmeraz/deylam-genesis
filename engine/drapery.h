#pragma once
#include "scene.h"
namespace deylam {
// Garments whose folds are drawn by the shader. The numbers are shared with cloth.glsl.
enum class Drape { None, Plain, Doublet, Skirt, Mantle, Boots };
struct Drapery {
    Drape kind = Drape::None;
    // Signed millimetres to the nearest braid, the pleat of the mantle, or how far
    // around the pattern of the train. Only the train fills down, from waist to hem.
    QList<float> field, down;
};
// Distances use the 1,800-unit rest body. A garment without a braid is far from it everywhere.
inline constexpr float noBraid = 1000;
Drapery drapery(const Scene &, const Mesh &);
// First outer point of a trim that the shader draws on its garment, -1 when the mesh is needed.
int paintedBraid(const Scene &, const Mesh &trim);
bool drawnByShader(const Mesh &trim, const Face &, int first);
} // namespace deylam
