#pragma once
#include "rig/strain.h"

namespace deylam {
inline constexpr std::array strainLabels{"Hombros",  "Codos",         "Rodillas",
                                         "Tobillos", "Dedos del pie", "Caderas"};
static_assert(strainLabels.size() == strainRegions.size());
} // namespace deylam
