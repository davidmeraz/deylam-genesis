#include "wardrobe/cloth.h"
#include "wardrobe/atelier.h"
#include "wardrobe/cape.h"
#include "animation/cliptime.h"
#include "wardrobe/train.h"
#include <limits>
#include <numbers>
#include <optional>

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
constexpr int maxNodes = trainColumns + clothLimit;
using Grid = std::array<V, maxNodes>;
V mix(V a, V b, float t) { return a + (b - a) * t; }
struct Link {
    int a, b;
    float length, stiffness;
};
// A point of one panel next to a cell of its neighbour. It stays on its side of that cloth. The
// points are the nodes and the middle of each cell, because the mesh also shows what lies between.
struct Overlap {
    std::array<int, 4> own, cell;
    std::array<float, 4> hold, share;
    float gap, side, depth;
    bool outside; // The node belongs to the panel on top.
};
struct Sheet {
    int first, columns;
};
// A point of a panel that may slide over a neighbour. The panels keep the order in which they lie.
struct Crossing {
    std::array<int, 4> own;
    std::array<float, 4> hold;
    int other;
    bool outside;
};
V normal(const Grid &grid, const std::array<int, 4> &c) {
    return V::crossProduct(grid[c[1]] - grid[c[0]] + grid[c[3]] - grid[c[2]],
                           grid[c[2]] - grid[c[0]] + grid[c[3]] - grid[c[1]])
        .normalized();
}
V blend(const Grid &grid, const std::array<int, 4> &c, const std::array<float, 4> &share) {
    V sum;
    for (int k = 0; k < 4; ++k)
        sum += share[k] * grid[c[k]];
    return sum;
}
} // namespace

struct Cloth {
    std::array<SkinPoint, maxNodes> bind;
    int cols = clothColumns, rows = clothRows;
    QList<Sheet> sheets{{0, clothColumns}};
    QList<Overlap> overlaps;
    QList<Crossing> crossings;
    float outwards = 1; // Sign that turns the normals of the grid away from the body.
    std::optional<TrainCut> cut;
    std::optional<CapeCut> cape;
    CapeNodes capeNodes;
    // The strips of the sash move on their own under a cape. Their joints follow those of the cape.
    std::shared_ptr<const Cloth> tails;
    bool closed = false, ribbons = false;
    float weight, flex, drag;
    int nodes() const { return cols * (rows + 1); }
};
int Rig::clothSize() const {
    if (cloth->ribbons)
        return strips * segments;
    return cloth->cols * cloth->rows + (cloth->tails ? strips * segments : 0);
}
int Rig::clothWidth() const { return cloth->cols; }
V Rig::clothPosition(int index) const {
    const int own = cloth->cols * cloth->rows;
    if (cloth->tails && index >= own)
        return cloth->tails->bind[cloth->tails->cols + index - own].point;
    return cloth->bind[cloth->cols + index].point;
}

namespace {
// Find where the panels lie on each other at rest.
void findOverlaps(Cloth &cloth, float scale) {
    Grid rest;
    for (int i = 0; i < cloth.nodes(); ++i)
        rest[i] = cloth.bind[i].point;
    const int count = cloth.sheets.size();
    const int middle = cloth.rows / 2 * cloth.cols + cloth.sheets.at(count / 2).first;
    const V facing = normal(rest, {middle, middle + 1, middle + cloth.cols, middle + cloth.cols + 1});
    cloth.outwards = facing.x() * rest[middle].x() + facing.z() * rest[middle].z() < 0 ? -1 : 1;
    for (int from = 0; from < count; ++from)
        for (int step : {1, count - 1}) {
            const auto &own = cloth.sheets.at(from), &other = cloth.sheets.at((from + step) % count);
            for (int point = 0; point < (2 * cloth.rows + 1) * (2 * own.columns - 1); ++point) {
                // Odd steps fall in the middle of a cell.
                const int row = point / (2 * own.columns - 1), column = point % (2 * own.columns - 1);
                if (row == 0 || row % 2 != column % 2)
                    continue;
                Overlap best;
                const int a = row / 2 * cloth.cols + own.first + column / 2;
                const bool middle = row % 2;
                best.own = middle ? std::array{a, a + 1, a + cloth.cols, a + cloth.cols + 1}
                                  : std::array{a, a, a, a};
                best.hold = middle ? std::array{.25f, .25f, .25f, .25f} : std::array{1.f, 0.f, 0.f, 0.f};
                const V p = blend(rest, best.own, best.hold);
                // Front and back lie over the sides, and the last front panel over the first.
                const int to = (from + step) % count;
                const bool front = from + to == count - 1 && std::abs(from - to) == count - 1;
                cloth.crossings << Crossing{best.own, best.hold, to, front ? from > to : from % 2 == 0};
                float nearest = .06f * scale;
                for (int j = 0; j < cloth.rows; ++j)
                    for (int i = 0; i + 1 < other.columns; ++i) {
                        const int a = j * cloth.cols + other.first + i;
                        const std::array cell{a, a + 1, a + cloth.cols, a + cloth.cols + 1};
                        constexpr int samples = 16;
                        for (int k = 0; k <= samples; ++k)
                            for (int l = 0; l <= samples; ++l) {
                                const float u = float(k) / samples, v = float(l) / samples;
                                const std::array share{(1 - u) * (1 - v), u * (1 - v), (1 - u) * v,
                                                       u * v};
                                const float d = (p - blend(rest, cell, share)).length();
                                if (d < nearest) {
                                    nearest = d;
                                    best.cell = cell;
                                    best.share = share;
                                }
                            }
                    }
                if (nearest >= .06f * scale)
                    continue;
                const V n = normal(rest, best.cell), away = p - blend(rest, best.cell, best.share);
                const float height = V::dotProduct(away, n);
                // Beyond the edge of the other panel there is nothing to rest on.
                if ((away - height * n).length() > .022f * scale)
                    continue;
                best.side = height < 0 ? -1 : 1;
                best.outside = away.x() * p.x() + away.z() * p.z() > 0;
                best.gap = std::abs(height);
                best.depth = .5f * row / cloth.rows;
                cloth.overlaps << best;
            }
        }
}
} // namespace

// Two independent chains for the strips of the sash, when no skirt covers them.
static std::shared_ptr<Cloth> sashTails(const Scene &s, const Cloth &fabric) {
    const auto &p = s.anatomy.outfit;
    const auto tails = std::ranges::find(s.meshes, "Wear.Ribbons", &Mesh::name);
    if (!auroraCut(p) || !p["belt"].toBool() || tails == s.meshes.end() ||
        tails->points.size() != 2 * strips * (segments + 1) * width)
        return {};
    auto cloth = std::make_shared<Cloth>();
    cloth->weight = fabric.weight;
    cloth->flex = fabric.flex;
    cloth->drag = fabric.drag;
    cloth->ribbons = true;
    const auto mat = tails->transform.matrix();
    const int cols = cloth->cols;
    for (int k = 0; k < strips; ++k)
        for (int j = 0; j <= segments; ++j) {
            const int row = k * (segments + 1) + segments - j;
            const int index = j ? cols + k * segments + j - 1 : k;
            cloth->bind[index].point = mat.map(tails->points[row * width + width / 2]);
        }
    return cloth;
}
// Sample the original cut, including existing DGEN meshes. The old pose is
// retained as a moving guide so the front slit still clears a lifted knee.
void attachCloth(const Scene &s, Rig &rig) {
    const auto &p = s.anatomy.outfit;
    auto cloth = std::make_shared<Cloth>();
    cloth->weight = .01f * p["weight"].toInt(50);
    cloth->flex = .01f * p["flexibility"].toInt(50);
    cloth->drag = .01f * p["dissipation"].toInt(50);
    if (caped(p)) {
        cloth->cols = capeColumns;
        cloth->rows = capeRows;
        cloth->cape.emplace(s.anatomy);
        auto &nodes = cloth->capeNodes;
        for (int y = 0; y <= capeRows; ++y)
            for (int x = 0; x < capeColumns; ++x) {
                const float u = float(x) / (capeColumns - 1), yoke = cloth->cape->yoke(u);
                const int i = y * capeColumns + x;
                nodes.rest[i] = cloth->cape->at(u, std::lerp(yoke, 1.f, float(y) / capeRows));
                cloth->bind[i].point = nodes.rest[i];
            }
        nodes.body = bodyCapsules(s, rig);
        nodes.weight = cloth->weight;
        nodes.flex = cloth->flex;
        nodes.drag = cloth->drag;
        cloth->tails = sashTails(s, *cloth);
        rig.cloth = std::move(cloth);
        return;
    }
    if (!p["coat"].toBool()) {
        // On the short cut, reuse the cloth palette for the sash.
        if (auto tails = sashTails(s, *cloth))
            rig.cloth = std::move(tails);
        return;
    }
    auto it = std::ranges::find(s.meshes, "Wear.Coat", &Mesh::name);
    if (it == s.meshes.end())
        return;
    if (panelTrain(p)) {
        if (it->points.size() != 2 * trainClothPoints())
            return;
        cloth->cols = trainColumns;
        cloth->rows = trainRows;
        cloth->cut.emplace(p);
        cloth->sheets.clear();
        const auto mat = it->transform.matrix();
        const auto guide = bindSkin(rig, *it);
        int start = 0;
        for (const auto &sheet : trainPanels) {
            cloth->sheets << Sheet{sheet.first, sheet.columns};
            for (int y = 0; y <= trainRows; ++y)
                for (int x = 0; x < sheet.columns; ++x) {
                    const int v = qRound(float(trainRows - y) * trainSpans / trainRows);
                    const int u = qRound(float(x) * sheet.spans / (sheet.columns - 1));
                    const int i = start + v * (sheet.spans + 1) + u;
                    cloth->bind[y * trainColumns + sheet.first + x] = {mat.map(it->points.at(i)),
                                                                       guide.at(i)};
                }
            start += (sheet.spans + 1) * (trainSpans + 1);
        }
        findOverlaps(*cloth, std::max(.1f, rig[Hips].y() / .93f));
        rig.cloth = std::move(cloth);
        return;
    }
    const bool closed = p["style"] == "academy";
    const int cols = cloth->cols, rows = cloth->rows;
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
// The cloth of the two front panels under a point, for the strips of the sash.
static Skin resting(const Rig &rig, const Grid &rest, const V &p) {
    const auto &cloth = *rig.cloth;
    std::array<int, 4> cell{};
    std::array<float, 4> share{};
    float nearest = std::numeric_limits<float>::max();
    for (const auto *sheet : {&cloth.sheets.first(), &cloth.sheets.last()})
        for (int y = 0; y < cloth.rows; ++y)
            for (int x = 0; x + 1 < sheet->columns; ++x) {
                const int a = y * cloth.cols + sheet->first + x;
                const std::array corners{a, a + 1, a + cloth.cols, a + cloth.cols + 1};
                constexpr int samples = 12;
                for (int k = 0; k <= samples; ++k)
                    for (int l = 0; l <= samples; ++l) {
                        const float u = float(k) / samples, v = float(l) / samples;
                        const std::array at{(1 - u) * (1 - v), u * (1 - v), (1 - u) * v, u * v};
                        const float distance = (p - blend(rest, corners, at)).lengthSquared();
                        if (distance < nearest) {
                            nearest = distance;
                            cell = corners;
                            share = at;
                        }
                    }
            }
    Skin skin;
    int left = 255;
    for (int k = 3; k >= 0; --k) {
        const bool pinned = cell[k] < cloth.cols;
        // Both top corners of a waist cell refer to Hips. The first one takes what is left.
        const int weight = k == 0 ? left : pinned ? 0 : std::min(left, qRound(255 * share[k]));
        skin.joints[k] = quint8(pinned ? int(Hips) : rig.clothStart() + cell[k] - cloth.cols);
        skin.weights[k] = quint8(weight);
        left -= weight;
    }
    return skin;
}
// The yoke lies on the back with the hood. Its edge is the first row of the free cloth.
static QList<Skin> capeWeights(const Rig &rig, const Mesh &m) {
    const auto part = capePart(m.name);
    const auto &cape = *rig.cloth->cape;
    QList<Skin> result;
    for (const auto &g : capePattern()) {
        if (g.part != part)
            continue;
        for (int j = 0; j <= g.ny; ++j)
            for (int i = 0; i <= g.nx; ++i) {
                const auto [u, down] = g.at(cape, float(i) / g.nx, float(j) / g.ny);
                const float yoke = cape.yoke(u);
                const float x = std::clamp(u, 0.f, 1.f) * (capeColumns - 1);
                const float y = std::clamp((down - yoke) / (1 - yoke), 0.f, 1.f) * capeRows;
                const int a = std::min(int(x), capeColumns - 2), b = std::min(int(y), capeRows - 1);
                auto joint = [&](int row, int column) {
                    return quint8(row ? rig.clothStart() + (row - 1) * capeColumns + column : int(Chest));
                };
                const int low = qRound(255 * (y - b)), high = 255 - low;
                // Both corners on the yoke are the same joint.
                const int down_ = qRound(low * (x - a)), up = b ? qRound(high * (x - a)) : 0;
                result << Skin{{joint(b, a), joint(b, a + 1), joint(b + 1, a), joint(b + 1, a + 1)},
                               {quint8(high - up), quint8(up), quint8(low - down_), quint8(down_)}};
            }
    }
    if (2 * result.size() != m.points.size())
        return {};
    return result + result;
}
QList<Skin> clothWeights(const Rig &rig, const Mesh &m) {
    if (capePart(m.name))
        return rig.cloth->cape ? capeWeights(rig, m) : QList<Skin>{};
    const bool gold = m.name == "Wear.RibbonTrim";
    if (gold || m.name == "Wear.Ribbons") {
        const int rowsPerStrip = gold ? 2 : segments + 1;
        if (m.points.size() != 2 * strips * rowsPerStrip * width)
            return {};
        QList<Skin> weights;
        if (rig.cloth->cut) {
            // Over the panels, each row of a strip rides on the cloth that it lies on.
            Grid rest;
            for (int i = 0; i < rig.cloth->nodes(); ++i)
                rest[i] = rig.cloth->bind[i].point;
            const auto mat = m.transform.matrix();
            for (int j = 0; j < strips * rowsPerStrip; ++j) {
                const auto ride = resting(rig, rest, mat.map(m.points.at(j * width + width / 2)));
                for (int x = 0; x < width; ++x)
                    weights << ride;
            }
            return weights + weights;
        }
        if (!rig.cloth->ribbons && !rig.cloth->tails)
            return {};
        const int first = rig.clothStart() + (rig.cloth->tails ? capeColumns * capeRows : 0);
        for (int k = 0; k < strips; ++k) {
            const int tip = first + (k + 1) * segments - 1;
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
    if (rig.cloth->ribbons || rig.cloth->cape)
        return {};
    const auto part = m.name == "Wear.Coat"          ? Panel::Coat
                      : m.name == "Wear.TrainLining" ? Panel::Lining
                      : m.name == "Wear.Hem"         ? Panel::Hem
                                                     : Panel::Piping;
    const bool closed = rig.cloth->closed;
    const int cols = rig.cloth->cols, rows = rig.cloth->rows;
    auto weight = [&](float u, float v, Sheet sheet) {
        const int width = sheet.columns;
        float x = std::clamp(u, 0.f, 1.f) * (closed ? width : width - 1);
        float y = std::clamp(v, 0.f, 1.f) * rows;
        const int a = std::min(int(x), width - 1), b = std::min(int(y), rows - 1);
        auto joint = [&](int i, int j) -> quint8 {
            // The last column has no weight beyond it, and must not name the next panel.
            const int column = rig.cloth->cut ? std::min(i, width - 1) : i % width;
            return j == 0 ? int(Hips) : rig.clothStart() + (j - 1) * cols + sheet.first + column;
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
    const auto &cut = rig.cloth->cut;
    for (auto g : cut ? cut->pattern() : coatPattern(rig.trainLength > 0, closed)) {
        if (g.panel != part)
            continue;
        if (cut) {
            for (int j = 0; j <= g.ny; ++j)
                for (int i = 0; i <= g.nx; ++i) {
                    const auto p = cut->at(g, float(i) / g.nx, float(j) / g.ny);
                    result << weight(p.u, p.down, rig.cloth->sheets.at(p.sheet));
                }
            continue;
        }
        for (int j = 0; j <= g.ny; ++j)
            for (int i = 0; i < g.nx + !closed; ++i)
                result << weight(g.u + g.width * (float(i) / g.nx), g.v + g.height * (float(j) / g.ny),
                                 {0, cols});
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
    const int cols = r.cloth->cols, nodes = r.cloth->nodes();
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
void simulateRibbons(const Rig &r, const Motion &m, const Cloth &cloth, int first, QList<Pose> &poses) {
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
            bind[j] = cloth.bind[cloth.cols + k * segments + j - 1].point;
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
                const int slot = first + k * segments + j - 1, joint = r.clothStart() + slot;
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
    std::array<float, maxNodes> freedom{};
    QList<Link> links;
    const Cloth &cloth;
    int cols, rows, nodes;
    float scale, flex, mass, retain, gain;
    FabricSolver(const Rig &r, const Motion &m, const Grid &initial)
        : pos(initial), previous(initial), cloth(*r.cloth), cols(cloth.cols), rows(cloth.rows),
          nodes(cloth.nodes()) {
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
            for (const auto &sheet : cloth.sheets)
                for (int x = 0; x < sheet.columns; ++x) {
                    const int width = sheet.columns, row = y * cols + sheet.first;
                    const int i = row + x, next = row + (x + 1) % width;
                    // Short panels over the thighs have much less slack than the train.
                    const float drop = (cloth.bind[x].point.y() - cloth.bind[i].point.y()) / scale;
                    freedom[i] = std::clamp(drop / .70f, .05f, 1.f);
                    freedom[i] *= freedom[i];
                    connect(i - cols, i, .78f);
                    if (y >= 2)
                        connect(i - 2 * cols, i, .23f - .18f * flex);
                    if (x + 1 < width || cloth.closed) {
                        connect(i, next, .42f);
                        connect(i - cols, next, .25f - .16f * flex);
                        connect(next - cols, i, .25f - .16f * flex);
                    }
                    if (x + 2 < width || cloth.closed)
                        connect(i, row + (x + 2) % width, .10f - .08f * flex);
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
                for (const auto &overlap : cloth.overlaps)
                    layer(overlap);
                for (int i = cols; i < nodes; ++i) {
                    V d = pos[i] - target[i];
                    const float limit = scale * (.055f + .15f * flex) * freedom[i];
                    if (d.lengthSquared() > limit * limit)
                        pos[i] = target[i] + d.normalized() * limit;
                    for (const auto &leg : legs)
                        contact(pos[i], target[i], leg);
                    pos[i].setY(std::max(pos[i].y(), .014f * scale));
                }
                for (const auto &overlap : cloth.overlaps)
                    cover(overlap);
            }
            for (int pass = 0; pass < 2; ++pass)
                for (const auto &crossing : cloth.crossings)
                    order(pos, crossing);
        }
    }

    // Keep a node on its side of the neighbouring panel, and close to it near the waist. Towards
    // the hem the panels may slide apart, as the vents of a coat do.
    void layer(const Overlap &o) {
        const V n = normal(pos, o.cell) * o.side,
                away = blend(pos, o.own, o.hold) - blend(pos, o.cell, o.share);
        const float height = V::dotProduct(away, n), depth = o.depth * o.depth;
        const V slide = away - height * n;
        V move = n * (std::clamp(height, .9f * o.gap, o.gap + scale * (.003f + .035f * depth)) - height);
        const float drift = slide.length(), limit = scale * (.006f + .075f * depth);
        if (drift > limit)
            move -= slide * (.5f * (drift - limit) / drift);
        if (move.lengthSquared() < 1.e-12f)
            return;
        const float mass = give(o.own, o.hold) + give(o.cell, o.share);
        if (mass < .01f)
            return;
        push(pos, o.own, o.hold, move / mass);
        push(pos, o.cell, o.share, -move / mass);
    }
    // How far a point moves when its cell takes a push of one. The waistband does not move.
    float give(const std::array<int, 4> &cell, const std::array<float, 4> &share) const {
        float sum = 0;
        for (int k = 0; k < 4; ++k)
            if (cell[k] >= cols)
                sum += share[k] * share[k];
        return sum;
    }
    void push(Grid &grid, const std::array<int, 4> &cell, const std::array<float, 4> &share,
              const V &move) const {
        for (int k = 0; k < 4; ++k)
            if (cell[k] >= cols)
                grid[cell[k]] += share[k] * move;
    }

    // In a stride the panels slide away from the cells they rest on. Look for the cloth that is
    // under or over each point now, and lift the panel on top.
    void order(Grid &grid, const Crossing &c) const {
        const auto &other = cloth.sheets.at(c.other);
        const V p = blend(grid, c.own, c.hold);
        float nearest = .05f * scale, height = 0;
        std::array<int, 4> cell{};
        std::array<float, 4> share{};
        V up;
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x + 1 < other.columns; ++x) {
                const int a = y * cols + other.first + x;
                const std::array corners{a, a + 1, a + cols, a + cols + 1};
                const V across = .5f * (grid[a + 1] - grid[a] + grid[a + cols + 1] - grid[a + cols]);
                const V along = .5f * (grid[a + cols] - grid[a] + grid[a + cols + 1] - grid[a + 1]);
                const V d = p - blend(grid, corners, {.25f, .25f, .25f, .25f});
                const float aa = across.lengthSquared(), bb = along.lengthSquared(),
                            ab = V::dotProduct(across, along), det = aa * bb - ab * ab;
                if (det < 1.e-12f)
                    continue;
                const float da = V::dotProduct(d, across), db = V::dotProduct(d, along);
                const float u = std::clamp((da * bb - db * ab) / det, -.5f, .5f) + .5f;
                const float v = std::clamp((db * aa - da * ab) / det, -.5f, .5f) + .5f;
                const std::array at{(1 - u) * (1 - v), u * (1 - v), (1 - u) * v, u * v};
                const V away = p - blend(grid, corners, at);
                if (away.length() >= nearest)
                    continue;
                nearest = away.length();
                cell = corners;
                share = at;
                up = cloth.outwards * normal(grid, corners);
                height = V::dotProduct(away, up);
            }
        const float gap = .0035f * scale, sunk = gap - (c.outside ? height : -height);
        // Past the edge of the other panel there is nothing to rest on.
        if (nearest >= .05f * scale || sunk <= 0 ||
            nearest * nearest - height * height > .000025f * scale * scale)
            return;
        const auto &upper = c.outside ? c.own : cell;
        const auto &hold = c.outside ? c.hold : share;
        push(grid, upper, hold, up * (sunk / std::max(give(upper, hold), .1f)));
    }

    // The leg already holds the panel underneath, so the one on top gives way.
    void cover(const Overlap &o) {
        const V n = normal(pos, o.cell) * o.side;
        const float height = V::dotProduct(blend(pos, o.own, o.hold) - blend(pos, o.cell, o.share), n);
        if (height >= .9f * o.gap)
            return;
        const V move = n * (.9f * o.gap - height);
        // Next to the waistband little of a cell is free.
        if (o.outside)
            push(pos, o.own, o.hold, move / std::max(give(o.own, o.hold), .1f));
        else
            push(pos, o.cell, o.share, -move / std::max(give(o.cell, o.share), .1f));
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
        return simulateRibbons(r, m, *r.cloth, 0, poses);
    if (r.cloth->cape) {
        simulateCape(r, m, r.cloth->capeNodes, poses);
        if (r.cloth->tails)
            simulateRibbons(r, m, *r.cloth->tails, capeColumns * capeRows, poses);
        return;
    }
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
