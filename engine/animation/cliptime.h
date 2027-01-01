#pragma once
#include "scene.h"
#include <algorithm>
namespace deylam {
inline bool openTake(const Motion &m) {
    return m.clip == "capture" || (m.layer.source && m.layer.amount &&
                                   (m.layer.mode == "transition" ||
                                    (m.layer.mode == "mix" && m.layer.source->clip == "capture")));
}
inline int clipIndex(const Motion &m, int frame, int count) {
    return openTake(m) ? std::clamp(frame, 0, count - 1) : (frame % count + count) % count;
}
} // namespace deylam
