#include "wardrobe/hood.h"
#include "anatomy/anatomy.h"
#include <optional>

namespace deylam {
namespace {
// Measured on the front, side and three-quarter drawings of the head, in thousandths of
// a 1.8 m body. Each arch runs from the ridge down to the throat.
constexpr int stations = 5, arches = 8;
constexpr float across[stations] = {0, .27f, .5f, .74f, 1};
constexpr float along[arches] = {0, .13f, .36f, .5f, .63f, .76f, .88f, 1};
constexpr float cut[arches][stations][3] = {
    {{0, 1768, 168}, {88, 1720, 104}, {127, 1678, 36}, {148, 1610, -70}, {96, 1534, -14}},
    {{0, 1796, 124}, {88, 1752, 66}, {129, 1694, 2}, {150, 1611, -82}, {98, 1532, -24}},
    {{0, 1874, 0}, {72, 1802, -12}, {117, 1716, -36}, {149, 1612, -98}, {99, 1530, -34}},
    {{0, 1846, -72}, {70, 1776, -72}, {112, 1694, -78}, {143, 1606, -114}, {99, 1529, -46}},
    {{0, 1786, -132}, {62, 1734, -122}, {98, 1674, -112}, {132, 1600, -128}, {98, 1528, -58}},
    {{0, 1690, -130}, {50, 1668, -128}, {86, 1636, -128}, {112, 1592, -138}, {96, 1527, -70}},
    {{0, 1600, -158}, {42, 1598, -156}, {72, 1590, -151}, {94, 1574, -138}, {92, 1526, -82}},
    {{0, 1526, -106}, {28, 1526, -104}, {54, 1525, -99}, {76, 1524, -90}, {88, 1525, -84}}};
// Worn down: the edge, the outside, the point that hangs over the back and the side against it.
// Stations go from the middle of the back over the shoulder to the end beside the collar.
constexpr int folds = 6;
constexpr float around[stations] = {0, .3f, .55f, .78f, 1};
constexpr float fall[folds] = {0, .18f, .42f, .62f, .82f, 1};
constexpr float rested[folds][stations][3] = {
    {{0, 1546, -176}, {78, 1556, -160}, {128, 1568, -104}, {127, 1578, -28}, {106, 1549, 38}},
    {{0, 1488, -205}, {92, 1500, -186}, {148, 1530, -118}, {147, 1561, -34}, {109, 1547, 39}},
    {{0, 1400, -200}, {86, 1424, -176}, {144, 1480, -116}, {150, 1538, -36}, {109, 1544, 40}},
    {{0, 1318, -132}, {66, 1370, -126}, {122, 1452, -96}, {137, 1536, -32}, {107, 1542, 40}},
    {{0, 1420, -114}, {66, 1440, -112}, {100, 1490, -98}, {117, 1546, -30}, {104, 1543, 39}},
    {{0, 1540, -100}, {56, 1542, -94}, {85, 1546, -76}, {99, 1553, -26}, {103, 1546, 38}}};
V node(const float (&p)[3]) { return {p[0], p[1], p[2]}; }
int interval(const float *knots, int count, float x) {
    int i = 0;
    while (i + 2 < count && x > knots[i + 1])
        ++i;
    return i;
}
// Straight spans keep the folds of the drawing. A little of the curve takes the edge off.
template <class Get> V span(const float *knots, int count, float x, float round, Get get) {
    const int i = interval(knots, count, x);
    const float h = knots[i + 1] - knots[i], t = std::clamp((x - knots[i]) / h, 0.f, 1.f);
    const V a = get(i), b = get(i + 1);
    auto slope = [&](int k) {
        if (k == 0 || k == count - 1)
            return (b - a) / h;
        return (get(k + 1) - get(k - 1)) / (knots[k + 1] - knots[k - 1]);
    };
    if (x < knots[0])
        return a + (x - knots[0]) * (b - a) / h;
    const float t2 = t * t, t3 = t2 * t;
    const V curve = (2 * t3 - 3 * t2 + 1) * a + (t3 - 2 * t2 + t) * h * slope(i) +
                    (3 * t2 - 2 * t3) * b + (t3 - t2) * h * slope(i + 1);
    return (1 - round) * (a + t * (b - a)) + round * curve;
}
} // namespace

Hood::Hood(const Anatomy &a, bool down)
    : place(bodyMap(a)), unit(a.params["height"].toDouble() / 180000.), down(down),
      caped(a.outfit["cape"].toBool()) {}
V Hood::rest(float u, float v) const {
    const float side = std::abs(2 * u - 1);
    V p = down ? span(around, stations, side, .8f,
                      [&](int j) {
                          return span(fall, folds, v, .7f, [&](int i) { return node(rested[i][j]); });
                      })
               : span(across, stations, side, .55f, [&](int j) {
                     return span(along, arches, v, .4f, [&](int i) { return node(cut[i][j]); });
                 });
    // The side that lies against the back leaves room for a cape under it.
    if (down && caped)
        p.setZ(p.z() - 15 * std::clamp((v - .42f) / .2f, 0.f, 1.f) * std::clamp((1 - side) / .3f, 0.f, 1.f));
    if (u < .5f)
        p.setX(-p.x());
    return place(p);
}
V Hood::at(float u, float v, float lift) const {
    const V p = rest(u, v);
    if (lift == 0)
        return p;
    constexpr float d = .012f;
    // The ridge is a seam. Take both sides into account so that a lift stays on it.
    const V du = rest(std::min(1.f, u + d), v) - rest(std::max(0.f, u - d), v);
    const V dv = rest(u, std::min(1.f, v + d)) - rest(u, std::max(0.f, v - d));
    return p + lift * unit * V::crossProduct(du, dv).normalized();
}
float Hood::band(float u) {
    const float side = std::abs(2 * u - 1);
    if (side < .5f)
        return std::lerp(.105f, .085f, 2 * side);
    return std::lerp(.085f, 0.f, std::clamp((side - .5f) / .24f, 0.f, 1.f));
}

namespace {
// Heights of the hood over the head, on a grid of thousandths around the crown.
struct Roof {
    static constexpr int nx = 32, nz = 84;
    static constexpr float cell = 5, back = -190;
    J params;
    QString profile;
    V origin, base;
    float scale = 0;
    std::array<float, nx * nz> height{};
    explicit Roof(const Anatomy &a) : params(a.params), profile(a.profile), origin(a.origin) {
        base = bodyLandmark(a, {0, 1700, 0});
        scale = (bodyLandmark(a, {0, 1800, 0}).y() - bodyLandmark(a, {0, 1600, 0}).y()) / 200;
        const Hood hood(a);
        // Go on past the opening, so that the fringe leaves under the band and not through it.
        constexpr int nu = 110, nv = 170;
        for (int j = -30; j <= nv; ++j)
            for (int i = 0; i <= nu; ++i) {
                const V p = local(hood.at(.5f + .5f * i / nu, float(j) / nv));
                const int x = qRound(p.x() / cell), z = qRound((p.z() - back) / cell);
                if (x >= 0 && x < nx && z >= 0 && z < nz)
                    height[z * nx + x] = std::max(height[z * nx + x], p.y());
            }
        // Cells next to the edge take the height of their neighbour towards the ridge.
        for (int z = 0; z < nz; ++z)
            for (int x = 1; x < nx; ++x)
                if (height[z * nx + x] == 0)
                    height[z * nx + x] = height[z * nx + x - 1] > 0 ? height[z * nx + x - 1] - cell : 0;
    }
    bool fits(const Anatomy &a) const {
        return params == a.params && profile == a.profile && origin == a.origin;
    }
    V local(V p) const { return (p - base) / scale + V(0, 1700, 0); }
    V world(V p) const { return base + (p - V(0, 1700, 0)) * scale; }
    float at(float x, float z) const {
        const float fx = std::clamp(std::abs(x) / cell, 0.f, nx - 1.01f);
        const float fz = std::clamp((z - back) / cell, 0.f, nz - 1.01f);
        const int i = int(fx), j = int(fz);
        auto h = [&](int a, int b) { return height[b * nx + a]; };
        const float low = std::min({h(i, j), h(i + 1, j), h(i, j + 1), h(i + 1, j + 1)});
        if (low == 0)
            return 0;
        return std::lerp(std::lerp(h(i, j), h(i + 1, j), fx - i),
                         std::lerp(h(i, j + 1), h(i + 1, j + 1), fx - i), fz - j);
    }
};
float table(std::initializer_list<std::pair<float, float>> knots, float x) {
    auto b = knots.begin(), a = b++;
    while (b + 1 != knots.end() && x > b->first)
        a = b++;
    return std::lerp(a->second, b->second, std::clamp((x - a->first) / (b->first - a->first), 0.f, 1.f));
}
// Lets values through up to from, and brings everything above it closer and closer to limit.
float squeeze(float x, float from, float limit) {
    const float room = std::max(4.f, limit - from);
    return x <= from ? x : from + room * (1 - std::exp((from - x) / room));
}
} // namespace

void tuckUnderHood(const Anatomy &a, QList<V> &points) {
    thread_local std::optional<Roof> roof;
    if (!roof || !roof->fits(a))
        roof.emplace(a);
    for (V &point : points) {
        V p = roof->local(point);
        const float y = p.y();
        // Half width of the skull, and how far the hair may stand out from it. Below the
        // brow it stays by the cheeks, so that the lining shows on both sides.
        const float skull = table(
            {{1540, 50}, {1600, 52}, {1660, 72}, {1740, 77}, {1780, 58}, {1800, 34}, {1860, 0}}, y);
        const float side = table(
            {{1540, 78}, {1610, 86}, {1700, 98}, {1750, 88}, {1780, 74}, {1810, 54}, {1860, 14}}, y);
        const float x = squeeze(std::abs(p.x()), skull, side);
        p.setX(p.x() < 0 ? -x : x);
        const float nape =
            table({{1540, 84}, {1600, 112}, {1700, 114}, {1770, 112}, {1820, 84}, {1860, 40}}, y);
        if (p.z() < 0)
            p.setZ(-squeeze(-p.z(), nape - 34, nape));
        if (const float top = roof->at(p.x(), p.z()); top > 0 && y > 1690)
            p.setY(squeeze(y, top - 38, top - 8));
        point = roof->world(p);
    }
}
} // namespace deylam
