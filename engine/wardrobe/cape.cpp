#include "wardrobe/cape.h"
#include "anatomy/anatomy.h"
#include "wardrobe/atelier.h"
#include "animation/cliptime.h"
#include <numbers>

namespace deylam {
namespace {
constexpr float pi = std::numbers::pi_v<float>;
// The cape at rest, in thousandths of a 1.8 m body: from the middle of the back to its edge,
// and from the shoulders to the calves. It clears the back, the seat and the heels.
constexpr int stations = 4, levels = 9;
constexpr float across[stations] = {0, .36f, .72f, 1};
constexpr float fall[levels] = {0, .05f, .10f, .16f, .27f, .43f, .60f, .80f, 1};
constexpr float shape[levels][stations][3] = {
    {{0, 1506, -106}, {50, 1510, -102}, {100, 1514, -84}, {134, 1512, -70}},
    {{0, 1447, -111}, {54, 1450, -110}, {107, 1454, -93}, {148, 1453, -80}},
    {{0, 1388, -113}, {57, 1391, -112}, {113, 1395, -97}, {158, 1394, -84}},
    {{0, 1317, -118}, {62, 1320, -117}, {122, 1323, -104}, {168, 1323, -90}},
    {{0, 1187, -131}, {70, 1189, -129}, {137, 1192, -117}, {184, 1192, -102}},
    {{0, 998, -152}, {82, 1000, -149}, {158, 1002, -137}, {206, 1002, -120}},
    {{0, 798, -173}, {94, 799, -169}, {180, 800, -156}, {230, 800, -137}},
    {{0, 562, -195}, {107, 562, -190}, {204, 563, -176}, {256, 563, -155}},
    {{0, 326, -214}, {120, 326, -208}, {226, 326, -194}, {280, 326, -170}}};
// The point of the hood reaches further down than its sides.
constexpr float yokes[stations] = {.170f, .128f, .070f, .030f};

template <int n> int interval(const float (&knots)[n], float x) {
    int i = 0;
    while (i + 2 < n && x > knots[i + 1])
        ++i;
    return i;
}
template <int n> V curve(const float (&knots)[n], float x, auto get) {
    const int i = interval(knots, x);
    const float h = knots[i + 1] - knots[i], t = (x - knots[i]) / h, t2 = t * t, t3 = t2 * t;
    const V a = get(i), b = get(i + 1);
    auto slope = [&](int k) {
        if (k == 0 || k == n - 1)
            return (b - a) / h;
        return (get(k + 1) - get(k - 1)) / (knots[k + 1] - knots[k - 1]);
    };
    return (2 * t3 - 3 * t2 + 1) * a + (t3 - 2 * t2 + t) * h * slope(i) + (3 * t2 - 2 * t3) * b +
           (t3 - t2) * h * slope(i + 1);
}
float smooth(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.f, 1.f);
    return t * t * (3 - 2 * t);
}
} // namespace

bool caped(const QJsonObject &outfit) { return outfit["cape"].toBool(); }
CapeCut::CapeCut(const Anatomy &a)
    : place(bodyMap(a)), unit(a.params["height"].toDouble() / 180000.),
      total(10.f * a.outfit["capeLength"].toInt()), flare(.01f * a.outfit["capeFlare"].toInt()),
      folds(.01f * a.outfit["folds"].toInt()), ease(a.outfit["ease"].toInt()) {
    const auto name = a.outfit["capeEnd"].toString();
    end = name == "split" ? End::Split : name == "vee" ? End::Vee : End::Straight;
}
float CapeCut::length(float u) const {
    const float side = std::abs(2 * u - 1);
    switch (end) {
    case End::Vee:
        return total * std::lerp(1.f, .74f, side);
    case End::Split:
        return total * (side < .52f ? std::lerp(.66f, 1.f, std::pow(side / .52f, .8f))
                                    : std::lerp(1.f, .84f, (side - .52f) / .48f));
    default:
        // The corners are cut a little round.
        return total * (1 - .05f * side * side);
    }
}
float CapeCut::yoke(float u) const {
    const float side = std::abs(2 * u - 1);
    const int i = interval(across, side);
    const float t = (side - across[i]) / (across[i + 1] - across[i]);
    // The table is for the full length, and the hood does not move when the cape gets shorter.
    return std::lerp(yokes[i], yokes[i + 1], t) * 1180 / length(u);
}
V CapeCut::rest(float u, float down) const {
    const float side = std::abs(2 * u - 1), drop = down * length(u);
    const float level = std::min(drop / 1180, 1.08f);
    V p = curve(across, side, [&](int j) {
        return curve(fall, level, [&](int i) { return V(shape[i][j][0], shape[i][j][1], shape[i][j][2]); });
    });
    const float free = smooth(.10f, 1, level);
    p.setX(p.x() * (1 + (flare - .5f) * .55f * free));
    p.setZ(p.z() - (flare - .5f) * 90 * free - std::max(0.f, ease - 15));
    // Pleats that open towards the hem. The edges stay calm.
    const float wave = std::cos(2 * pi * 2.5f * (2 * u - 1)) + .35f * std::cos(2 * pi * 4 * (2 * u - 1) + .8f);
    p.setZ(p.z() - (4 + 46 * folds) * smooth(.12f, .95f, level) * wave * (1 - .5f * side * side));
    if (u < .5f)
        p.setX(-p.x());
    return place(p);
}
V CapeCut::at(float u, float down, float lift) const {
    const V p = rest(u, down);
    if (lift == 0)
        return p;
    constexpr float d = .008f;
    const V du = rest(std::min(1.f, u + d), down) - rest(std::max(0.f, u - d), down);
    const V dv = rest(u, std::min(1.f, down + d)) - rest(u, std::max(0.f, down - d));
    // u runs from right to left, so this normal points away from the back.
    return p + lift * unit * V::crossProduct(du, dv).normalized();
}
QPair<float, float> CapePatch::at(const CapeCut &cut, float x, float v) const {
    const float across = u + width * x;
    if (hem)
        return {across, 1 - std::lerp(from, to, v) / cut.length(across)};
    return {across, std::lerp(to, from, v)};
}
QList<CapePatch> capePattern() {
    using enum CapePatch::Part;
    QList<CapePatch> parts{{Cloth, capeSpans, capeSteps, 0, 1, 0, 1, 0},
                           {Lining, capeSpans, capeSteps, 0, 1, 0, 1, -5},
                           {Hem, capeSpans, 3, 0, 1, 0, 46, 3, true},
                           {Trim, capeSpans, 1, 0, 1, 46, 53, 4, true},
                           {Trim, capeSpans, 1, 0, 1, 60, 63, 4, true}};
    for (bool left : {false, true}) {
        auto edge = [&](CapePatch::Part part, int nx, float from, float width, float lift, float to) {
            parts << CapePatch{part, nx, capeSteps, left ? 1 - from - width : from, width, 0, to, lift};
        };
        edge(Hem, 2, 0, .040f, 3, 1);
        edge(Trim, 1, .040f, .012f, 4, .962f);
    }
    return parts;
}
std::optional<CapePatch::Part> capePart(const QString &mesh) {
    using enum CapePatch::Part;
    if (mesh == "Wear.Cape")
        return Cloth;
    if (mesh == "Wear.CapeLining")
        return Lining;
    if (mesh == "Wear.CapeHem")
        return Hem;
    if (mesh == "Wear.CapeTrim")
        return Trim;
    return {};
}

QList<BodyCapsule> bodyCapsules(const Scene &s, const Rig &r) {
    const float unit = (r[Chest].y() - r[Spine].y()) / 200;
    QList<V> points;
    for (const auto &m : s.meshes)
        if (m.name == "Wear.Doublet" || m.name == "Wear.Trousers" || m.name == "Wear.Sash") {
            const auto mat = m.transform.matrix();
            for (const V &p : m.points)
                points << mat.map(p);
        }
    QList<BodyCapsule> parts;
    // The trunk is a stack of bars across the back, each as deep and as wide as the clothes.
    const std::pair<int, float> bars[] = {{Chest, 150}, {Chest, 60}, {Chest, -30}, {Spine, 95},
                                          {Spine, 0},   {Hips, 60},  {Hips, -20}};
    for (const auto &[joint, height] : bars) {
        const float y = r[joint].y() + height * unit;
        float back = 0, front = 0, wide = 0;
        for (const V &p : points)
            if (std::abs(p.y() - y) < 22 * unit && std::abs(p.x()) < 150 * unit) {
                back = std::min(back, p.z());
                front = std::max(front, p.z());
                wide = std::max(wide, std::abs(p.x()));
            }
        if (front - back < 40 * unit)
            continue;
        const float radius = std::min(.5f * (front - back), 105 * unit);
        const V middle(0, y, back + radius), half(std::max(0.f, wide - radius), 0, 0);
        parts << BodyCapsule{joint, joint, middle - half, middle + half, radius, radius};
    }
    for (int side = 0; side < 2; ++side) {
        const int leg = side ? ThighR : ThighL, arm = side ? ArmR : ArmL;
        const int toe = side ? ForefootR : ForefootL, heel = side ? HeelR : HeelL;
        parts << BodyCapsule{leg, leg + 1, r[leg], r[leg + 1], 98 * unit, 66 * unit}
              << BodyCapsule{leg + 1, leg + 2, r[leg + 1], r[leg + 2], 78 * unit, 66 * unit}
              << BodyCapsule{heel, toe, r[heel], r[toe], 62 * unit, 54 * unit}
              << BodyCapsule{arm, arm + 1, r[arm], r[arm + 1], 58 * unit, 50 * unit}
              << BodyCapsule{arm + 1, arm + 2, r[arm + 1], r[arm + 2], 52 * unit, 44 * unit};
    }
    return parts;
}

namespace {
constexpr int nodes = capeColumns * (capeRows + 1);
using Sheet = std::array<V, nodes>;
struct Solid {
    V a, b;
    float start, end;
};
struct Frame {
    Sheet target;
    QList<Solid> body;
    V back; // Away from the back of the wearer, level with the ground.
    float travel = 0;
};
Frame frameOf(const Rig &r, const CapeNodes &cape, const Pose &pose) {
    Frame f;
    const auto &chest = pose.skin[Chest];
    V facing = chest.mapVector(V(0, 0, 1));
    facing.setY(0);
    f.back = -facing.normalized();
    // The cloth hangs straight down whatever the chest does, and only turns with it.
    const auto turn = QQuaternion::rotationTo(V(0, 0, 1), -f.back);
    for (int i = 0; i < nodes; ++i) {
        const int top = i % capeColumns;
        f.target[i] = chest.map(cape.rest[top]) + turn.rotatedVector(cape.rest[i] - cape.rest[top]);
    }
    for (const auto &c : cape.body)
        f.body << Solid{pose.skin[c.from].map(c.a), pose.skin[c.to].map(c.b), c.start, c.end};
    f.travel = pose.travel;
    Q_UNUSED(r)
    return f;
}
struct Link {
    int a, b;
    float length, stiffness;
};
struct Solver {
    static constexpr int steps = 5, passes = 6;
    static constexpr float dt = 1.f / (steps * motionFps);
    const CapeNodes &cape;
    Sheet pos, last;
    QList<Link> links;
    float scale, mass, retain, spring;
    Solver(const Rig &r, const Motion &m, const CapeNodes &nodesAtRest, const Sheet &start)
        : cape(nodesAtRest), pos(start), last(start) {
        scale = std::max(.1f, r[Hips].y() / .93f);
        const float flex = std::clamp(cape.flex + .005f * (50 - m.stiffness), 0.f, 1.f);
        mass = .55f + .90f * cape.weight;
        retain = std::exp(-dt * (1.1f + 2.6f * cape.drag + .022f * m.damping));
        // A lower swing in the clip holds the cloth closer to its shape at rest.
        spring = 5 + 14 * (1 - flex) + .9f * (100 - std::min(100, m.clothSwing));
        auto connect = [&](int a, int b, float stiffness) {
            links << Link{a, b, (cape.rest[a] - cape.rest[b]).length(), stiffness};
        };
        for (int y = 1; y <= capeRows; ++y)
            for (int x = 0; x < capeColumns; ++x) {
                const int i = y * capeColumns + x, up = i - capeColumns;
                connect(up, i, 1);
                if (x + 1 < capeColumns) {
                    connect(i, i + 1, .7f);
                    connect(up, i + 1, .30f - .15f * flex);
                    connect(up + 1, i, .30f - .15f * flex);
                }
                if (x + 2 < capeColumns)
                    connect(i, i + 2, .30f - .22f * flex);
                if (y > 1)
                    connect(up - capeColumns, i, .12f - .09f * flex);
            }
    }
    // The capsules push the cloth outwards, and never through to the front of the wearer.
    void contact(const QList<Solid> &body, V back) {
        constexpr int parts = 3;
        const float cloth = .012f * scale;
        for (int y = 0; y < capeRows; ++y)
            for (int x = 0; x + 1 < capeColumns; ++x) {
                const int a = y * capeColumns + x;
                const std::array cell{a, a + 1, a + capeColumns, a + capeColumns + 1};
                for (int k = 0; k < parts * parts + 2 * parts + 1; ++k) {
                    // The far sides belong to the next cell, except at the edge and at the hem.
                    const int i = k % (parts + 1), j = k / (parts + 1);
                    if (j > parts || (i == parts && x + 2 < capeColumns) ||
                        (j == parts && y + 1 < capeRows))
                        continue;
                    const float u = float(i) / parts, v = float(j) / parts;
                    const std::array share{(1 - u) * (1 - v), u * (1 - v), (1 - u) * v, u * v};
                    V p;
                    float give = 0;
                    for (int n = 0; n < 4; ++n) {
                        p += share[n] * pos[cell[n]];
                        if (cell[n] >= capeColumns)
                            give += share[n] * share[n];
                    }
                    if (give < .05f)
                        continue;
                    V move;
                    for (const auto &c : body) {
                        const V axis = c.b - c.a, from = p + move - c.a;
                        const float t = std::clamp(
                            V::dotProduct(from, axis) / std::max(1.e-9f, axis.lengthSquared()), 0.f, 1.f);
                        const V away = from - t * axis;
                        const float radius = std::lerp(c.start, c.end, t) + cloth;
                        const float distance = away.length();
                        if (distance >= radius)
                            continue;
                        V n = distance > 1.e-6f ? away / distance : back;
                        if (const float behind = V::dotProduct(n, back); behind < .35f)
                            n = (n + (.35f - behind) * back).normalized();
                        move += n * radius - away;
                    }
                    const float size = move.length();
                    if (size < 1.e-6f)
                        continue;
                    move *= std::min(1.f, .04f * scale / size) / give;
                    for (int n = 0; n < 4; ++n)
                        if (cell[n] >= capeColumns)
                            pos[cell[n]] += share[n] * move;
                }
            }
    }
    void advance(const Frame &a, const Frame &b, float phase, float wind) {
        QList<Solid> body = a.body;
        // The preview follows the character, so its speed reaches the cloth as air.
        const float speed = a.travel * motionFps;
        const float acceleration = (b.travel - a.travel) * motionFps * motionFps;
        for (int step = 1; step <= steps; ++step) {
            const float t = float(step) / steps;
            auto mix = [t](V u, V v) { return u + (v - u) * t; };
            for (int k = 0; k < body.size(); ++k) {
                body[k].a = mix(a.body.at(k).a, b.body.at(k).a);
                body[k].b = mix(a.body.at(k).b, b.body.at(k).b);
            }
            const V back = mix(a.back, b.back).normalized();
            for (int i = 0; i < nodes; ++i) {
                const V target = mix(a.target[i], b.target[i]);
                if (i < capeColumns) {
                    pos[i] = last[i] = target;
                    continue;
                }
                const float depth = float(i / capeColumns) / capeRows, side = i % capeColumns;
                const float wave = phase - 1.1f * depth;
                const float gust = std::sin(wave + .22f * side) + .4f * std::sin(3 * wave - .5f * side);
                // The air lifts the hem more than the cloth by the shoulders, and flutters it.
                const float stream = speed * (1.15f + .16f * std::sin(5 * wave + .7f * side));
                const V air(.020f * wind * gust, .004f * wind * gust,
                            -.016f * wind * (1 + .7f * std::sin(2 * wave + .3f * side)) - stream);
                const V force = scale * air / mass + V(0, -9.81f * scale, -acceleration);
                const V hold = spring * (1.6f - depth) / mass * (target - pos[i]);
                const V next = pos[i] + retain * (pos[i] - last[i]) + dt * dt * (force + hold);
                last[i] = pos[i];
                pos[i] = next;
            }
            for (int pass = 0; pass < passes; ++pass) {
                for (const auto &link : std::as_const(links)) {
                    const V edge = pos[link.b] - pos[link.a];
                    const float length = edge.length();
                    if (length < 1.e-6f)
                        continue;
                    const V fix = edge * (link.stiffness * (length - link.length) / length);
                    if (link.a < capeColumns)
                        pos[link.b] -= fix;
                    else {
                        pos[link.a] += .5f * fix;
                        pos[link.b] -= .5f * fix;
                    }
                }
                if (pass % 2)
                    contact(body, back);
                for (int i = capeColumns; i < nodes; ++i)
                    pos[i].setY(std::max(pos[i].y(), .018f * scale));
            }
            // A tip that slips off a leg must not crack like a whip.
            for (int i = capeColumns; i < nodes; ++i) {
                const V jump = pos[i] - last[i];
                const float limit = 6.5f * scale * dt;
                if (jump.lengthSquared() > limit * limit)
                    pos[i] = last[i] + jump.normalized() * limit;
            }
        }
    }
};
// Store the nodes in the space of the hips, as the rest of the simulated cloth.
void store(const Rig &r, const CapeNodes &cape, const Sheet &sheet, Pose &p) {
    const auto &hips = p.skin[Hips];
    const auto local = hips.inverted();
    std::array<V, nodes> at;
    for (int i = 0; i < nodes; ++i)
        at[i] = local.map(sheet[i]);
    auto frame = [](const auto &grid, int i) {
        const int x = i % capeColumns, y = i / capeColumns;
        const V across = grid[x + 1 < capeColumns ? i + 1 : i] - grid[x ? i - 1 : i];
        const V along = grid[y < capeRows ? i + capeColumns : i] - grid[i - capeColumns];
        return QQuaternion::fromDirection(V::crossProduct(across, along).normalized(), -along);
    };
    for (int i = capeColumns; i < nodes; ++i) {
        const int slot = i - capeColumns, j = r.clothStart() + slot;
        const auto turn = (frame(at, i) * frame(cape.rest, i).conjugated()).normalized();
        p.rotations[j] = turn;
        p.clothOffsets[slot] = at[i] - cape.rest[i];
        auto &mat = p.skin[j];
        mat = hips;
        mat.translate(at[i]);
        mat.rotate(turn);
        mat.translate(-cape.rest[i]);
    }
}
} // namespace

void simulateCape(const Rig &r, const Motion &m, const CapeNodes &cape, QList<Pose> &poses) {
    const int n = poses.size();
    if (!n)
        return;
    const bool simulate = m.physics && m.clothSwing;
    // Long cloth takes about two seconds to settle into the loop.
    const int start = simulate ? (openTake(m) ? -20 : -75) : 0;
    auto at = [&](int i) { return frameOf(r, cape, poses.at(clipIndex(m, i, n))); };
    const int close = simulate && !openTake(m) ? std::min(14, n / 2) : 0;
    QList<Sheet> lead(close);
    Frame a = at(start - 1);
    Solver solver(r, m, cape, a.target);
    for (int i = start; i < n; ++i) {
        const Frame b = at(i);
        if (simulate)
            solver.advance(a, b, 2 * pi * clipIndex(m, i, n) / n, m.wind);
        if (i < 0 && i >= -close)
            lead[i + close] = solver.pos;
        if (i >= 0) {
            Sheet sheet = simulate ? solver.pos : b.target;
            // The cloth never repeats itself exactly. Lead the end of the loop into the frames
            // that came before its start, and take the mix out of the body again.
            if (const int k = i - (n - close); k >= 0) {
                const float t = smooth(-1, close - 1, k);
                Solver mixed = solver;
                for (int j = 0; j < nodes; ++j)
                    mixed.pos[j] = sheet[j] + (lead.at(k)[j] - sheet[j]) * t;
                if (k + 1 < close)
                    mixed.contact(b.body, b.back);
                sheet = mixed.pos;
            }
            store(r, cape, sheet, poses[i]);
            poses[i].updateDual();
        }
        a = b;
    }
}
} // namespace deylam
