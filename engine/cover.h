#pragma once
#include "scene.h"
#include <functional>
namespace deylam {
// Square window in front of the model.
struct CoverFrame {
    V center;
    float height = 1;
};
// The whole figure with the same air around it, whatever its size.
CoverFrame coverFrame(const Scene &, float aspect = 1);
// Picture of a scene without a window or a graphics card, so it can be made in the background.
// Characters face the camera and objects are seen from a corner.
QImage coverImage(const Scene &, QSize, const CoverFrame &);
QImage coverImage(const Scene &, QSize);
// One side of the figure over a plain gray: "front", "side", "sideRight" or "back".
QImage sideImage(const Scene &, const QString &view, int size, const CoverFrame &);
// The dressed character at even steps of a clip, always in the same window. The clip does not need
// to be the active one. Uses the body without refinement. `stop` can be called from several threads and cancels it.
QList<QImage> clipImages(const Scene &, const Motion &, int count, QSize, const std::function<bool()> &stop = {});
} // namespace deylam
