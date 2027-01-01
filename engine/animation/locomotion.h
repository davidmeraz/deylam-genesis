#pragma once
#include "animation/motion.h"

namespace deylam {
inline constexpr float contactBand = .006f; // Ground tolerance in metres.
inline bool isGait(const Motion &m) { return m.clip == "run" || m.clip == "walk"; }
struct Contact {
    float distance = 0, travel = 0;
    std::array<V, 2> sole;
    std::array<V, 2> delta; // Mean XZ motion of the common contact patch, including travel.
    std::array<int, 2> count{};
};
struct Footprints {
    QList<Contact> frames;
    float step = 0;
};
Footprints measureContacts(const Rig &, const QList<Pose> &);
void solveContacts(const Rig &, const Motion &, QList<Pose> &);
void interpolateSupport(const Rig &, const QList<Pose> &, int frame, float fraction, Pose &,
                        std::array<V, 2> &feet);
J contactData(const Scene &);
} // namespace deylam
