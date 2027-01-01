#pragma once
#include "anatomy/hands.h"
#include "references/intelligence.h"

namespace deylam {
// The study already contains the selected sculpt level. The reference offsets
// use image heights, as in the orthographic viewport.
Comparison compareHand(const Scene &study, bool left, int test, const std::array<Reference, 4> &refs);
Comparison compareFoot(const Scene &study, bool left, int test, const std::array<Reference, 4> &refs);
} // namespace deylam
