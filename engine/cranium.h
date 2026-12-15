#pragma once
#include "scene.h"
namespace deylam {
// All distances in the portrait's local frame, 225 units from chin to crown.
// A continuous deformation shared by the face, ink, scalp and the fitting pass.
struct Cranium {
    float width, depth, nape, taper, lower, earHeight, earLength, earSweep;
    explicit Cranium(const J &p)
        : width(p["skullWidth"].toInt() * .0022f), depth(p["skullDepth"].toInt() * .0035f),
          nape(p["occiput"].toInt() * .0024f), taper(p["jawTaper"].toInt() * .0032f),
          lower(p["lowerFace"].toInt() * .0024f), earHeight(p["earHeight"].toInt() * .16f),
          earLength(p["earLength"].toInt() * .28f), earSweep(p["earSweep"].toInt() * .35f) {}
    static float smooth(float t) {
        t = std::clamp(t, 0.f, 1.f);
        return t * t * (3 - 2 * t);
    }
    float breadth(float y) const {
        return 1 + smooth((y + 9) / 38) * std::lerp(taper, width, smooth((y - 38) / 68));
    }
    float rear(float y) const {
        return 1 + smooth((y + 9) / 48) * std::lerp(nape, depth, smooth((y - 44) / 72));
    }
    V project(V v, bool ear = false) const {
        float x = v.x(), y = v.y(), z = v.z();
        float tip = ear ? smooth((std::abs(x) - 89) / 65) : 0;
        if (ear) {
            y += earHeight;
            z -= tip * earSweep;
        }
        float sx = breadth(y);
        if (ear)
            sx = breadth(96);
        x = x * sx + std::copysign(tip * earLength, x);
        float front = 1 + lower * smooth((y + 10) / 23) * smooth((82 - y) / 48);
        return {x, y, z * (z < 0 ? rear(y) : front)};
    }
    // Keep long locks free below the neck. Map guide edits back into rest space.
    V scalp(V v, bool inverse = false) const {
        float weight = smooth((v.y() + 45) / 125);
        float sx = 1 + width * weight, sz = v.z() < 0 ? 1 + depth * weight : 1;
        return inverse ? V(v.x() / sx, v.y(), v.z() / sz) : V(v.x() * sx, v.y(), v.z() * sz);
    }
};
} // namespace deylam
