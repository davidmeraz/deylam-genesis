#pragma once
#include "appearance/strands.h"
#include <vector>

namespace deylam {
// Soft proximity shadow in head space. Build once per geometry revision, then
// keep the tint on skin vertices as the head moves. No camera-dependent bake.
class HairContact {
    static constexpr int size = 84, plane = size * size;
    std::vector<float> field;
    V center;
    float scale = 0;
    V grid(V p) const { return (p - center) * scale + V(size / 2, size / 2, size / 2); }

    void stamp(V p, float weight) {
        if (!(p.x() >= 3 && p.y() >= 3 && p.z() >= 3 && p.x() < size - 3 && p.y() < size - 3 &&
              p.z() < size - 3))
            return;
        // Three cells of support. Take the strongest occlusion, so a dense
        // stack of locks doesn't turn the temples black.
        for (int z = int(p.z()) - 2; z <= int(p.z()) + 3; ++z)
            for (int y = int(p.y()) - 2; y <= int(p.y()) + 3; ++y) {
                float yz = (z - p.z()) * (z - p.z()) + (y - p.y()) * (y - p.y());
                if (yz >= 9)
                    continue;
                for (int x = int(p.x()) - 2; x <= int(p.x()) + 3; ++x) {
                    float r = 1 - (yz + (x - p.x()) * (x - p.x())) / 9;
                    if (r > 0) {
                        float &sample = field[z * plane + y * size + x];
                        sample = std::max(sample, weight * r * r);
                    }
                }
            }
    }

  public:
    HairContact(const Scene &s, bool enabled) {
        if (!enabled || s.anatomy.hair.locks.empty() || firstLock(s) < 1)
            return;
        const float unit = headUnit(s.anatomy);
        if (!(unit > 0))
            return;
        center = V(0, s.anatomy.params["height"].toDouble() * .01 - 110 * unit, 0);
        scale = 1 / (4 * unit);
        const float base = s.celestial.value("hairShadow").toInt() * .01f;
        const float roots = s.celestial.value("rootShadow").toInt() * .01f;
        field.resize(size * plane);
        for (int i = firstLock(s); i < s.meshes.size(); ++i) {
            const auto &lock = s.meshes.at(i);
            if (!lock.visible)
                continue;
            auto transform = lock.transform.matrix();
            // Bias toward the surface just below the fringe, without tracing
            // a hard outline or including the cap.
            // Use six samples per section, skipping the two end poles.
            const int count = lock.points.size() - 2;
            // A fill follows the skin all the way to its tip. Fade its contact
            // there to avoid a dark scalloped border under the hairline.
            const bool fill = s.anatomy.hair.locks.at(i - firstLock(s)).layer >= innerLayer;
            for (int j = 0; j < count; j += lockSides / 6) {
                const float u = float(j - j % lockSides) / count;
                const float shadow = base * std::clamp((1 - u) * 3.f, .15f, 1.f);
                const float weight = shadow + (1 - shadow) * roots * std::max(0.f, 1 - u * 2.5f);
                const float taper = fill ? 1.f - .85f * u * u : 1.f;
                stamp(grid(transform.map(lock.points.at(j))) - V(0, .85f, 0), weight * taper);
            }
        }
    }

    float at(V point) const {
        if (field.empty())
            return 0;
        const V p = grid(point);
        if (!(p.x() >= 0 && p.y() >= 0 && p.z() >= 0 && p.x() < size - 1 && p.y() < size - 1 &&
              p.z() < size - 1))
            return 0;
        const int x = int(p.x()), y = int(p.y()), z = int(p.z());
        const int index = z * plane + y * size + x;
        auto row = [&](int i) { return std::lerp(field[i], field[i + 1], p.x() - x); };
        auto slice = [&](int i) { return std::lerp(row(i), row(i + size), p.y() - y); };
        return std::lerp(slice(index), slice(index + plane), p.z() - z);
    }
};
} // namespace deylam
