#pragma once
#include "scene.h"
namespace deylam {
// All distances in the portrait's local frame, 225 units from chin to crown.
// A continuous deformation shared by the face, ink, scalp and the fitting pass.
struct Cranium {
    float nosePlane, jawRise, forehead, earBase, width, depth, nape, taper, lower, earHeight, earLength,
        earSweep;
    explicit Cranium(const J &p)
        : nosePlane(p["nosePlane"].toInt() * .01f), jawRise(p["jawRise"].toInt() * .01f),
          forehead(p["forehead"].toInt() * .14f), earBase(p["earBase"].toInt() * .14f),
          width(p["skullWidth"].toInt() * .0022f), depth(p["skullDepth"].toInt() * .0035f),
          nape(p["occiput"].toInt() * .0058f), taper(p["jawTaper"].toInt() * .0032f),
          lower(p["lowerFace"].toInt() * .0024f), earHeight(p["earHeight"].toInt() * .16f),
          earLength(p["earLength"].toInt() * .28f), earSweep(p["earSweep"].toInt() * .78f) {}
    static float smooth(float t) {
        t = std::clamp(t, 0.f, 1.f);
        return t * t * (3 - 2 * t);
    }
    float breadth(float y) const {
        return 1 + smooth((y + 9) / 38) * std::lerp(taper, width, smooth((y - 38) / 68));
    }
    float rear(float y) const {
        return 1 + smooth((y + 5) / 39) * std::lerp(nape, depth, smooth((y - 56) / 58));
    }
    V project(V v, bool ear = false) const {
        float x = v.x(), y = v.y(), z = v.z();
        float tip = ear ? smooth((std::abs(x) - 89) / 65) : 0;
        if (ear) {
            y += earHeight;
            x += std::copysign(1.f, x) * earBase * (1 - tip) * smooth((100 - y) / 36);
            z -= tip * earSweep;
        }
        float sx = breadth(y);
        if (ear)
            sx = breadth(96);
        x = x * sx + std::copysign(tip, x) * earLength;
        float front = 1 + lower * smooth((y + 10) / 23) * smooth((82 - y) / 48);
        float profile = z * (z < 0 ? rear(y) : front) + forehead * smooth((y - 86) / 70);
        if (!ear) {
            // Break the forehead-to-nose plane at the root of the bridge.
            // Move the tip independently of the cheeks and soften the labial groove.
            float root = smooth((y - 61) / 24) * smooth((147 - y) / 40);
            float tip = smooth((y - 51) / 12) * smooth((81 - y) / 17) * smooth((20 - std::abs(x)) / 18);
            float lip = smooth((y - 10) / 20) * smooth((65 - y) / 18);
            profile += nosePlane * smooth((z - 32) / 54) * (9 * tip - 16 * root + 6 * lip);
            // Lift the underside between throat and chin, keeping the neck fixed.
            y += jawRise * 12 * smooth((y + 25) / 26) * smooth((45 - y) / 32) * smooth((z + 22) / 48) *
                 smooth((93 - z) / 46);
        }
        return {x, y, profile};
    }
    // Keep long locks free below the neck. Map guide edits back into rest space.
    V scalp(V v, float along = 0, bool inverse = false) const {
        // Blend the root into the cap, leaving the free length of the lock in place.
        float weight = smooth((v.y() + 45) / 125) * (1 - smooth(along / .44f));
        float sx = 1 + width * weight, sz;
        float offset = forehead * smooth((v.y() - 86) / 70) * weight;
        float z = v.z() - (inverse ? offset : 0);
        sz = z < 0 ? 1 + depth * weight : 1;
        return inverse ? V(v.x() / sx, v.y(), z / sz) : V(v.x() * sx, v.y(), z * sz + offset);
    }
};
} // namespace deylam
