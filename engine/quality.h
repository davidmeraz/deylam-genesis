#pragma once
#include "scene.h"
#include <functional>

namespace deylam {
// A progress callback returning false cancels the scan. No partial report is published.
using ReviewProgress = std::function<bool(int frame, int count)>;
J motionQuality(const Scene &, bool full = false, const ReviewProgress &progress = {});
J runPreset();
} // namespace deylam
