#pragma once
#include "animation/motion.h"

namespace deylam {
// The shader shows every triangle. Use a bounded, deterministic subset for
// the numeric overlay so statistics can follow the interpolated pose.
struct StrainCount {
    int samples = 0, compressed = 0, stretched = 0, collapsed = 0;
    float percent(int count) const { return samples ? count * 100.f / samples : 0; }
};
inline constexpr std::array strainRegions{"shoulders", "elbows", "knees", "ankles", "toes", "hips"};
using StrainReport = std::array<StrainCount, strainRegions.size()>;
class StrainProbe {
    struct Triangle {
        std::array<int, 3> indices;
        float area;
        int region;
    };
    QList<Triangle> triangles;
    QList<SkinPoint> vertices;

  public:
    void bind(const Rig &, const Mesh &, const QList<Skin> &, bool full = false);
    StrainReport evaluate(const Pose &) const;
};
J motionStrain(const Scene &, int frame);
} // namespace deylam
