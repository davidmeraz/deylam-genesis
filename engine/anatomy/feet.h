#pragma once
#include "anatomy/hands.h"

namespace deylam {
inline const QStringList footViews{"instep", "sole", "medial", "lateral"};
inline const QStringList footLabels{"Empeine", "Planta", "Perfil interno", "Perfil externo"};
inline const QStringList footVolumeViews{"innerOblique", "outerOblique", "toeFront", "heelBack"};
inline const QStringList footVolumeLabels{"Interior 45°", "Exterior 45°", "Desde los dedos",
                                          "Desde el talón"};
inline const QStringList footZones{"feet",     "ankles", "heel",   "arch",     "instep",
                                   "forefeet", "toes",   "bigToe", "littleToe"};

inline constexpr float footEndScale = .69f;
struct FootSheet {
    QList<QImage> views;
    QImage front;
};
FootSheet footPlates(const QImage &sheet);
QList<float> footMask(const Mesh &, int level, QString zone, bool left, bool mirror);
Reference alignFoot(const Mesh &, int level, bool left, const HandFrame &, const QImage &, int view);
HandFrame footFrame(const Rig &, bool left, int view, const Pose &pose = {});
} // namespace deylam
