#pragma once
#include "animation/motion.h"
#include <functional>
namespace deylam {
// A long cape that hangs from the shoulders, under a hood worn down. Down to the point of the
// hood it lies on the back like a yoke. Below that line it swings free.
inline constexpr int capeColumns = 13, capeRows = 5;
inline constexpr int capeSpans = 72, capeSteps = 60;
bool caped(const QJsonObject &outfit);
class CapeCut {
  public:
    explicit CapeCut(const Anatomy &);
    // u goes from the right edge (0) to the left one (1), down from the shoulders (0) to the
    // hem (1). lift is measured away from the back, in thousandths.
    V at(float u, float down, float lift = 0) const;
    // Where the free cloth begins at u.
    float yoke(float u) const;
    // Length of the cloth at u, in thousandths.
    float length(float u) const;

  private:
    enum class End { Straight, Vee, Split } end = End::Straight;
    std::function<V(V)> place;
    float unit, total, flare, folds, ease;
    V rest(float u, float down) const;
};
// A strip of the cape. It covers a part of the width, and either a part of the drop or a band
// measured from the hem.
struct CapePatch {
    enum Part { Cloth, Lining, Hem, Trim } part;
    int nx, ny;
    float u, width, from, to, lift;
    bool hem = false;
    // Place of a point of the strip on the cape. v goes up from the hem.
    QPair<float, float> at(const CapeCut &, float u, float v) const;
};
QList<CapePatch> capePattern();
std::optional<CapePatch::Part> capePart(const QString &mesh);

// Capsules around the body, measured on the clothes at rest and carried by their joints.
struct BodyCapsule {
    int from, to; // Joints that carry both ends.
    V a, b;
    float start, end;
};
QList<BodyCapsule> bodyCapsules(const Scene &, const Rig &);
struct CapeNodes {
    // Row 0 is the edge of the yoke. The rest are the free nodes, row by row.
    std::array<V, capeColumns *(capeRows + 1)> rest;
    QList<BodyCapsule> body;
    float weight = .5f, flex = .5f, drag = .5f;
};
void simulateCape(const Rig &, const Motion &, const CapeNodes &, QList<Pose> &);
} // namespace deylam
