#pragma once
#include "scene.h"
namespace deylam {
inline const QStringList limbFrames{"handLeft", "handRight", "footLeft", "footRight"};
inline const QStringList finishes{"cloth", "skin", "hair", "metal", "gem", "leather", "eye", "ink"};
struct Surface {
    QColor color;
    int role, shine, emission;
    bool outline;
    J settings() const;
};
Surface surface(const Scene &, const Mesh &);
J lighting(const Scene &);
void loadCelestial(Scene &, const J &);
J celestialCommand(Scene &, J);
} // namespace deylam
