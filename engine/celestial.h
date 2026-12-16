#pragma once
#include "scene.h"
namespace deylam {
inline const QStringList limbFrames{"handLeft", "handRight", "footLeft", "footRight"};
inline const QStringList finishes{"cloth", "skin", "hair", "metal", "gem", "leather", "eye", "ink"};
inline const QStringList lineModes{"auto", "solid", "anatomy", "anime"};
inline const QStringList lineRegions{"lineJaw",   "lineNeck", "lineTorso", "lineArms",
                                     "lineHands", "lineLegs", "lineFeet",  "lineArt"};
inline constexpr int maxInkPoints = 96;
J lineDefaults();
bool validLines(const QJsonValue &);
V linePosition(const Anatomy &, V local);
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
