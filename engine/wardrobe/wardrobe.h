#pragma once
#include "animation/motion.h"
#include <QBitArray>
namespace deylam {
// Reconstructed from the native pattern. DGEN keeps the complete, editable body.
class WardrobeBinding {
    QHash<QString, QList<int>> anchors;
    QHash<QString, QList<Skin>> trimSkin;
    QList<Skin> bodySkin;
    QBitArray covered;
    int stride = 1;
    void bindTrims(const Scene &, const Mesh &layer, int outerFaces, const QList<int> &origins);

  public:
    WardrobeBinding(const Scene &source, const Mesh &body, const Rig *rig = nullptr);
    bool hides(int face) const { return !covered.isEmpty() && covered.testBit(face / stride); }
    int coveredFaces() const { return covered.count(true) * stride; }
    QList<Skin> skin(const Rig &, const Mesh &) const;
};
} // namespace deylam
