#include "animation/motion.h"
#include "anatomy/anatomy.h"
#include "anatomy/master.h"

namespace deylam {
namespace {
struct Band {
    V sum;
    int count = 0;
};
using Bands = std::array<Band, JointCount>;

// Select the same strips of the control cage at every subdivision level.
// This keeps a neighbouring limb, an accessory or a spread thumb out of the fit.
int landmark(const BodyPatch &patch, bool left) {
    switch (patch.zone) {
    case Zone::Torso:
        switch (patch.row) {
        case 1:
            return Hips;
        case 5:
            return Spine;
        case 9:
            return Chest;
        case 18:
            return Neck;
        case 21:
            return Head;
        }
        break;
    case Zone::Arm:
        switch (patch.row) {
        case 1:
        case 2:
            return left ? ArmL : ArmR;
        case 8:
        case 9:
            return left ? ElbowL : ElbowR;
        case 14:
        case 15:
            return left ? HandL : HandR;
        }
        break;
    case Zone::Leg:
        switch (patch.row) {
        case 1:
        case 2:
            return left ? ThighL : ThighR;
        case 8:
        case 9:
            return left ? KneeL : KneeR;
        case 15:
        case 16:
            return left ? FootL : FootR;
        }
        break;
    default:
        break;
    }
    return -1;
}
Bands measure(const Mesh &body, float center) {
    const auto &patches = bodyPatches();
    const auto stride = body.faces.size() / patches.size();
    Bands bands{};
    if ((stride != 4 && stride != 16 && stride != 64) || stride * patches.size() != body.faces.size())
        return bands;
    auto matrix = body.transform.matrix();
    for (int i = 0; i < body.faces.size(); ++i) {
        auto &patch = patches.at(i / stride);
        if (landmark(patch, true) < 0)
            continue;
        auto &face = body.faces.at(i);
        if (face.size() != 4)
            continue;
        V c;
        for (int v : face)
            c += body.points.at(v);
        c = matrix.map(c * .25f);
        auto &band = bands[landmark(patch, c.x() > center)];
        band.sum += c;
        ++band.count;
    }
    return bands;
}
} // namespace
void fitSkeleton(Rig &r, const Scene &s) {
    const auto &a = s.anatomy;
    static const auto male = measure(bodyMaster(false), 0);
    static const auto female = measure(bodyMaster(true), 0);
    const auto &reference = a.profile == "female" ? female : male;
    const auto measured = measure(s.meshes.first(), a.origin.x());
    // Compare measured centers with the proportion-mapped original. Preserve
    // offsets such as the hinge behind the kneecap instead of centering every joint.
    float maxTravel = .022f * a.params["height"].toDouble() * .01f;
    for (int j = 0; j < JointCount; ++j) {
        auto &base = reference[j];
        auto &band = measured[j];
        if (!base.count || band.count < base.count / 2)
            continue;
        V predicted = bodyLandmark(a, 1000.f * base.sum / base.count);
        V delta = band.sum / band.count - predicted;
        if (delta.length() > maxTravel)
            delta = delta.normalized() * maxTravel;
        r[j] += delta;
        if (j == Chest) {
            r[ClavicleL] += delta;
            r[ClavicleR] += delta;
        }
        if (j == Head)
            r[HairTip] += delta;
        if (j == Hips)
            r[CoatTip] += delta;
    }
}
} // namespace deylam
