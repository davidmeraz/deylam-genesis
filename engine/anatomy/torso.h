#pragma once
#include "anatomy/hands.h"
#include "references/intelligence.h"

namespace deylam {
inline const QStringList torsoViews{"front", "back", "side", "sideRight", "oblique"};
inline const QStringList torsoLabels{"Frente", "Espalda", "Perfil izq.", "Perfil der.", "Tres cuartos"};
inline const QStringList torsoZones{"torso",    "neck",    "neckBase", "clavicles", "shoulders",
                                    "deltoids", "axillae", "chest",    "trapezius", "back"};
inline const QStringList headNeckZones{"headNeck", "head", "cranium", "jaw",
                                       "chin",     "nape", "neck",    "neckBase"};
Reference headNeckPlate(const Reference &torso);
// Use the existing front, left and oblique slots. Never synthesize a back or right view.
inline constexpr std::array<int, 3> jawAngles{0, 2, 4};
using JawPlates = std::array<Reference, 5>;
JawPlates jawPlates(const QImage &);
std::array<HandFrame, 5> headNeckFrames(const Anatomy &, bool jaw = false);
Comparison compareHeadNeck(const Scene &, const std::array<Reference, 4> &, const Mesh *ears = nullptr);
std::array<HandFrame, 5> torsoFrames(const Anatomy &);
std::array<Reference, 4> torsoPlates(const QImage &);
std::array<Reference, 2> torsoProfiles(const QImage &);
QList<int> torsoProfileSubset(const Scene &study);
using TorsoRims = std::array<QList<std::pair<int, int>>, 2>;
TorsoRims torsoRims(const Mesh &, const QList<int> &subset);
Comparison compareTorso(const Scene &, int test, const std::array<Reference, 4> &);
} // namespace deylam
