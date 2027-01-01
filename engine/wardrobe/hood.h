#pragma once
#include "scene.h"
#include <functional>
namespace deylam {
// A hood, cut as a fan of arches. The first arch is the opening and the last one is the seam at
// the nape. Raised, it follows the head and the neck. Worn down, it hangs over the back like a
// pocket, with the opening on top.
class Hood {
  public:
    explicit Hood(const Anatomy &, bool down = false);
    // u goes from the right end of the opening (0) over the ridge (.5) to the left end (1),
    // v from the opening (0) to the nape (1). lift is measured outwards, in thousandths.
    V at(float u, float v, float lift = 0) const;
    // Width of the band along the opening, as a stretch of v.
    static float band(float u);

  private:
    V rest(float u, float v) const;
    std::function<V(V)> place;
    float unit;
    bool down, caped;
};
// Moves the points that would come through the hood to its inner side. Only the generated
// mesh changes. The guides of the hairstyle stay as they are, so the hair comes back intact.
void tuckUnderHood(const Anatomy &, QList<V> &points);
} // namespace deylam
