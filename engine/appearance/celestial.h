#pragma once
#include "scene.h"
namespace deylam {
inline const QStringList limbFrames{"handLeft", "handRight", "footLeft", "footRight"};
inline const QStringList finishes{"cloth", "skin", "hair", "metal", "gem", "leather", "eye", "ink",
                                  "glass", "elixir", "essence", "aura", "cabochon", "polished", "orb", "halo"};
inline constexpr int glassRole = 8, elixirRole = 9, essenceRole = 10, auraRole = 11, cabochonRole = 12, polishedRole = 13, orbRole = 14, haloRole = 15;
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
float exportOpacity(int role); // 1 for the finishes that glTF draws without blending
J lighting(const Scene &);
void loadCelestial(Scene &, const J &);
J celestialCommand(Scene &, J);
} // namespace deylam
