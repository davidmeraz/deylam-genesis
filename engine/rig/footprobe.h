#pragma once
#include "animation/motion.h"
#include <QLineF>
#include <optional>

namespace deylam {
inline constexpr int footPivots = 17;
constexpr int footJoint(int side, int index) {
    if (index == 0)
        return side ? FootR : FootL;
    if (index == 1)
        return side ? HeelR : HeelL;
    if (index == 2)
        return side ? ForefootR : ForefootL;
    return toeJoint(5 * side) + index - 3;
}
struct FootReading {
    struct Pivot {
        V local;
        bool inside = false;
        std::optional<float> lateralMm;
    };
    std::array<Pivot, footPivots> joints{};
    std::array<std::optional<float>, 3> heightMm{};
    QList<QLineF> section; // Local X/Y section in mm relative to the selected joint.
    int outside() const;
};
class FootProbe {
    struct Vertex {
        SkinPoint source;
        int patch;
    };
    struct Side {
        QList<Vertex> vertices;
        QList<std::array<int, 3>> triangles;
    };
    std::array<Side, 2> feet;

  public:
    void bind(const Rig &, const Mesh &, const QList<Skin> &);
    FootReading read(const Rig &, const Pose &, int side, int slice = -1) const;
};
J footRigData(const Scene &, int frame, float fraction, bool rest);
} // namespace deylam
