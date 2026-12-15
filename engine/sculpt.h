#pragma once
#include "scene.h"
namespace deylam {
enum class Brush { Draw, Inflate, Smooth, Flatten, Pinch, Grab };
struct Dab {
    Brush brush = Brush::Draw;
    V center, offset;
    float radius = .1f, strength = .4f;
    bool mirror = false, invert = false;
};
// One cache per stroke. Coincident seam vertices move together without welding the stored mesh.
class Sculpt {
    QList<float> mask;
    QList<int> group;
    QList<QList<int>> adjacent;
    QList<int> representatives;
    void normals(Mesh &) const;

  public:
    explicit Sculpt(const Mesh &, QList<float> weights = {});
    int apply(Mesh &, const Dab &) const;
};
J sculptCommand(Mesh &, J, bool, QList<float> weights = {});
} // namespace deylam
