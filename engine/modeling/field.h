#pragma once
#include <algorithm>
#include <cmath>
namespace deylam {
// Polynomial smooth union of signed distances (negative inside).
inline float smoothUnion(float a, float b, float width) {
    float h = std::max(0.f, width - std::abs(a - b));
    return std::min(a, b) - .25f * h * h / width;
}
} // namespace deylam
