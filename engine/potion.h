#pragma once
#include "scene.h"

namespace deylam {
struct PotionPreset {
    QString id, name, color, light;
    int fill;
};
// Library order also defines the recipe used without options.
inline const QList<PotionPreset> potionPresets{
    {"crimson", "Carmesí", "#f10e32", "#ff5b10", 83},
    {"sapphire", "Zafiro", "#0b50fc", "#00daff", 83},
    {"emerald", "Esmeralda", "#60d90a", "#efff00", 83},
    {"amethyst", "Amatista", "#a610f4", "#ff3cf9", 83},
    {"amber", "Ámbar", "#ff9704", "#ffea04", 83},
    {"aqua", "Aguamarina", "#02d5dd", "#51ffff", 83},
    {"lunar", "Elixir lunar", "#19dfdc", "#96fff1", 65}};

J createPotion(Scene &, const J &);
}
