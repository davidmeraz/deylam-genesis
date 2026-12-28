#include "cloth.h"
#include "atelier.h"
#include "cliptime.h"
#include <numbers>

namespace deylam {
QList<PatchGrid> coatPattern(bool train, bool closed) {
    using enum Panel;
    if (train) {
        QList<PatchGrid> parts{{Coat, 128, 28, 0, 1, 1, -1, 0},
                               {Lining, 128, 28, 0, 1, 1, -1, -5},
                               {Hem, 128, 2, 0, 1, 1, -.06f, 3},
                               {Piping, 128, 1, 0, 1, .94f, -.012f, 4}};
        for (float start : {0.f, .993f}) {
            parts << PatchGrid{Hem, 2, 28, start, .007f, 1, -1, 4};
            parts << PatchGrid{Piping, 1, 28, start, .002f, 1, -1, 6};
        }
        for (float start : {.121f, .879f})
            parts << PatchGrid{Piping, 1, 28, start, .002f, .925f, -.925f, 2};
        return parts;
    }
    QList<PatchGrid> parts{{Coat, 128, 19, 0, 1, 1, -1, 0},
                           {Hem, 128, 2, 0, 1, 1, -.064f, 3},
                           {Piping, 128, 1, 0, 1, .936f, -.018f, 4}};
    if (!closed)
        for (float start : {0.f, .991f})
            parts << PatchGrid{Piping, 2, 19, start, .009f, 1, -1, 5};
    return parts;
}

namespace {
constexpr int strips = 2, segments = 10, width = 5;
static_assert(strips * segments <= clothCount);
constexpr int cols = clothColumns, rows = clothRows, nodes = cols + clothCount;
using Grid = std::array<V, nodes>;
V mix(V a, V b, float t) { return a + (b - a) * t; }
struct Link {
    int a, b;
    float length, stiffness;
};
} // namespace

struct Cloth {
    std::array<SkinPoint, nodes> bind;
    bool closed = false, ribbons = false;
    float weight, flex, drag;
};
int Rig::clothSize() const { return cloth->ribbons ? strips * segments : clothCount; }
V Rig::clothPosition(int index) const { return cloth->bind[cols + index].point; }

// Sample the original cut, including existing DGEN meshes. The old pose is
// retained as a moving guide so the front slit still clears a lifted knee.
void attachCloth(const Scene &s, Rig &rig) {
    const auto &p = s.anatomy.outfit;
    auto cloth = std::make_shared<Cloth>();
    cloth->weight = .01f * p["weight"].toInt(50);
    cloth->flex = .01f * p["flexibility"].toInt(50);
    cloth->drag = .01f * p["dissipation"].toInt(50);
    if (!p["coat"].toBool()) {
        // On the short cut, reuse the cloth palette for two independent chains.
        const auto tails = std::ranges::find(s.meshes, "Wear.Ribbons", &Mesh::name);
        if (!auroraCut(p) || !p["belt"].toBool() || tails == s.meshes.end() ||
            tails->points.size() != 2 * strips * (segments + 1) * width)
            return;
        cloth->ribbons = true;
        const auto mat = tails->transform.matrix();
        for (int k = 0; k < strips; ++k)
            for (int j = 0; j <= segments; ++j) {
                const int row = k * (segments + 1) + segments - j;
                const int index = j ? cols + k * segments + j - 1 : k;
                cloth->bind[index].point = mat.map(tails->points[row * width + width / 2]);
            }
        rig.cloth = std::move(cloth);
        return;
    }
    auto it = std::ranges::find(s.meshes, "Wear.Coat", &Mesh::name);
    if (it == s.meshes.end())
        return;
    const bool closed = p["style"] == "academy";
    const auto g = coatPattern(rig.trainLength > 0, closed).first();
    const int stride = closed ? g.nx : g.nx + 1;
    if (it->points.size() != 2 * stride * (g.ny + 1))
        return;
    cloth->closed = closed;
    const auto mat = it->transform.matrix();
    const auto guide = bindSkin(rig, *it);
    for (int y = 0; y <= rows; ++y)
        for (int x = 0; x < cols; ++x) {
            int v = qRound(float(rows - y) * g.ny / rows);
            int u = qRound(float(x) * g.nx / (closed ? cols : cols - 1));
            int i = v * stride + u;
            cloth->bind[y * cols + x] = {mat.map(it->points.at(i)), guide.at(i)};
        }
    rig.cloth = std::move(cloth);
}

// The same four weights drive both faces of each shell, its lining and
// sewn-on trim. Quantise by splitting each row's share to sum to 255.
QList<Skin> clothWeights(const Rig &rig, const Mesh &m) {
    const bool gold = m.name == "Wear.RibbonTrim";
    if (gold || m.name == "Wear.Ribbons") {
        const int rowsPerStrip = gold ? 2 : segments + 1;
        if (!rig.cloth->ribbons || m.points.size() != 2 * strips * rowsPerStrip * width)
            return {};
        QList<Skin> weights;
        for (int k = 0; k < strips; ++k) {
            const int tip = rig.clothStart() + (k + 1) * segments - 1;
            for (int j = 0; j < rowsPerStrip; ++j) {
                // The gold chevron spans the last six percent of the strip.
                const int a = j == segments ? int(Hips) : tip - (gold ? 0 : j);
                const quint8 blend = gold && j ? 153 : 0;
                const Skin w{{quint8(a), quint8(blend ? tip - 1 : 0)}, {quint8(255 - blend), blend}};
                for (int x = 0; x < width; ++x)
                    weights << w;
            }
        }
        return weights + weights;
    }
    if (rig.cloth->ribbons)
        return {};
    const auto part = m.name == "Wear.Coat"          ? Panel::Coat
                      : m.name == "Wear.TrainLining" ? Panel::Lining
                      : m.name == "Wear.Hem"         ? Panel::Hem
                                                     : Panel::Piping;
    const bool closed = rig.cloth->closed;
    auto weight = [&](float u, float v) {
        float x = std::clamp(u, 0.f, 1.f) * (closed ? cols : cols - 1);
        float y = std::clamp(v, 0.f, 1.f) * rows;
        const int a = std::min(int(x), cols - 1), b = std::min(int(y), rows - 1);
        auto joint = [&](int i, int j) -> quint8 {
            return j == 0 ? int(Hips) : rig.clothStart() + (j - 1) * cols + i % cols;
        };
        const int low = qRound(255 * (y - b)), high = 255 - low;
        // Both top corners of a waist cell refer to Hips. Keep only one
        // nonzero influence for that joint, including in exported glTF.
        const int down = qRound(low * (x - a)), up = b ? qRound(high * (x - a)) : 0;
        return Skin{{joint(a, b), joint(a + 1, b), joint(a, b + 1), joint(a + 1, b + 1)},
                    {quint8(high - up), quint8(up), quint8(low - down), quint8(down)}};
    };
    QList<Skin> result;
    result.reserve(m.points.size());
    for (auto g : coatPattern(rig.trainLength > 0, closed)) {
        if (g.panel != part)
            continue;
        for (int j = 0; j <= g.ny; ++j)
            for (int i = 0; i < g.nx + !closed; ++i)
                result << weight(g.u + g.width * (float(i) / g.nx), g.v + g.height * (float(j) / g.ny));
    }
    const int half = result.size();
    if (2 * half != m.points.size())
        return {};
    for (int i = 0; i < half; ++i)
        result << result.at(i);
    return result;
}

namespace {
// Left and right calf clearance in hip space. The shared swing joint
// clears both legs. Return how far each side can fall from that peak.
using Lift = std::array<float, 2>;
QList<Lift> clearTrain(const Rig &r, const Motion &m, QList<Pose> &poses) {
    const float unit = (r[Chest].y() - r[Spine].y()) / 200;
    const int n = poses.size();
    QList<Lift> limits(n), envelope(n, Lift{}), relief(n, Lift{});
    for (int i = 0; i < n; ++i) {
        const auto &p = poses.at(i);
        const auto local = p.skin[Hips].inverted();
        for (int side : {0, 1}) {
            const int leg = side ? ThighR : ThighL;
            const auto knee = local.map(p.skin[leg + 1].map(r[leg + 1]));
            const auto foot = local.map(p.skin[leg + 2].map(r[leg + 2]));
            float angle = 0;
            for (int j = 0; j <= 6; ++j) {
                const auto d = r[CoatTip] - mix(knee, foot, j / 6.f);
                const float reach = std::hypot(d.y(), d.z());
                if (d.z() <= 0 || reach < 100 * unit)
                    continue;
                const float range =
                    std::clamp((r.trainLength + 130 * unit - reach) / (120 * unit), 0.f, 1.f);
                const float slack = 24 * unit + .083f * reach;
                angle = std::max(angle, range * std::atan2(d.z() - slack, d.y()));
            }
            limits[i][side] = std::min(68.f, angle * 180 / std::numbers::pi_v<float>);
        }
    }
    const bool fabric = r.cloth && m.physics && m.clothSwing;
    const int radius = fabric ? 12 : 4;
    // Ease out of a kick more slowly than we anticipate it. Smooth each
    // leg separately so consecutive kicks don't keep both panels aloft.
    for (int i = 0; i < n; ++i)
        for (int k = -radius; k <= radius; ++k) {
            const float decay = fabric ? (k < 0 ? .56f : .90f) : 2.f;
            const auto &near = limits.at(clipIndex(m, i + k, n));
            for (int side : {0, 1})
                envelope[i][side] = std::max(envelope[i][side], near[side] - decay * k * k);
        }
    for (int i = 0; i < n; ++i) {
        auto &p = poses[i];
        auto &q = p.rotations[CoatTip];
        const float authored = q.toEulerAngles().x();
        auto lift = envelope.at(i);
        if (fabric) {
            for (int side : {0, 1}) {
                float smooth = 0;
                for (int k = -2; k <= 2; ++k)
                    smooth += (3 - std::abs(k)) * envelope.at(clipIndex(m, i + k, n))[side] / 9;
                lift[side] = std::max(limits.at(i)[side], smooth);
            }
        }
        const float pitch = std::max(lift[0], lift[1]);
        if (authored >= pitch)
            continue;
        if (fabric)
            for (int side : {0, 1})
                relief[i][side] = pitch - std::max(authored, lift[side]);
        q = QQuaternion::fromEulerAngles(pitch - authored, 0, 0) * q;
        auto &mat = p.skin[CoatTip];
        mat = p.skin[Hips];
        mat.translate(r[CoatTip]);
        mat.rotate(q);
        mat.translate(-r[CoatTip]);
        p.updateDual();
    }
    return relief;
}

struct Capsule {
    V a, b;
    float radius;
};
struct ClothGuide {
    Grid original, target;
    std::array<Capsule, 6> legs;
    float travel;
};
ClothGuide guide(const Rig &r, const Pose &pose, float scale, Lift relief) {
    ClothGuide g;
    const auto pivot = pose.skin[Hips].map(r[CoatTip]);
    const auto axis = pose.skin[Hips].mapVector(V(1, 0, 0));
    for (int i = 0; i < nodes; ++i) {
        const auto &point = r.cloth->bind[i];
        const auto pos = i < cols ? pose.skin[Hips].map(point.point) : point.position(pose);
        g.original[i] = g.target[i] = pos;
        if (i < cols || (relief[0] == 0 && relief[1] == 0))
            continue;
        // Blend across the back seam. The leg-driven front panels keep
        // their original knee clearance, even during a long stride.
        const float x = (point.point.x() - r[CoatTip].x()) / scale;
        const float left = std::clamp(.5f + x / .25f, 0.f, 1.f);
        float weight = 0;
        for (int j = 0; j < 4; ++j)
            if (point.skin.joints[j] == CoatTip)
                weight += point.skin.weights[j] / 255.f;
        // A fifth of the lift travels through the cloth to the opposite side.
        const float drop = .80f * weight * std::lerp(relief[1], relief[0], left);
        g.target[i] = pivot + QQuaternion::fromAxisAndAngle(axis, -drop).rotatedVector(pos - pivot);
    }
    int index = 0;
    for (int leg : {ThighL, ThighR}) {
        const auto joint = [&](int j) { return pose.skin[j].map(r[j]); };
        const auto hip = joint(leg), knee = joint(leg + 1), ankle = joint(leg + 2);
        const auto toe = joint(leg == ThighL ? ForefootL : ForefootR);
        const auto heel = joint(leg == ThighL ? HeelL : HeelR);
        g.legs[index++] = {hip, knee, .132f * scale};
        g.legs[index++] = {knee, ankle, .079f * scale};
        g.legs[index++] = {heel, toe, .108f * scale};
    }
    g.travel = pose.travel;
    return g;
}

// Constrain against the tangent plane on the guide's side of each capsule.
// A fast shin crossing a point between two samples cannot trap it on the
// wrong side. Close cuts keep their original clearance at the waistband.
void contact(V &point, V target, const Capsule &leg) {
    const V axis = leg.b - leg.a;
    const float t = std::clamp(
        V::dotProduct(target - leg.a, axis) / std::max(1.e-10f, axis.lengthSquared()), 0.f, 1.f);
    const V normal = target - (leg.a + t * axis);
    const float d2 = normal.lengthSquared();
    if (d2 < 1.e-10f)
        return;
    const float maxInward = std::max(0.f, d2 - leg.radius * std::sqrt(d2));
    const float penetration = V::dotProduct(target - point, normal) - maxInward;
    if (penetration > 0)
        point += normal * (penetration / d2);
}

// Integrate the centreline of each strip in world space. The guide follows
// the advancing thigh, while a bounded cone keeps the two ends apart.
void simulateRibbons(const Rig &r, const Motion &m, QList<Pose> &poses) {
    const auto &cloth = *r.cloth;
    constexpr int steps = 4;
    constexpr float dt = 1.f / (motionFps * steps);
    const float scale = std::max(.1f, r[Hips].y() / .93f);
    const float gain = m.physics ? .01f * m.clothSwing : 0.f;
    const float drag = std::exp(-dt * (5 + 12 * cloth.drag + .08f * m.damping));
    const float stiffness = 65 + 145 * (1 - cloth.flex) + m.stiffness;
    const int n = poses.size(), start = openTake(m) ? -12 : -45;
    for (int k = 0; k < strips; ++k) {
        using Chain = std::array<V, segments + 1>;
        Chain bind, pos, last, previous;
        bind[0] = cloth.bind[k].point;
        for (int j = 1; j <= segments; ++j)
            bind[j] = r.clothPosition(k * segments + j - 1);
        for (int i = start; i < n; ++i) {
            const int frame = clipIndex(m, i, n);
            const auto &pose = poses.at(frame);
            const auto &hip = pose.skin[Hips];
            const auto inv = hip.inverted();
            const V knee = inv.map(pose.skin[KneeL].map(r[KneeL]));
            const V thigh = knee - r[ThighL];
            const float stride = std::atan2(thigh.z(), -thigh.y());
            const float angle = .5f * (stride + std::hypot(stride, .12f));
            const float phase = 2 * std::numbers::pi_v<float> * frame / n;
            const float wind = m.wind * .044f * scale / (.6f + cloth.weight);
            const V accel = V(wind * (std::sin(2 * phase + k * .26f) + .4f * std::sin(5 * phase)),
                              -9.81f * scale, wind * (.5f + .4f * std::cos(phase)));
            Chain target;
            // Pin the first seam behind the buckle. Bend from its lower edge
            // so lifting the knee cannot pull a corner through the metal.
            target[0] = hip.map(bind[0]);
            target[1] = hip.map(bind[1]);
            for (int j = 2; j <= segments; ++j) {
                const float t = float(j - 1) / (segments - 1);
                const auto turn = QQuaternion::fromAxisAndAngle(1, 0, 0, -angle * (24 + 17 * t));
                target[j] = target[1] + hip.mapVector(turn.rotatedVector(bind[j] - bind[1]));
            }
            if (i == start || (previous[0] - target[0]).length() > .3f * scale)
                previous = last = pos = target;
            for (int step = 1; step <= steps; ++step) {
                const float f = float(step) / steps;
                pos[1] = mix(previous[1], target[1], f);
                for (int j = 2; j <= segments; ++j) {
                    const V guide = mix(previous[j], target[j], f);
                    V next = pos[j] + drag * (pos[j] - last[j]) +
                             dt * dt * (accel + stiffness * (guide - pos[j]));
                    last[j] = pos[j];
                    const V axis = (guide - mix(previous[j - 1], target[j - 1], f)).normalized();
                    V delta = (next - pos[j - 1]).normalized() - axis;
                    const float limit = (.10f + .034f * j) * (.65f + .55f * cloth.flex);
                    if (delta.length() > limit)
                        delta = delta.normalized() * limit;
                    V dir = axis + delta;
                    const V front = hip.mapVector(V(0, 0, 1));
                    const float floor = V::dotProduct(axis, front) - .10f;
                    dir += front * std::max(0.f, floor - V::dotProduct(dir, front));
                    pos[j] = pos[j - 1] + dir.normalized() * (bind[j] - bind[j - 1]).length();
                }
            }
            previous = target;
            if (i < 0)
                continue;
            V parent = bind[0];
            for (int j = 1; j <= segments; ++j) {
                const int slot = k * segments + j - 1, joint = r.clothStart() + slot;
                const V solved = mix(inv.map(target[j]), inv.map(pos[j]), gain);
                const auto q = QQuaternion::rotationTo(bind[j] - bind[j - 1], solved - parent);
                auto &out = poses[i];
                out.clothOffsets[slot] = solved - bind[j];
                out.rotations[joint] = q;
                auto &mat = out.skin[joint];
                mat = hip;
                mat.translate(solved);
                mat.rotate(q);
                mat.translate(-bind[j]);
                parent = solved;
            }
        }
    }
    for (auto &pose : poses)
        pose.updateDual();
}

struct FabricSolver {
    static constexpr int steps = 4;
    static constexpr float dt = 1.f / (steps * motionFps);
    Grid pos, previous, target;
    std::array<float, nodes> freedom{};
    QList<Link> links;
    float scale, flex, mass, retain, gain;
    FabricSolver(const Rig &r, const Motion &m, const Grid &initial) : pos(initial), previous(initial) {
        const auto &cloth = *r.cloth;
        scale = std::max(.1f, r[Hips].y() / .93f);
        flex = std::clamp(cloth.flex + .005f * (50 - m.stiffness), 0.f, 1.f);
        mass = .55f + .90f * cloth.weight;
        retain = std::exp(-dt * (3.f + 9.f * cloth.drag + .085f * m.damping));
        gain = m.physics ? .01f * m.clothSwing : 0.f;
        // Vertical warp, horizontal weft, bias and longer bending links.
        // Only a closed cut joins the last column to the first.
        auto connect = [&](int a, int b, float stiffness) {
            links << Link{a, b, (cloth.bind[a].point - cloth.bind[b].point).length(), stiffness};
        };
        for (int y = 1; y <= rows; ++y)
            for (int x = 0; x < cols; ++x) {
                const int i = y * cols + x, next = y * cols + (x + 1) % cols;
                // Short panels over the thighs have much less slack than the train.
                const float drop = (cloth.bind[x].point.y() - cloth.bind[i].point.y()) / scale;
                freedom[i] = std::clamp(drop / .70f, .05f, 1.f);
                freedom[i] *= freedom[i];
                connect(i - cols, i, .78f);
                if (y >= 2)
                    connect(i - 2 * cols, i, .23f - .18f * flex);
                if (x + 1 < cols || cloth.closed) {
                    connect(i, next, .42f);
                    connect(i - cols, next, .25f - .16f * flex);
                    connect(next - cols, i, .25f - .16f * flex);
                }
                if (x + 2 < cols || cloth.closed)
                    connect(i, y * cols + (x + 2) % cols, .10f - .08f * flex);
            }
    }

    void advance(const ClothGuide &a, const ClothGuide &b, float phase, float wind) {
        std::array<Capsule, 6> legs;
        // Integrate in the moving preview frame. A constant root speed
        // contributes air resistance, a change of speed also adds inertia.
        const float speed = a.travel * motionFps;
        const float acceleration = (b.travel - a.travel) * (motionFps * motionFps);
        for (int sub = 1; sub <= steps; ++sub) {
            const float t = float(sub) / steps;
            for (int j = 0; j < int(legs.size()); ++j)
                legs[j] = {mix(a.legs[j].a, b.legs[j].a, t), mix(a.legs[j].b, b.legs[j].b, t),
                           a.legs[j].radius};
            for (int i = 0; i < nodes; ++i) {
                target[i] = mix(a.target[i], b.target[i], t);
                if (i < cols) {
                    pos[i] = target[i];
                    continue;
                }
                const float depth = float(i / cols) / rows;
                const float wave = phase - .75f * depth;
                const float gust = std::sin(wave) + .34f * std::sin(3 * wave + .42f * (i % cols));
                const V air(.22f * wind * gust, 0,
                            -.09f * wind * (1 + .45f * std::cos(2 * wave)) - 2.f * speed);
                const V force = scale * air / mass + V(0, -9.81f, -acceleration);
                const float spring = (235.f - 158.f * flex) / mass * (2.8f - 1.8f * depth);
                const V delta =
                    retain * (pos[i] - previous[i]) + dt * dt * (force + spring * (target[i] - pos[i]));
                previous[i] = pos[i];
                pos[i] += delta;
            }
            // Project distances in metres. Allow the guide to open the cut for
            // a wide stride, while resisting stretching below the knees.
            for (int pass = 0; pass < 4; ++pass) {
                for (const auto &link : std::as_const(links)) {
                    auto &u = pos[link.a], &v = pos[link.b];
                    const V edge = v - u;
                    const float length = edge.length();
                    if (length < 1.e-6f)
                        continue;
                    const float guideLength = (target[link.b] - target[link.a]).length();
                    const float rest = std::lerp(link.length, guideLength, .68f);
                    const V correction = edge * (link.stiffness * (length - rest) / length);
                    if (link.a < cols)
                        v -= correction;
                    else {
                        u += .5f * correction;
                        v -= .5f * correction;
                    }
                }
                for (int i = cols; i < nodes; ++i) {
                    V d = pos[i] - target[i];
                    const float limit = scale * (.055f + .15f * flex) * freedom[i];
                    if (d.lengthSquared() > limit * limit)
                        pos[i] = target[i] + d.normalized() * limit;
                    for (const auto &leg : legs)
                        contact(pos[i], target[i], leg);
                    pos[i].setY(std::max(pos[i].y(), .014f * scale));
                }
            }
        }
    }

    // Bake the simulated points as hip-local transforms. The normal of
    // each patch follows the bend, including during fractional playback.
    void bake(const Rig &r, const ClothGuide &g, Pose &p) const {
        const auto &hips = p.skin[Hips];
        const auto local = hips.inverted();
        const auto inv = QQuaternion::fromRotationMatrix(hips.normalMatrix()).conjugated();
        for (int i = cols; i < nodes; ++i) {
            const int slot = i - cols, j = r.clothStart() + slot;
            const auto &node = r.cloth->bind[i];
            const V solved = mix(g.target[i], pos[i], gain);
            const int end = i + cols < nodes ? i + cols : i;
            const V dir = g.original[end] - g.original[i - cols];
            const V bend = mix(g.target[end] - g.target[i - cols], pos[end] - pos[i - cols], gain);
            const auto base =
                QQuaternion::fromRotationMatrix(p.transform(node.skin).toGenericMatrix<3, 3>());
            const auto q = (inv * QQuaternion::rotationTo(dir, bend) * base).normalized();
            p.rotations[j] = q;
            p.clothOffsets[slot] = local.map(solved) - node.point;
            auto &mat = p.skin[j];
            mat = hips;
            mat.translate(node.point + p.clothOffsets[slot]);
            mat.rotate(q);
            mat.translate(-node.point);
        }
        p.updateDual();
    }
};
} // namespace

void simulateCloth(const Rig &r, const Motion &m, QList<Pose> &poses) {
    if (poses.empty())
        return;
    const auto relief = r.trainLength > 0 ? clearTrain(r, m, poses) : QList<Lift>{};
    if (!r.cloth)
        return;
    if (r.cloth->ribbons)
        return simulateRibbons(r, m, poses);
    const int n = poses.size();
    const float scale = std::max(.1f, r[Hips].y() / .93f);
    const bool simulate = m.physics && m.clothSwing;
    // Run a bounded pre-roll across the loop seam. A captured take starts
    // at the first pose and never anticipates the end of the recording.
    const int start = simulate ? (openTake(m) ? -12 : -48) : 0;
    auto at = [&](int i) {
        const int f = clipIndex(m, i, n);
        return guide(r, poses.at(f), scale, relief.isEmpty() ? Lift{} : relief.at(f));
    };
    ClothGuide a = at(start - 1);
    FabricSolver solver(r, m, a.target);
    for (int i = start; i < n; ++i) {
        const ClothGuide b = at(i);
        if (simulate)
            solver.advance(a, b, 2 * std::numbers::pi_v<float> * clipIndex(m, i, n) / n, m.wind);
        if (i >= 0)
            solver.bake(r, b, poses[i]);
        a = b;
    }
}
} // namespace deylam
