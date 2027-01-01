#pragma once
#include "scene.h"
namespace deylam {
struct StaffElement {
    QString id, name, color;
};
inline const QList<StaffElement> staffElements{
    {"light", "Luz", "#ffad12"},         {"fire", "Fuego", "#ff3418"},    {"water", "Agua", "#146aff"},
    {"nature", "Naturaleza", "#39eb56"}, {"arcane", "Arcano", "#b637ff"}, {"ice", "Hielo", "#32eaff"}};
J createStaff(Scene &, const J &);
} // namespace deylam
