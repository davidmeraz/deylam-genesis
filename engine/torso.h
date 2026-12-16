#pragma once
#include "hands.h"
#include "intelligence.h"

namespace deylam {
inline const QStringList torsoViews{"front", "back", "side", "oblique"};
inline const QStringList torsoLabels{"Frente", "Espalda", "Perfil", "Tres cuartos"};
inline const QStringList torsoZones{"torso",    "neck",    "neckBase", "clavicles", "shoulders",
                                    "deltoids", "axillae", "chest",    "trapezius", "back"};
std::array<HandFrame, 4> torsoFrames(const Anatomy &);
std::array<Reference, 4> torsoPlates(const QImage &);
Comparison compareTorso(const Scene &, int test, const std::array<Reference, 4> &);
} // namespace deylam
