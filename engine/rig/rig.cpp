#include "wardrobe/cape.h"
#include "animation/motion.h"
#include "wardrobe/atelier.h"
#include "wardrobe/train.h"
#include "appearance/strands.h"
#include "rig/footrig.h"
#include "anatomy/master.h"
#include "appearance/identity.h"

namespace deylam {
bool motionReady(const Scene &s) { return nativeBody(s) && currentMaster(s); }
namespace {
// Measure each foot separately on the evaluated surface. The continuous
// sole has no independent toe loops, so fingerMap cannot supply these pivots.
void placeFeet(Rig &rig, const Mesh &body) {
    const auto mat = body.transform.matrix();
    for (int side : {1, -1}) {
        const V ankle = rig[side > 0 ? FootL : FootR];
        const float h = ankle.y();
        QList<V> samples;
        float inner = 2 * h, outer = 0, front = 0;
        float back = 0, medial = 2 * h, lateral = 0;
        for (auto v : body.points) {
            V p = mat.map(v);
            p[0] *= side;
            // Centre the hindfoot beneath the Achilles tendon, independent
            // of toe spread and the width of the forefoot.
            if (p.x() > 0 && p.z() < -.20f * h && p.y() < .68f * h) {
                back = std::min(back, p.z());
                medial = std::min(medial, p.x());
                lateral = std::max(lateral, p.x());
            }
            if (p.x() <= 0 || p.y() > .58f * h || p.z() < .76f * h)
                continue;
            samples << p;
            inner = std::min(inner, p.x());
            outer = std::max(outer, p.x());
            front = std::max(front, p.z());
        }
        const float center = lateral > medial ? side * .5f * (medial + lateral) : ankle.x();
        rig[side > 0 ? HeelL : HeelR] = V(center, .37f * h, back < -.25f * h ? .55f * back : -.31f * h);
        if (outer - inner < .35f * h || front < h) {
            inner = .78f * h;
            outer = 1.8f * h;
            front = 1.96f * h;
            samples.clear();
        }
        const float width = outer - inner;
        rig[side > 0 ? ForefootL : ForefootR] = V(side * (inner + .50f * width), .29f * h, .34f * front);
        for (int i = 0; i < 5; i++) {
            int d = i + (side > 0 ? 0 : 5);
            // The lateral rays splay towards the little toe. Prefer the apex
            // in the ray's own strip over a longer neighbouring digit.
            float x = inner + width * std::array{.235f, .505f, .686f, .821f, .937f}[i];
            V tip(x, (.18f - .016f * i) * h, front * (1 - .014f * i * i));
            float best = 0;
            for (auto p : samples) {
                float dx = (p.x() - x) / width;
                if (std::abs(dx) > .067f)
                    continue;
                // On a coarse cage the nearest sample may be the flank of the
                // little toe. Prefer the apex within its strip before binding.
                float penalty = rig.preserveVolume ? 16.f : 100.f;
                float score =
                    p.z() - width * dx * dx * penalty - .2f * std::abs(p.y() - (.16f - .014f * i) * h);
                if (score > best) {
                    best = score;
                    tip = p;
                }
            }
            tip[0] *= side;
            rig.tips[10 + d] = tip;
            float length = front * std::array{.315f, .298f, .272f, .245f, .217f}[i];
            V root(side * (inner + width * std::array{.23f, .445f, .61f, .756f, .889f}[i]),
                   (.215f - .017f * i) * h, tip.z() - length);
            // Keep the hinge in the fleshy centre even if the foremost
            // vertex of a low-resolution cap lies on its plantar surface.
            V end(tip.x(), (.163f - .014f * i) * h, tip.z());
            for (int k = 0; k < toeSegments(d); k++) {
                float t = k == 0 ? 0.f : i == 0 ? .54f : k == 1 ? .43f : .72f;
                rig[toeJoint(d, k)] = root + (end - root) * t;
            }
        }
    }
}
// The same release point drives guide placement and the skin ramp.
constexpr float pinned = .36f;
void attachLocks(const Scene &s, Rig &rig, int limit) {
    // Under a hood the hair has no room to swing.
    rig.hooded = hoodUp(s.anatomy.outfit);
    if (rig.hooded)
        return;
    QList<HairChain> paths;
    QStringList names;
    for (int i = firstLock(s); i < s.meshes.size(); ++i) {
        const auto &mesh = s.meshes.at(i);
        const int rings = (mesh.points.size() - 2) / lockSides;
        if (rings < 2 || rings * lockSides + 2 != mesh.points.size() || mesh.parent != "Cabello")
            continue;
        auto center = [&](int ring) {
            if (ring == rings)
                return mesh.points.last();
            V sum;
            for (int k = 0; k < lockSides; ++k)
                sum += mesh.points.at(ring * lockSides + k);
            return sum / lockSides;
        };
        HairChain path;
        const auto mat = mesh.transform.matrix();
        for (int k = 0; k < hairLinks; ++k) {
            float u = std::lerp(pinned, 1.f, float(k) / hairLinks) * rings;
            int a = int(u);
            path[k] = mat.map(center(a) + (center(a + 1) - center(a)) * (u - a));
        }
        path.back() = mat.map(center(rings));
        paths << path;
        names << mesh.name;
    }
    // Farthest-first sampling covers short bangs as well as long strands.
    // Compare whole paths so crossing tips do not exchange their anchors.
    QList<float> nearest(paths.size(), std::numeric_limits<float>::max());
    int next = 0;
    while (next >= 0 && next < paths.size() && rig.hairChains.size() < limit) {
        const auto &guide = paths.at(next);
        const int id = rig.hairChains.size();
        rig.hairChains << guide;
        float farthest = 0;
        next = -1;
        for (int i = 0; i < paths.size(); ++i) {
            float d = 0;
            for (int k = 0; k <= hairLinks; ++k)
                d += (paths.at(i)[k] - guide[k]).lengthSquared();
            if (d < nearest[i]) {
                nearest[i] = d;
                rig.lockChains.insert(names.at(i), id);
            }
            if (nearest[i] > farthest) {
                farthest = nearest[i];
                next = i;
            }
        }
    }
}
} // namespace
Rig skeleton(const Scene &s) {
    require(motionReady(s), "Motion requiere un cuerpo nativo activo");
    auto &a = s.anatomy;
    bool female = a.profile == "female";
    Rig rig;
    rig.correctives = s.motion.correctives;
    rig.dualMix = s.motion.dualQuaternion * .01f;
    rig.preserveVolume = s.motion.preserveVolume;
    rig.twist = s.motion.rig.twist;
    rig.muscle = .01f * s.motion.rig.muscle;
    auto mark = [&](int id, float x, float y, float z = 0) { rig[id] = bodyLandmark(a, V(x, y, z)); };
    mark(Hips, 0, 930);
    mark(Spine, 0, 1080);
    mark(Chest, 0, 1280);
    mark(Neck, 0, 1530);
    mark(Head, 0, 1574);
    mark(HairTip, 0, 1675, -32);
    mark(CoatTip, 0, 1010);
    if (auroraCut(a.outfit) && a.outfit["coat"].toBool())
        rig.trainLength = a.outfit["length"].toInt() * a.params["height"].toDouble() / 18000.;
    for (int side : {-1, 1}) {
        int arm = side > 0 ? ArmL : ArmR, leg = side > 0 ? ThighL : ThighR;
        mark(side > 0 ? ClavicleL : ClavicleR, side * 22, 1488, 52);
        for (int i = 0; i < 3; i++) {
            float t = i == 0 ? 0 : i == 1 ? 303 : 542;
            mark(arm + i, side * ((female ? 160 : 190) + .755f * t), 1450 - .656f * t,
                 std::max(0.f, t - 302) * .145f);
        }
        mark(leg, side * (female ? 91 : 83), 893);
        // Put the hinge behind the patella so the back of the knee can fold.
        mark(leg + 1, side * 108, 465, -16);
        mark(leg + 2, side * 120, 92);
    }
    // Sample joint centres from the evaluated rings, so an edited hand or a
    // different body profile does not inherit the neutral hand's pivots.
    const auto &body = s.meshes.first();
    const auto &digits = fingerMap(body);
    auto mat = body.transform.matrix();
    std::array<int, JointCount> counts{};
    for (int i = 0; i < digits.size(); ++i) {
        auto [digit, t] = digits[i];
        if (digit < 0)
            continue;
        const bool thumb = digit % 5 == 0;
        if (t == (thumb ? 6 : 7))
            rig.tips[digit] = mat.map(body.points[i]);
        // The thumb's first free ring is the MCP. Its metacarpal
        // originates inside the palm, proximal to the web.
        for (int k = thumb ? 1 : 0; k < 3; ++k) {
            float row = thumb ? 2 * k - 1 : 1 + 2 * k;
            if (t != row)
                continue;
            int j = fingerJoint(digit, k);
            rig[j] += mat.map(body.points[i]);
            counts[j]++;
        }
    }
    for (int j = FirstFinger; j < ForefootL; ++j)
        if (counts[j])
            rig[j] /= counts[j];
    for (int digit : {0, 5}) {
        int base = fingerJoint(digit);
        auto wrist = rig[digit ? HandR : HandL];
        rig[base] = wrist + .41f * (rig[base + 1] - wrist);
    }
    if (s.motion.rig.autoFit)
        fitSkeleton(rig, s);
    placeFeet(rig, body);
    if (s.motion.rig.adaptiveFeet)
        fitToes(rig, body, s.motion.rig.pivots);
    for (auto [j, delta] : s.motion.rig.pivots.asKeyValueRange())
        rig[j] += .001f * delta;
    if (s.motion.rig.ground || s.motion.rig.balance) {
        const auto weights = bindSkin(rig, body);
        const float ankle = std::max(rig[FootL].y(),rig[FootR].y());
        for (int i=0;i<body.points.size();++i) {
            V p=mat.map(body.points[i]);
            if (p.y() < ankle*1.12f)
                rig.soles.append({p,weights[i]});
        }
    }
    rig.hoodDown = a.outfit["hoodDown"].toBool();
    const bool cloth = s.motion.physics && s.motion.clothSwing && duration(s.motion) &&
                       !a.outfit.empty() && a.outfit["simulate"].toBool(true);
    if (!a.hair.locks.empty() && s.motion.physics && s.motion.secondaryDynamics)
        attachLocks(s, rig, cloth && (panelTrain(a.outfit) || caped(a.outfit)) ? panelChains : maxChains);
    if (cloth)
        attachCloth(s, rig);
    return rig;
}
namespace {
float ramp(float a, float b, float x) {
    float u = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return u * u * (3 - 2 * u);
}
Skin blend(int a, int b, float t) {
    int w = qRound(255 * t);
    return {{quint8(a), quint8(b)}, {quint8(255 - w), quint8(w)}};
}
// A pure smoothstep concentrates the gradient half way down each limb.
// Keep more of the falloff linear on the long bones and short toe rays.
float roll(float a, float b, float x, float linear) {
    float u = std::clamp((x - a) / (b - a), 0.f, 1.f);
    return std::lerp(u * u * (3 - 2 * u), u, linear);
}
Skin guidedHinge(int joint, float t, float width, float ease) {
    int limb = t < 1 ? parentJoint[joint] : joint;
    float u = std::min(std::abs(t - 1) / width, 1.f);
    float influence = roll(0, 1, u, .8f);
    // Ease out towards the shafts. A constant gradient all the way to the end of the band stretches
    // the thigh and calf at deep flexion, and leaves two corners next to the point of the elbow.
    influence = std::lerp(influence, u * (2 - u), ease);
    return blend(supportIndex(joint), limb, influence);
}
// Transfer equal shares from each half to the intermediate rotation.
// Quantize only the transferred mass to keep the original byte sum exact.
Skin hinge(int a, int b, float t, float strength, float taper = 1.f) {
    Skin s = blend(a, b, t);
    if (strength <= 0)
        return s;
    // Smooth the peak of the auxiliary influence at the crease.
    const int available = std::min(s.weights[0], s.weights[1]);
    const float u = available / 255.f;
    const int share = qRound(available * strength * (1.f - taper * u));
    s.weights[0] -= share;
    s.weights[1] -= share;
    s.joints[2] = quint8(supportIndex(b));
    s.weights[2] = 2 * share;
    return s;
}
constexpr float archEnd = 1.12f; // In units of the forefoot pivot's forward reach.
// Blend along each ray and between neighbouring rays. At a web this is
// two pairs of joints, the maximum carried by both Vulkan and glTF.
Skin toeSkin(const Rig &r, V p, int forefoot, int owner) {
    int first = forefoot == ForefootL ? 0 : 5;
    auto length = [&](int d) { return std::max(.0001f, r.tips[10 + d].z() - r[toeJoint(d)].z()); };
    auto fraction = [&](int d) { return (p.z() - r[toeJoint(d)].z()) / length(d); };
    auto center = [&](int d) {
        return std::lerp(std::abs(r[toeJoint(d)].x()), std::abs(r.tips[10 + d].x()),
                         std::clamp(fraction(d), 0.f, 1.f));
    };
    const bool fitted = r.toeFit && r.toeFit->fitted[first / 5];
    auto chain = [&](int d) {
        int base = toeJoint(d);
        float t = fraction(d);
        if (r.preserveVolume && t < .26f) {
            // Spread flexion over the ball, keeping the shaft of each toe rigid.
            float start = std::clamp((archEnd * r[forefoot].z() - r[base].z()) / length(d), -.70f, 0.f);
            return blend(forefoot, base, roll(start, .26f, t, fitted ? .57f : .5f));
        }
        if (t < .20f)
            return blend(forefoot, base, ramp(-.26f, .20f, t));
        if (fitted) {
            // Scale the bend envelope to the measured thickness. Never let
            // adjacent hinges overlap or recruit another toe at the pad.
            const bool big = d % 5 == 0;
            const int k = big || t < .575f ? 1 : 2;
            const float joint = big ? .54f : k == 1 ? .43f : .72f;
            const float radius = r.toeFit->radius[base + k - FirstToe];
            const float width = std::clamp(.9f * radius / length(d), .10f, big ? .24f : .145f);
            return blend(base + k - 1, base + k, roll(joint - width, joint + width, t, .6f));
        }
        if (d % 5 == 0)
            return blend(base, base + 1, ramp(.32f, .76f, t));
        if (t < .57f)
            return blend(base, base + 1, ramp(.26f, .57f, t));
        return blend(base + 1, base + 2, ramp(.57f, .87f, t));
    };
    float x = std::abs(p.x());
    if (owner >= first && owner < first + 5 && fitted) {
        // Follow the connected toe even where it leans into its neighbour's
        // lateral band. Fade the shared web over the first part of the ray.
        const float web = r.toeFit->web[owner];
        const float end = std::lerp(web, r.tips[10 + owner].z(), .34f);
        if (p.z() >= end)
            return chain(owner);
        x = std::lerp(x, center(owner), ramp(web, end, p.z()));
    }
    for (int d = first; d < first + 4; d++) {
        float a = center(d), b = center(d + 1);
        if (x > b)
            continue;
        float along = std::min(fraction(d), fraction(d + 1));
        float width = std::lerp(.49f, .17f, ramp(-.1f, .55f, along));
        float mid = d == first ? .59f : .50f;
        float mix = ramp(mid - width, mid + width, (x - a) / std::max(b - a, .0001f));
        if (mix <= 0)
            return chain(d);
        if (mix >= 1)
            return chain(d + 1);
        auto u = chain(d), v = chain(d + 1);
        int right = qRound(255 * mix), left = 255 - right;
        int l = qRound(u.weights[0] * left / 255.f), rr = qRound(v.weights[0] * right / 255.f);
        Skin skin{{u.joints[0], u.joints[1], v.joints[0], v.joints[1]},
                  {quint8(l), quint8(left - l), quint8(rr), quint8(right - rr)}};
        // Adjacent rays can share the forefoot or an intermediate joint.
        for (int i = 0; i < 2; i++)
            for (int j = 2; j < 4; j++)
                if (skin.joints[i] == skin.joints[j]) {
                    skin.weights[i] += skin.weights[j];
                    skin.weights[j] = 0;
                }
        return skin;
    }
    return chain(first + 4);
}
} // namespace
QList<Skin> bindSkin(const Rig &r, const Mesh &m) {
    const bool face = m.name.startsWith("Face."), hair = m.name.startsWith("Hair.");
    const bool panel =
        m.name == "Wear.Tabard" || m.name == "Wear.Insignia" || m.name == "Wear.Embroidery";
    const bool coat = m.name == "Wear.TrainLining" || m.name == "Wear.Coat" || m.name == "Wear.Hem" ||
                      m.name == "Wear.Piping";
    const bool cape = m.name.startsWith("Wear.Cape");
    if ((coat || cape || m.name == "Wear.Ribbons" || m.name == "Wear.RibbonTrim") && r.cloth) {
        auto weights = clothWeights(r, m);
        if (!weights.empty())
            return weights;
    }
    const bool mantle = m.name == "Wear.ShoulderMantle" || m.name == "Wear.ShoulderLining";
    const bool hood = m.name.startsWith("Wear.Hood");
    const bool arms = m.name == "Body" || m.name == "Wear.Doublet" || m.name == "Wear.Cuffs" ||
                      m.name == "Wear.Brass" || m.name == "Wear.Bracers" ||
                      m.name.startsWith("Wear.Shoulder");
    const float unit = (r[Chest].y() - r[Spine].y()) / 200;
    // Share flexion across the sternum and collar. A short ramp can fold
    // the front of the throat when the chin moves towards the chest.
    auto neckWeight = [&](float y) { return ramp(-65, 0, (y - r[Neck].y()) / unit); };
    auto mat = m.transform.matrix();
    // Native locks contain complete rings followed by the root and tip poles.
    // Give each ring one weight so the section stays round as the lock bends.
    const int rings = (m.points.size() - 2) / lockSides;
    const int chain = hair ? r.lockChains.value(m.name, -1) : -1;
    if (chain >= 0 && rings > 1 && rings * lockSides + 2 == m.points.size()) {
        const int first = bodyPalette + chain * hairLinks;
        auto weight = [&](float t) {
            const float u = std::clamp((t - pinned) / (1 - pinned), 0.f, 1.f) * hairLinks;
            const int k = std::min(int(u), hairLinks - 1);
            return blend(k ? first + k - 1 : int(Head), first + k, u - k);
        };
        QList<Skin> weights;
        weights.reserve(m.points.size());
        for (int i = 0; i < rings; ++i) {
            const auto section = weight(float(i) / rings);
            for (int j = 0; j < lockSides; ++j)
                weights << section;
        }
        weights << weight(0) << weight(1);
        return weights;
    }
    const bool segmented = r.toeFit && m.name == "Body" && r.toeFit->owner.size() == m.points.size();
    // Pair a shorter half-angle band with the sliding corrective. Without
    // that extra skin travel a narrow band overstretches the outside fold.
    const float elbowFit = .01f * r.correctives[1];
    const float kneeFit = .01f * r.correctives[2];
    const float hipFit = .01f * r.correctives[3];
    auto sample = [&](V p, int index) {
        float y = p.y();
        if (face || m.name == "Hair.Cap" || (hair && r.hooded))
            return blend(Head, Head, 0);
        if (hair)
            return blend(Head, HairTip, ramp(0, 240 * unit, r[HairTip].y() - y));
        // Without its simulation the cape hangs from the chest and closes in on the hips.
        if (cape)
            return blend(Chest, Hips, ramp(60, 420, (r[Chest].y() - y) / unit));
        // Worn down, it rests on the back and only its seam follows the neck.
        if (hood && r.hoodDown)
            return blend(Chest, Neck, .4f * ramp(-10, 40, (y - r[Neck].y()) / unit));
        if (hood) {
            // The hood turns with the head. Its gathered end rests on the shoulders.
            const float rise = (y - r[Neck].y()) / unit;
            const float head = ramp(12, 66, rise), chest = 1 - ramp(-6, 34, rise);
            const int a = qRound(255 * head), c = qRound((255 - a) * chest);
            return Skin{{Head, Chest, Neck, 0}, {quint8(a), quint8(c), quint8(255 - a - c), 0}};
        }
        if (mantle) {
            // Anchor the folded end on the sternum. Across the sleeve, turn the
            // entire cross-section together, even above the neck's usual cutoff.
            float across = -p.x() / unit;
            float edge = -r[ArmR].x() / unit;
            if (across < edge)
                return blend(Chest, ClavicleR, ramp(45, edge, across));
            // Keep the upper edge away from the cheek on overhead reaches.
            const float high = ramp(0, 110, (y - r[ArmR].y()) / unit);
            return blend(ClavicleR, ArmR, ramp(edge, edge + 90, across) * (1 - .44f * high));
        }
        int arm = p.x() > 0 ? ArmL : ArmR, leg = p.x() > 0 ? ThighL : ThighR;
        auto along = [&](int a, int b) {
            auto axis = r[b] - r[a];
            return V::dotProduct(p - r[a], axis) / axis.lengthSquared();
        };
        if (arms && y < r[Neck].y() + 30 * unit && y > r[Hips].y() - 130 * unit) {
            float t = along(arm, arm + 1);
            float lateral = (std::abs(p.x()) - std::abs(r[arm].x())) / unit;
            // Below the armpit the torso and thighs project along the same axis
            // as the sleeve. Reject points too far inside that axis.
            float inner = (r[arm].y() - y) / unit - lateral * .9f;
            float above = (y - r[arm].y()) / unit;
            float root = ramp(-56, 40, lateral) * ramp(-.16f, .24f, t) * (1 - ramp(90, 157, inner));
            // Across the crown, spread rotation along the humerus. On the
            // underside keep the narrower fold between sleeve and rib cage.
            float cap = ramp(-15, 58, .656f * lateral + .755f * above);
            float rounded = ramp(-.34f, .37f, t);
            float shoulder = std::lerp(root, rounded, cap);
            if (r.preserveVolume) {
                // Give the axillary fold more room on the rib cage. Keep the
                // crown closer to the humerus as the arm swings behind it. The
                // flank below stays on the ribs, or a raised arm swings it out.
                float axilla =
                    ramp(-134, 102, lateral) * ramp(-.35f, .36f, t) * (1 - ramp(64, 139, inner));
                shoulder = std::lerp(axilla, ramp(-.46f, .48f, t), cap);
            }
            float collar = ramp(48, 162, std::abs(p.x()) / unit) * ramp(-160, -8, above) *
                           (1 - ramp(-12, 21, (y - r[Neck].y()) / unit));
            if (r.preserveVolume) {
                // Let the shoulder field meet the neck before the head takes over.
                float below = 1 - ramp(-32, 0, (y - r[Neck].y()) / unit);
                shoulder *= below;
                collar *= below;
            }
            if (shoulder > 0 || collar > 0) {
                if (t < .6f) {
                    int clavicle = arm == ArmL ? ClavicleL : ClavicleR;
                    int a = qRound(255 * shoulder), c = qRound((255 - a) * collar);
                    float outer = ramp(82, 134, std::abs(p.x()) / unit);
                    float neck = (y - r[Neck].y()) / unit;
                    float throat = r.preserveVolume ? std::lerp(neckWeight(y), ramp(-32, 0, neck), outer)
                                                    : neckWeight(y);
                    int n = qRound((255 - a - c) * throat);
                    if (r.preserveVolume && y < r[Chest].y() + 120 * unit && !n) {
                        // Match the trunk field at the edge of the sleeve.
                        int spine =
                            qRound((255 - a - c) * (1 - ramp(-120, 120, (y - r[Chest].y()) / unit)));
                        return Skin{{Chest, quint8(clavicle), quint8(arm), Spine},
                                    {quint8(255 - a - c - spine), quint8(c), quint8(a), quint8(spine)}};
                    }
                    if (r.preserveVolume && !n && c && a) {
                        // Fade before the fourth slot is needed by spine or neck.
                        float lower = ramp(120, 155, (y - r[Chest].y()) / unit);
                        outer *= ramp(-32, -62, neck);
                        float upper = ramp(-65, -92, neck);
                        int share = qRound(.55f * std::min(a, c) * lower * std::max(outer, upper) *
                                           (1 - neckWeight(y)));
                        return Skin{{Chest, quint8(clavicle), quint8(arm), quint8(supportIndex(arm))},
                                    {quint8(255 - a - c), quint8(c - share), quint8(a - share),
                                     quint8(2 * share)}};
                    }
                    return Skin{{Chest, quint8(clavicle), quint8(arm), Neck},
                                {quint8(255 - a - c - n), quint8(c), quint8(a), quint8(n)}};
                }
                if (t < 1.4f) {
                    // Turn the inner side of the elbow in a shorter band, so that
                    // the crease closes instead of opening like a bent hose.
                    if (r.preserveVolume)
                        t = 1 + (t - 1) * std::lerp(1.f, 1.48f, ramp(0, 32, (p.z() - r[arm + 1].z()) / unit));
                    return r.preserveVolume ? guidedHinge(arm + 1, t, std::lerp(.39f, .265f, elbowFit),
                                                          .61f * elbowFit)
                                            : blend(arm, arm + 1, ramp(.78f, 1.22f, t));
                }
                return hinge(arm + 1, arm + 2, ramp(.79f, 1.13f, along(arm + 1, arm + 2)),
                             r.preserveVolume ? .9f : 0.f);
            }
        }
        if (coat || panel) {
            // Gold edging and embroidery follow the cloth. Fade smoothly across
            // the centre so opposite strides cannot split the back seam.
            const float drop = (r[CoatTip].y() - y) / unit;
            if (panel)
                return blend(Hips, CoatTip, ramp(0, 320, drop));
            // Keep a split train's back on its swing joint, clear of the heels.
            // Each front panel follows its own thigh past the slit.
            const float front = r.trainLength > 0 ? ramp(-95, 86, p.z() / unit) : 0;
            int total = qRound(255 * ramp(0, 320, drop));
            int thigh = qRound(total * (r.trainLength > 0 ? front : .78f));
            float seam = std::lerp(104.f, 29.f, front) * unit;
            int left = qRound(thigh * ramp(-seam, seam, p.x()));
            return Skin{
                {Hips, CoatTip, ThighL, ThighR},
                {quint8(255 - total), quint8(total - thigh), quint8(left), quint8(thigh - left)}};
        }
        if (y < r[Hips].y() + 60 * unit) {
            float t = (r[leg].y() - y) / (r[leg].y() - r[leg + 1].y());
            const float kneeBand = std::lerp(.44f, .26f, kneeFit);
            // The skin over the patella slides a long way. Let the front share the turn with
            // more of the thigh and with less of the shin.
            const float ahead = ramp(0, 45, (p.z() - r[leg + 1].z()) / unit);
            const float kneeCap = std::lerp(1.f, .864f, ahead);
            const float shaft = r.preserveVolume ? 1 - kneeBand / kneeCap : .55f;
            if (t < shaft) {
                // Keep the central bridge attached to the pelvis, then release
                // the inner thigh gradually as the two legs separate.
                float inside = ramp(0, std::abs(r[leg].x()), std::abs(p.x()));
                float release = ramp(0, .33f, t);
                float start = r.preserveVolume ? (r[leg].y() - r[Hips].y() - 60 * unit) /
                                                     (r[leg].y() - r[leg + 1].y())
                                               : -.2f;
                // Ease into the shaft. A short band leaves a hump on a lifted thigh.
                const float end = std::min(std::lerp(.53f, .65f, hipFit), shaft);
                float flexion = ramp(start, r.preserveVolume ? end : .44f, t);
                return blend(Hips, leg, flexion * std::lerp(inside, 1.f, release));
            }
            if (t < 1.45f) {
                // Spread stretch on both sides. The patella has its own
                // localized response on top of the central support.
                if (r.preserveVolume) {
                    // The calf turns with the shin. Spreading the hinge over it sinks
                    // the muscle next to the crease and leaves a corner below.
                    const float behind = ramp(0, 55, (r[leg + 1].z() - p.z()) / unit);
                    t = 1 + (t - 1) * (t > 1 ? std::lerp(std::lerp(1.f, .8f, ahead), 1.55f, behind) : kneeCap);
                    return guidedHinge(leg + 1, t, kneeBand, std::lerp(.65f, .8f, kneeFit));
                }
                float width = std::lerp(.42f, .26f, ramp(-30, 50, p.z() / unit));
                return blend(leg, leg + 1, ramp(1 - width, 1 + width, t));
            }
            // Carry the instep with the foot and gradually release the Achilles tendon.
            int foot = leg + 2, fore = foot == FootL ? ForefootL : ForefootR;
            Skin skin;
            if (r.preserveVolume) {
                // A sloped band follows the front of the ankle up from the instep.
                // Release the shin above the heel pad even in deep dorsiflexion.
                float h = std::max(.001f, r[foot].y());
                float height = (y - h) / h;
                float dorsal = ramp(0, h, p.z() - r[foot].z());
                // End the transition before entering the knee band, even on short legs.
                float limit = std::lerp(r[leg].y(), r[leg + 1].y(), 1.45f) / h - 1;
                const bool fitted = r.toeFit && r.toeFit->fitted[foot == FootR];
                float top = std::clamp(limit - .43f * dorsal, 0.f, 1.58f);
                float ankle = roll(top, -.48f, height - .43f * dorsal, .6f);
                // Release the shin sooner without moving the centre of the
                // ankle blend or altering the heel and sole weights.
                if (fitted && ankle < .5f)
                    ankle *= std::lerp(.85f, 1.f, ramp(0, .5f, ankle));
                // On a fitted foot, carry 70% at the crease with the half-angle
                // joint. This limits pinching even under linear glTF skinning.
                skin = hinge(leg + 1, foot, ankle, 1.f, fitted ? .6f : 1.f);
            } else {
                float instep = ramp(0, 80, (p.z() - r[foot].z()) / unit);
                skin = blend(leg + 1, foot, ramp(.81f, 1.10f, along(leg + 1, foot) + .08f * instep));
            }
            float reach = p.z() / r[fore].z();
            if (reach < archEnd || skin.weights[0] || skin.weights[2]) {
                // Only split the foot's share. The shin keeps its original
                // influence and the arch separates heel and forefoot motion.
                int joint = fore;
                float influence = ramp(.48f, archEnd, reach);
                if (reach < .30f) {
                    joint = foot == FootL ? HeelL : HeelR;
                    influence = ramp(.18f * r[foot].y(), r[joint].z(), p.z()) *
                                ramp(.95f, .44f, p.y() / r[foot].y());
                }
                if (influence <= 0)
                    return skin;
                int share = qRound(skin.weights[1] * influence);
                skin.weights[1] -= share;
                int slot = skin.weights[2] ? 3 : 2;
                skin.joints[slot] = quint8(joint);
                skin.weights[slot] = quint8(share);
                return skin;
            }
            if (m.name == "Wear.Vamps" || m.name == "Wear.SoleTrim" || m.name == "Wear.Outsoles")
                return blend(foot, fore, 1);
            return toeSkin(r, p, fore, segmented ? r.toeFit->owner[index] : -1);
        }
        if (y < r[Spine].y() + 70 * unit)
            return blend(Hips, Spine, ramp(-80, 70, (y - r[Spine].y()) / unit));
        if (y < r[Chest].y() + 120 * unit)
            return blend(Spine, Chest, ramp(-120, 120, (y - r[Chest].y()) / unit));
        if (y < r[Neck].y())
            return blend(Chest, Neck, neckWeight(y));
        return blend(Neck, Head, ramp(r[Neck].y(), r[Head].y(), y));
    };
    // Continue the first thumb joint into the thenar pad, fading to the
    // hand before the wrist and the index. Use the same field on both
    // sides of the shared palm seam, including subdivided vertices.
    auto thenar = [&](int base, V p) {
        auto axis = r[base + 1] - r[base];
        auto from = p - r[base];
        float u = V::dotProduct(from, axis) / std::max(axis.lengthSquared(), 1e-9f);
        float distance = (from - axis * u).length();
        return ramp(-.4f, .93f, u) * (1 - ramp(13 * unit, 40 * unit, distance)) *
               (1 - ramp(1.08f, 1.86f, u));
    };
    QList<Skin> result;
    result.reserve(m.points.size());
    const auto &digits = fingerMap(m);
    for (int i = 0; i < m.points.size(); ++i) {
        if (digits.empty() || digits[i].digit < 0) {
            auto p = mat.map(m.points[i]);
            auto skin = sample(p, i);
            if (!digits.empty()) {
                int base = fingerJoint(p.x() > 0 ? 0 : 5);
                // Split only the hand's share. Replacing the entire skin here
                // would snap the forearm blend to 100% hand at the pad boundary.
                if (skin.joints[1] == parentJoint[base]) {
                    int share = qRound(skin.weights[1] * thenar(base, p));
                    skin.weights[1] -= share;
                    int slot = skin.weights[2] ? 3 : 2;
                    skin.joints[slot] = quint8(base);
                    skin.weights[slot] = quint8(share);
                }
            }
            result.append(skin);
            continue;
        }
        auto [digit, t] = digits[i];
        int base = fingerJoint(digit);
        bool thumb = digit % 5 == 0;
        if (thumb) {
            if (t < 2) {
                float mcp = ramp(.4f, 2.f, t);
                float cmc = std::lerp(thenar(base, mat.map(m.points[i])), 1.f, ramp(0, 1.4f, t));
                int distal = qRound(255 * mcp), proximal = qRound((255 - distal) * cmc);
                result.append(Skin{{quint8(parentJoint[base]), quint8(base), quint8(base + 1)},
                                   {quint8(255 - distal - proximal), quint8(proximal), quint8(distal)}});
            } else
                result.append(blend(base + 1, base + 2, ramp(2.1f, 3.9f, t)));
            continue;
        }
        constexpr float mid = 3, end = 5, width = 1;
        if (t < mid - width)
            result.append(blend(parentJoint[base], base, ramp(0, mid - width, t)));
        else if (t < end - width)
            result.append(blend(base, base + 1, ramp(mid - width, mid + width, t)));
        else
            result.append(blend(base + 1, base + 2, ramp(end - width, end + width, t)));
    }
    if (r.twist || r.muscle)
        for (int i=0;i<result.size();++i)
            bindHelpers(r,mat.map(m.points[i]),result[i]);
    if (arms || m.name.startsWith("Wear."))
        bindCorrectives(r,m,result);
    return result;
}
} // namespace deylam
