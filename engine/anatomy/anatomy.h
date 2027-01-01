#pragma once
#include <functional>
#include "scene.h"
namespace deylam {
struct Morph {
    const char *key;
    const char *label;
    double min, max, step;
    const char *unit;
};
inline constexpr Morph controls[] = {
    {"height", "Estatura", 130, 220, 1, " cm"}, {"heads", "Cabezas", 6, 9, .1, ""},
    {"legs", "Piernas", 44, 56, .5, " %"},      {"shoulders", "Hombros", 85, 115, 1, " %"},
    {"chest", "Tórax", 80, 120, 1, " %"},       {"waist", "Cintura", 75, 125, 1, " %"},
    {"hips", "Cadera", 80, 120, 1, " %"},       {"arms", "Brazos", 85, 115, 1, " %"},
    {"depth", "Profundidad", 80, 120, 1, " %"}};
V bodyLandmark(const Anatomy &, V);
// The same map prepared once, for loops over a whole body.
std::function<V(V)> bodyMap(const Anatomy &);
bool currentMaster(const Scene &);
// Temporary surface for framing, ray hits, strokes and silhouette measurement.
Scene bodyStudy(const Scene &);
// Display-only character with the selected sculpt layers and all attached parts.
Scene characterPreview(const Scene &);
void applyBodyStroke(Scene &, const Mesh &before, const Mesh &after);
J anatomyCommand(Scene &, const J &);
void checkProportions(const J &);
} // namespace deylam
