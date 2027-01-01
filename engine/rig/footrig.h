#pragma once
#include "animation/motion.h"

namespace deylam {
// Native Body vertex indices are stable for the lifetime of a binding.
struct ToeFit {
    std::array<bool, 2> fitted{};
    std::array<float, 10> web{};                  // Z of the first connection to another digit.
    std::array<float, HeelL - FirstToe> radius{}; // Thickness available for each bend.
    std::array<float, 10> tipRadius{}; // Maximum shaft radius in metres, including the flare.
    QList<qint8> owner;                           // -1 on the common forefoot, 0..9 on free toes.
};
void fitToes(Rig &, const Mesh &, const QMap<int, V> &offsets = {});
} // namespace deylam
