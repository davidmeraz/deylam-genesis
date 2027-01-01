#include "wardrobe/atelier.h"
#include "wardrobe/cape.h"
#include "wardrobe/cloth.h"
#include "wardrobe/drapery.h"
#include "wardrobe/hood.h"
#include "appearance/identity.h"
#include "anatomy/master.h"
#include "modeling/topology.h"
#include "wardrobe/train.h"
#include "wardrobe/wardrobe.h"
#include <numbers>
#include <numeric>
namespace deylam {
namespace {
constexpr float pi = std::numbers::pi_v<float>;
void quad(Mesh &m, int a, int b, int c, int d) { m.faces.append({a, b, c, d}); }
// Duplicate the shell inwards and stitch only its exposed edges. Each connected
// garment stays closed at the neckline, cuffs, hem and openings.
void lineShell(Mesh &m, float depth) {
    m.update();
    int n = m.points.size(), count = m.faces.size();
    for (int i = 0; i < n; i++)
        m.points << m.points.at(i) - m.normals[i] * depth;
    QSet<Edge> border;
    for (int i = 0; i < count; i++) {
        const auto &f = m.faces.at(i);
        Face inner;
        for (int k = 0; k < f.size(); k++) {
            int a = f[k], b = f[(k + 1) % f.size()];
            if (!border.remove({b, a}))
                border.insert({a, b});
            inner << n + a;
        }
        // Keep the same triangulation diagonal on both sides of a bent panel.
        // Switching it can push triangles of the lining through the fabric.
        std::reverse(inner.begin() + 1, inner.end());
        m.faces << inner;
    }
    auto edges = border.values();
    std::sort(edges.begin(), edges.end());
    for (auto [a, b] : edges)
        quad(m, b, a, n + a, n + b);
}
// Use the same patch selection when building a shell and when reading one back.
// Each cut has at most two strips, including the arm/torso join of the doublet.
struct Strip {
    Zone zone = Zone::Other;
    int from = 0, to = -1;
    bool contains(BodyPatch q) const { return q.zone == zone && q.row >= from && q.row <= to; }
};
struct Cut {
    Strip a, b;
    bool contains(BodyPatch q) const { return a.contains(q) || b.contains(q); }
};
QMap<QString, Cut> pattern(const J &p) {
    const int sleeve = p["sleeve"].toInt();
    const auto style = p["style"].toString();
    const int high = style == "academy" || style == "hooded" ? 11 : style == "ranger" ? 10 : 9;
    const bool aurora = auroraCut(p);
    using enum Zone;
    return {{"Trousers", {{Leg, 1, 15}, {Torso, 0, 4}}},
            {"Doublet", {{Torso, 3, 19}, {Arm, 1, sleeve}}},
            {"Cuffs", {{Arm, sleeve, sleeve}, {}}},
            {"Boots", {{Leg, high, aurora ? 16 : 21}, {}}},
            {"Soles", {{Leg, 20, 21}, {}}},
            {"BootTrim", {{Leg, high, high}, {Leg, 15, aurora ? -1 : 15}}},
            {"Bracers", {{Arm, 10, aurora ? 14 : 13}, {}}},
            {"Brass", {{Arm, 10, 10}, {Arm, aurora ? 14 : 13, aurora ? 14 : 13}}},
            {"Shoulders", {{Arm, 1, 2}, {}}},
            {"ShoulderTrim", {{Arm, 2, 2}, {}}},
            {"Collar", {{Torso, 19, 19}, {}}}};
}
// The front meridians of the 24-point limb rings in the native pattern.
// Each ribbon uses the same anchors for construction and for skinning.
constexpr int sleeveColumn = 19;
QList<QList<int>> seamPaths(const Mesh &body, const J &p, bool sleeve, bool legacy = false) {
    const auto &patches = bodyPatches();
    const auto zone = sleeve ? Zone::Arm : Zone::Leg;
    const int first = sleeve ? (legacy ? 2 : 1) : 10;
    const int column = sleeve ? (legacy ? 21 : sleeveColumn) : 2;
    const int last = sleeve ? std::min(p["sleeve"].toInt() - 1, p["bracers"].toBool() ? 9 : 12) : 15;
    if (last < first)
        return {};
    QList<QList<int>> paths(2);
    for (int k = 0; k < patches.size(); ++k) {
        const auto q = patches.at(k);
        if (q.zone != zone || q.row < first || q.row > last)
            continue;
        if (k && patches.at(k - 1).zone == zone && patches.at(k - 1).row == q.row)
            continue;
        const int front = 4 * (k + column);
        const auto &quad = body.faces.at(front);
        const bool left = body.points.at(quad[0]).x() > 0;
        auto &path = paths[left ? 0 : 1];
        const int edge = left == sleeve ? 3 : 1;
        // Start on the sleeve side of the armhole, clear of the fold on overhead reaches.
        if (!sleeve || legacy || q.row != first)
            path << quad[0];
        path << quad[edge];
        if (q.row == last)
            path << body.faces.at(front + edge).first();
    }
    return paths;
}
// The clothes can be cut on a slimmer form than the body they cover. Every point
// keeps its place in the topology, so the garments still move with the skin.
// Hands, neck and legs stay as they are, and the form meets them without a step.
Mesh dressForm(const Mesh &body, float slim) {
    if (slim <= 0)
        return body;
    Mesh form = body;
    const auto &patches = bodyPatches();
    const int count = body.points.size();
    // Ring position of each point: whole numbers in the middle of a patch, halves between two.
    QList<float> trunk(count), arm(count);
    QList<int> trunkHits(count), armHits(count);
    for (int k = 0; k < patches.size(); ++k) {
        const auto &q = patches.at(k);
        if (q.zone != Zone::Torso && q.zone != Zone::Arm)
            continue;
        const bool limb = q.zone == Zone::Arm;
        QSet<int> ids;
        for (int f = 4 * k; f < 4 * k + 4; ++f)
            for (int id : body.faces.at(f))
                ids.insert(id);
        for (int id : ids) {
            (limb ? arm : trunk)[id] += q.row;
            ++(limb ? armHits : trunkHits)[id];
        }
    }
    auto ramp = [](float from, float to, float x) {
        const float t = std::clamp((x - from) / (to - from), 0.f, 1.f);
        return t * t * (3 - 2 * t);
    };
    constexpr int rings = 32;
    std::array<std::array<V, rings>, 2> centre{};
    std::array<std::array<int, rings>, 2> hits{};
    auto ring = [&](int i) { return std::min(rings - 1, qRound(2 * arm[i] / armHits[i])); };
    float armhole = 0;
    int seam = 0;
    for (int i = 0; i < count; ++i) {
        const V p = body.points.at(i);
        if (!armHits[i])
            continue;
        const int side = p.x() > 0;
        centre[side][ring(i)] += p;
        ++hits[side][ring(i)];
        if (trunkHits[i]) {
            armhole += std::abs(p.x());
            ++seam;
        }
    }
    if (!seam)
        return form;
    armhole /= seam;
    for (int side = 0; side < 2; ++side)
        for (int r = 0; r < rings; ++r)
            if (hits[side][r])
                centre[side][r] /= hits[side][r];
    for (int i = 0; i < count; ++i) {
        V p = body.points.at(i);
        const int side = p.x() > 0;
        float shift = 0;
        if (armHits[i]) {
            const int r = ring(i);
            const float row = arm[i] / armHits[i];
            const int before = r > 0 && hits[side][r - 1] ? r - 1 : r;
            const int after = r + 1 < rings && hits[side][r + 1] ? r + 1 : r;
            const V axis = (centre[side][after] - centre[side][before]).normalized();
            V away = p - centre[side][r];
            away -= axis * V::dotProduct(away, axis);
            const float thin = .46f * ramp(-.5f, 3.5f, row) * (1 - ramp(10, 14, row));
            p -= away * slim * thin;
            shift = 1 - ramp(1, 13, row);
        } else if (trunkHits[i]) {
            const float row = trunk[i] / trunkHits[i];
            shift = ramp(1, 6, row) * (1 - ramp(16.5f, 19, row));
            p.setZ(p.z() * (1 - .12f * slim * shift));
        }
        const float x = std::min(std::abs(body.points.at(i).x()), armhole);
        p.setX(p.x() - (side ? 1 : -1) * .27f * slim * shift * x);
        form.points[i] = p;
    }
    form.update();
    return form;
}
// Cross-sections of a forearm or a leg at right angles to its axis. The angle starts at the
// front and grows towards the outer side, so both limbs share one mirrored pattern.
struct Limb {
    static constexpr int turns = 48;
    V origin, axis, front, outer;
    float from = 0, step = 1;
    QList<V> centre;
    QList<std::array<float, turns>> radius;
    V at(float angle, float along, float lift) const {
        const float r = std::clamp((along - from) / step, 0.f, centre.size() - 1.001f);
        const float c = (angle / (2 * pi) - std::floor(angle / (2 * pi))) * turns;
        const int i = int(r), j = int(c) % turns, k = (j + 1) % turns;
        const float t = r - i, u = c - int(c);
        const float size = (1 - t) * std::lerp(radius[i][j], radius[i][k], u) +
                           t * std::lerp(radius[i + 1][j], radius[i + 1][k], u);
        const V middle = (1 - t) * centre[i] + t * centre[i + 1];
        return middle + axis * (along - V::dotProduct(middle - origin, axis)) +
               (front * std::cos(angle) + outer * std::sin(angle)) * (size + lift);
    }
};
struct Tailor {
    const Mesh body;
    const J &p;
    QList<Mesh> parts;
    int torso[21][32]{};
    float unit, ease;
    bool academy, ranger, hooded;
    const Anatomy &anatomy;
    std::function<V(V)> place;
    bool female = false;
    QMap<QString, Cut> cuts;
    Tailor(const Scene &s)
        : body(nativeBody(s) && currentMaster(s)
                   ? dressForm(s.meshes.first(), s.anatomy.outfit["slim"].toInt() * .01f)
                   : s.meshes.first()),
          p(s.anatomy.outfit), anatomy(s.anatomy) {
        cuts = pattern(p);
        unit = s.anatomy.params["height"].toDouble() / 180000.;
        ease = p["ease"].toInt();
        academy = p["style"] == "academy";
        ranger = p["style"] == "ranger";
        hooded = p["style"] == "hooded";
        place = bodyMap(s.anatomy);
        female = s.anatomy.profile == "female";
        const auto &patches = bodyPatches();
        require(patches.size() * 4 == body.faces.size(), "Topología incompatible con Atelier");
        for (int i = 0; i < patches.size(); i++) {
            auto q = patches[i];
            if (q.zone == Zone::Torso && q.row <= 20)
                torso[q.row][q.column] = 4 * i;
        }
    }
    void finish(Mesh &m, QString name, QColor color, float thickness = 0) {
        if (m.faces.empty())
            return;
        m.name = "Wear." + name;
        m.parent = "Vestuario";
        m.color = color;
        if (thickness > 0)
            lineShell(m, thickness * unit);
        m.update();
        parts << std::move(m);
    }
    // Cut the silver band along the forearm, with a short point directly under
    // the sleeve braid. Sample between the same rings as the leather beneath it.
    V cuff(int patch, int column, int child, int corner, float lift, bool wrist) const {
        const int first = 4 * patch;
        const bool reverse = body.points[body.faces[first].first()].x() < 0;
        // Recover the point on the 3-by-3 grid of the subdivided patch.
        auto across = [](int i) { return int(i == 1 || i == 2); };
        int u = across(child) + across(corner);
        int v = int(child >= 2) + int(corner >= 2);
        if (reverse)
            std::swap(u, v);
        auto edge = [&](bool distal) {
            const int along = reverse ? 1 : 3, around = 4 - along;
            const int face = distal ? along : 0;
            const int id = u == 2 ? body.faces[first + (distal ? 2 : around)].first()
                                  : body.faces[first + face][u * (distal ? along : around)];
            return body.points[id] + unit * lift * body.normals[id];
        };
        const V start = edge(wrist), span = edge(!wrist) - start;
        const float distance = std::abs(std::remainder(column + u * .5f - sleeveColumn, 24.f));
        const float peak = std::max(0.f, 1 - distance / 4);
        const float width = wrist ? 7 + 9 * peak : 9 + 14 * peak;
        const float t = std::min(.95f, width * unit / std::max(span.length(), unit));
        return start + span * (t * .5f * (wrist ? 2 - v : v));
    }
    // The four child faces of each master quad retain their original corner
    // order. Use that correspondence instead of a spatial cut through the arms.
    void fit(QString name, QColor color, float offset) {
        const auto cut = cuts.value(name);
        Mesh m;
        QHash<int, int> mapped;
        const auto &patches = bodyPatches();
        const bool aurora = auroraCut(p);
        int ringStart = 0;
        for (int k = 0; k < patches.size(); k++) {
            auto q = patches[k];
            if (!cut.contains(q))
                continue;
            if (k == 0 || patches[k - 1].zone != q.zone || patches[k - 1].row != q.row)
                ringStart = k;
            for (int j = 0; j < 4; j++) {
                Face f;
                for (int id : body.faces[4 * k + j]) {
                    if (!mapped.contains(id)) {
                        mapped[id] = m.points.size();
                        V pt = body.points[id];
                        // Keep the trouser waistband below even the tightest doublet.
                        float lift = name == "Trousers" && q.zone == Zone::Torso ? 3.f : offset;
                        if (q.zone == Zone::Leg && q.row < 5)
                            lift *= .65f;
                        const V normal = body.normals[id];
                        if (aurora && name == "BootTrim") {
                            // A swept silver point protects the front of each knee.
                            const float ridge = std::pow(std::max(0.f, normal.z()), 6.f);
                            pt.setY(pt.y() + unit * (ridge * 46 - 8));
                            lift += 4;
                        }
                        // Taper beyond the last possible sleeve ring. Leave room
                        // for the lining and the wrist hinge at the hand.
                        if (aurora && name == "Bracers" && q.row > 12) {
                            const int corner = (j + f.size()) % 4;
                            const bool reverse = pt.x() < 0;
                            auto distal = [reverse](int i) { return reverse ? i == 1 || i == 2 : i >= 2; };
                            float t = (q.row - 13) * .5f + .25f * (distal(j) + distal(corner));
                            lift = std::lerp(lift, 4.5f, t);
                        }
                        if (aurora && name == "Brass" && q.row == 14)
                            lift = 7.5f;
                        if (aurora && name == "Brass")
                            m.points << cuff(k, k - ringStart, j, (j + f.size()) % 4, lift, q.row == 14);
                        else
                            m.points << pt + unit * lift * normal;
                    }
                    f << mapped.value(id);
                }
                m.faces << f;
            }
        }
        finish(m, name, color, 2);
    }
    V onChest(float col, float row, float lift) const {
        float c = col - 32 * std::floor(col / 32);
        if (c >= 32)
            c = 0;
        int j = int(c), i = int(row);
        float u = (c - j) * 2, v = (row - i) * 2;
        int corner = v < 1 ? (u < 1 ? 0 : 1) : (u < 1 ? 3 : 2);
        const auto &f = body.faces[torso[i + 1][j] + corner];
        auto point = [&](int k) {
            int id = f[(k + 4 - corner) % 4];
            return body.points[id] + body.normals[id] * lift * unit;
        };
        u -= std::floor(u);
        v -= std::floor(v);
        return (1 - v) * ((1 - u) * point(0) + u * point(1)) + v * ((1 - u) * point(3) + u * point(2));
    }
    static void surface(Mesh &m, int nx, int ny, bool wrap, auto at) {
        int base = m.points.size(), stride = wrap ? nx : nx + 1;
        for (int y = 0; y <= ny; y++)
            for (int x = 0; x < stride; x++) {
                m.points << at(float(x) / nx, float(y) / ny);
                if (y) {
                    int a = base + (y - 1) * stride + x, b = base + (y - 1) * stride + (x + 1) % stride;
                    if (wrap || x < nx)
                        quad(m, a, b, b + stride, a + stride);
                }
            }
    }
    void panels(Mesh &cloth, Mesh &inner, Mesh &hem, Mesh &edge, bool splitTrain, auto at) {
        for (auto g : coatPattern(splitTrain, academy)) {
            Mesh &part = g.panel == Panel::Coat ? cloth : g.panel == Panel::Lining ? inner
                                            : g.panel == Panel::Hem ? hem : edge;
            surface(part, g.nx, g.ny, academy, [&](float u, float v) {
                return at(g.u + g.width * u, g.v + g.height * v, g.lift);
            });
        }
    }
    void oval(Mesh &m, V center, V size, int count = 8) {
        int first = m.points.size();
        for (int j = 0; j < count; j++) {
            float a = 2 * pi * j / count;
            m.points << center + V(std::sin(a) * size.x(), std::cos(a) * size.y(), 0) * unit;
        }
        m.points << center + V(0, 0, size.z()) * unit << center - V(0, 0, size.z() * 1.6f) * unit;
        for (int j = 0; j < count; j++) {
            int a = first + j, b = first + (j + 1) % count;
            m.faces.append({b, a, first + count});
            m.faces.append({a, b, first + count + 1});
        }
    }
    void coat(QColor fabric, QColor lining, QColor gold) {
        float length = p["length"].toInt() * 10, flare = p["flare"].toInt(), folds = p["folds"].toInt();
        float gap = academy ? 0 : ranger ? .55f : .36f;
        float hip = std::abs(onChest(8, 2, 0).x()) / unit;
        float depth = onChest(0, 2, 0).z() / unit;
        auto skirt = [&](float u, float t, float lift) {
            float angle = gap + (2 * pi - 2 * gap) * u;
            V waist = onChest(angle * 16 / pi, 4.5f, ease + 7);
            float x = std::sin(angle), z = std::cos(angle);
            float wave = std::cos(angle * (academy ? 18 : 12));
            float fold = folds * .14f * wave * t;
            float hem = length * (1 - (academy  ? .04f
                                       : ranger ? .16f
                                                : .25f) *
                                          z) +
                        t * (ranger ? 34 : 9) * wave;
            // Clamp the drop, not the vertex height, so the hem trim keeps
            // its thickness even at maximum length on short-legged bodies.
            float height = t * std::min(hem, waist.y() / unit - 38.f);
            float spread = flare * t * (academy ? 1.46f : 1.03f) + fold;
            float mix = qBound(0.f, height / 95, 1.f);
            V skirtPoint =
                V(x * (hip + ease + 26 + spread), 0, z * (depth + ease + 42 + .72f * spread) - 7) * unit;
            V pt = waist * (1 - mix) + skirtPoint * mix;
            pt.setY(waist.y() - height * unit);
            return pt + V(x, 0, z) * lift * unit;
        };
        Mesh skirtM, edge, hem, inner;
        panels(skirtM, inner, hem, edge, false, skirt);
        finish(skirtM, "Coat", fabric, 3);
        finish(hem, "Hem", lining, 2);
        finish(edge, "Piping", gold, 1.5f);
        if (!academy) {
            Mesh tabard, trim;
            auto panel = [&](float u, float v, float lift) {
                float x = u * 2 - 1, t = 1 - v;
                float drop = length * (ranger ? .69f : .78f) * t * (1 - .21f * std::abs(x));
                V top = onChest(0, 4.5f, ease + 11);
                float z = std::lerp(top.z() / unit, depth + ease + 43, qMin(1.f, drop / 110)) +
                          t * flare * .55f + lift;
                return V(x * (59 + t * 13), top.y() / unit - drop, z - 6 * x * x) * unit;
            };
            surface(tabard, 12, 12, false, [&](float u, float v) { return panel(u, v, 0); });
            for (float start : {0.f, .94f})
                surface(trim, 1, 12, false,
                        [&](float u, float v) { return panel(start + u * .06f, v, 2); });
            surface(trim, 12, 1, false, [&](float u, float v) { return panel(u, .04f + v * .025f, 3); });
            // A double chevron follows the curved apron, including its pointed end.
            Mesh motif;
            for (float start : {.14f, .55f}) {
                surface(motif, 16, 2, false, [&](float u, float v) {
                    float x = u * 2 - 1;
                    return panel(.5f + .4f * x, start + .12f * std::abs(x) + .025f * v, 3);
                });
            }
            for (float sign : {-1.f, 1.f})
                surface(motif, 2, 16, false, [&](float u, float v) {
                    float x = sign * (.28f - .54f * std::abs(v - .5f)) + .05f * (u - .5f);
                    return panel(.5f + x, .22f + .27f * v, 3);
                });
            finish(motif, "Insignia", fabric, 1.5f);
            finish(tabard, "Tabard", lining, 3);
            finish(trim, "Embroidery", gold, 1);
        }
    }
    // The cloth of the hooded train at an angle around the body and a drop below the sash.
    // It falls in a straight line and spreads more to the sides than to the front.
    V skirtAt(float angle, float drop, float lift) const {
        const float hip = std::abs(onChest(8, 2, 0).x()) / unit, depth = onChest(0, 2, 0).z() / unit;
        const float x = std::sin(angle), z = std::cos(angle);
        const V waist = onChest(angle * 16 / pi, 4.6f, ease + 5 + lift);
        const bool panels = panelTrain(p);
        const float s = std::min(1.f, drop / (panels ? 185 : 180)), blend = s * (2 - s);
        const float ripple = .1f * p["folds"].toInt() * std::cos(9 * angle);
        const float width = ease + (panels ? 9 : 12) + (p["flare"].toInt() * 1.3f + ripple) * drop / 740;
        const V lower(x * (hip + 1.15f * width + lift), 0,
                      z * (depth + width * (z > 0 ? .95f : .8f) + 5 + lift) - 8);
        V pt = (1 - blend) * waist + blend * lower * unit;
        pt.setY(waist.y() - drop * unit);
        return pt;
    }
    // Five panels sewn to the waistband. Where they overlap they keep the thickness of their trims.
    void panelledTrain(QColor white, QColor blue, QColor gold) {
        const TrainCut cut(p);
        auto place = [&](const PatternPoint &q, float lift) {
            const float around = cut.turn(q), front = std::min(around, 1 - around);
            const float overlap = -.07f - .08f * (1 - q.down);
            const float turn = overlap + around * (2 * pi - 2 * overlap);
            const float angle = turn + .27f * (1 - q.down) * std::max(0.f, 1 - front / .3f);
            const float top = onChest(turn * 16 / pi, 4.6f, 0).y() / unit;
            const float drop = q.down * std::min(top - 46, cut.length(q.sheet, q.u));
            return skirtAt(angle, drop, lift + cut.lift(q));
        };
        Mesh cloth, hem, piping, inner;
        for (const auto &g : cut.pattern()) {
            Mesh &part = g.panel == Panel::Coat     ? cloth
                         : g.panel == Panel::Lining ? inner
                         : g.panel == Panel::Hem    ? hem
                                                    : piping;
            surface(part, g.nx, g.ny, false,
                    [&](float u, float v) { return place(cut.at(g, u, v), g.lift); });
        }
        finish(cloth, "Coat", white, 2);
        finish(inner, "TrainLining", blue, 1.5f);
        finish(hem, "Hem", blue, 1.5f);
        finish(piping, "Piping", gold, 1);
    }
    // The hooded train hangs in panels that overlap like pleats. Each column of the pattern has
    // its place around the body, so the corners of the cloth fall on whole columns.
    void steppedTrain(QColor white, QColor blue, QColor gold, float length) {
        struct Step {
            float column, side, cut, layer;
        };
        static constexpr Step steps[] = {
            {0, 0, .185f, 0},      {18, .138f, .56f, 7},   {21, .116f, .625f, -7}, {29, .200f, .735f, 7},
            {32, .174f, .80f, -8}, {34, .184f, .985f, -8}, {45, .385f, .79f, -8},  {48, .352f, .80f, 6},
            {49, .352f, .815f, 6}, {64, .5f, .575f, 0}};
        // Where each column hangs before the steps open: a turn takes a narrow strip and the cloth
        // always moves on around the body, or it would lie on itself in the same layer.
        std::array<float, std::size(steps)> closed;
        for (size_t i = 0; i < closed.size(); ++i) {
            closed[i] = steps[i].side;
            if (i + 1 < closed.size() && steps[i + 1].side < steps[i].side)
                closed[i] = .5f * (steps[i].side + steps[i + 1].side) - .002f;
            if (i && steps[i].side < steps[i - 1].side)
                closed[i] = closed[i - 1] + .004f;
            else if (i)
                closed[i] = std::max(closed[i], closed[i - 1] + .0015f);
        }
        auto panel = [&](float u, float down, float lift) {
            const float column = std::min(u, 1 - u) * 128;
            int i = 0;
            while (i + 2 < int(std::size(steps)) && column > steps[i + 1].column)
                ++i;
            const auto &a = steps[i], &b = steps[i + 1];
            const float t = (column - a.column) / (b.column - a.column);
            // The panels spread below the hips, and the steps between them open towards the hem.
            const float open = std::clamp((down - .32f) / .68f, 0.f, 1.f);
            const bool turned = b.side < a.side;
            const float seam = std::lerp(closed[i], closed[i + 1], t);
            const float side = std::lerp(std::lerp(column / 128, seam, std::min(1.f, 2 * down)),
                                         std::lerp(a.side, b.side, t), open);
            // Between two panels the cloth runs backwards. Its lining and its trims stay inside it.
            if (turned)
                lift = std::lerp(lift, -1.f, std::min({1.f, 3 * std::min(t, 1 - t), 8 * open}));
            // The right panel crosses over the left one until the cloth opens under the buckle.
            const float overlap = -.15f * (1 - down);
            const float turn = overlap + (u < .5f ? side : 1 - side) * (2 * pi - 2 * overlap);
            const float over = 7 * std::max(0.f, 1 - (1 - u) / .08f);
            const float top = onChest(turn * 16 / pi, 4.6f, 0).y() / unit;
            const float drop = down * std::min(top - 46, length * std::lerp(a.cut, b.cut, t));
            // The layers part as fast as they overlap, so the lining never shows between two of them.
            const float layer = std::lerp(a.layer, b.layer, t) * open;
            return skirtAt(turn + .27f * (1 - down), drop, lift + layer + over);
        };
        Mesh cloth, hem, piping, inner;
        panels(cloth, inner, hem, piping, true, panel);
        finish(cloth, "Coat", white, 2);
        finish(inner, "TrainLining", blue, 1.5f);
        finish(hem, "Hem", blue, 1.5f);
        finish(piping, "Piping", gold, 1);
    }
    // A split train, cut higher over the knees. Trim samples the same panel,
    // so its edge follows changes in the wearer's waist, flare and pleats.
    void train(QColor white, QColor blue, QColor gold) {
        float length = 10.f * p["length"].toInt();
        float hip = std::abs(onChest(8, 2, 0).x()) / unit;
        float depth = onChest(0, 2, 0).z() / unit;
        if (panelTrain(p))
            return panelledTrain(white, blue, gold);
        if (hooded)
            return steppedTrain(white, blue, gold, length);
        auto panel = [&](float u, float down, float lift) {
            float angle = .27f * (1 - down) + .065f + u * (2 * pi - .13f);
            float x = std::sin(angle), z = std::cos(angle);
            V waist = onChest(angle * 16 / pi, 4.6f, ease + 6);
            // The two long side points flank a shorter back. Keep the endpoints
            // exact at the front slit, including on platforms where sin(pi) < 0.
            float side = std::min(u, 1 - u);
            float cut = side < .21f   ? .27f + 1.78f * side
                        : side < .34f ? .644f + 2.72f * (side - .21f)
                                      : .998f - 1.20f * (side - .34f);
            // Each long point is a corner of the cloth, not the crest of a wave.
            const float point = std::max(0.f, 1 - std::abs(side - .34f) / .085f);
            float drop = length * (cut + .085f * point + .053f * std::sin(4 * pi * u));
            float h = down * std::min(waist.y() / unit - 46, drop);
            float fold = .31f * p["folds"].toInt() * std::cos(12 * angle) * (1 - .8f * point);
            float width = ease + 22 + lift + (p["flare"].toInt() * 1.72f + fold) * h / 740;
            V lower(x * (hip + width), 0, z * (depth + width * .72f + 8) - 8);
            float t = 1 - std::pow(std::max(0.f, 1 - h / 225), 2.f);
            auto pt = (1 - t) * (waist + unit * lift * V(x, 0, z)) + t * lower * unit;
            pt.setY(waist.y() - h * unit);
            return pt;
        };
        Mesh cloth, hem, piping, inner;
        panels(cloth, inner, hem, piping, true, panel);
        finish(cloth, "Coat", white, 2);
        finish(inner, "TrainLining", blue, 2);
        finish(hem, "Hem", blue, 1.5f);
        finish(piping, "Piping", gold, 1);
    }
    // Measure the foot on the character. A continuous last rounds off the toes
    // and keeps the welt level instead of inheriting individual toe contours.
    static QColor mix(QColor a, QColor b, float t) {
        return QColor::fromRgbF(std::lerp(a.redF(), b.redF(), t), std::lerp(a.greenF(), b.greenF(), t),
                                std::lerp(a.blueF(), b.blueF(), t));
    }
    void shoes(QColor fabric, QColor gold, QColor leather) {
        Mesh vamps, welt, soles;
        struct Section {
            float height, halfWidth, back, toe;
            // How much of the heel this level rides on, and whether it is the ground.
            float raised = 0;
            bool ground = false;
        };
        auto climb = [](float from, float to, float z) {
            const float t = std::clamp((z - from) / (to - from), 0.f, 1.f);
            return t * t * (3 - 2 * t);
        };
        // A block heel, and an arch that comes down to the ball of the foot.
        auto level = [&](const Section &s, float z) {
            if (!hooded)
                return s.height;
            if (s.ground)
                return .19f * climb(.27f, .285f, z) * (1 - climb(.36f, .52f, z));
            return s.height + s.raised * .13f * (1 - climb(.26f, .50f, z));
        };
        for (int side : {-1, 1}) {
            V lo(10, 10, 10), hi = -lo;
            const auto &patches = bodyPatches();
            for (int k = 0; k < patches.size(); ++k) {
                const auto &q = patches.at(k);
                if (q.zone != Zone::Leg || q.row < 16)
                    continue;
                for (int f = k * 4; f < k * 4 + 4; ++f)
                    for (int id : body.faces.at(f)) {
                        V pt = body.points.at(id);
                        if (side * pt.x() <= 0)
                            continue;
                        for (int i = 0; i < 3; ++i) {
                            lo[i] = std::min(lo[i], pt[i]);
                            hi[i] = std::max(hi[i], pt[i]);
                        }
                    }
            }
            const float center = (lo.x() + hi.x()) / 2, width = (hi.x() - lo.x()) / 2 + 11 * unit;
            const float heel = lo.z() - 11 * unit, length = hi.z() + 18 * unit - heel;
            auto layer = [&](Mesh &m, std::initializer_list<Section> shape) {
                const int n = hooded ? 128 : 48;
                const int base = m.points.size();
                for (const auto &slice : shape) {
                    const float start = heel + slice.back * length, end = heel + slice.toe * length;
                    const int ring = m.points.size();
                    for (int j = 0; j < n; ++j) {
                        const float a = 2 * pi * j / n;
                        const float z = std::cos(a);
                        const float x = std::sin(a) * (1 + .32f * z * z + .085f * z);
                        const float reach = std::lerp(slice.back, slice.toe, .5f * (z + 1));
                        m.points << V(center + x * slice.halfWidth * width, level(slice, reach) * hi.y(),
                                      std::lerp(start, end, .5f * (z + 1)));
                        if (ring > base) {
                            const int i = ring + j, next = ring + (j + 1) % n;
                            quad(m, i - n, next - n, next, i);
                        }
                    }
                }
                const int last = m.points.size() - n;
                for (const int ring : {base, last}) {
                    int pole = m.points.size();
                    m.points << .5f * (m.points[ring] + m.points[ring + n / 2]);
                    for (int j = 0; j < n; ++j) {
                        int a = ring + j, b = ring + (j + 1) % n;
                        if (ring == base)
                            std::swap(a, b);
                        m.faces.append({pole, a, b});
                    }
                }
            };
            layer(soles,
                  {{0, .96f, .018f, .982f, 0, true}, {.03f, 1, 0, 1, 1.35f}, {.105f, 1, 0, 1, 1}});
            layer(welt, {{.10f, 1.01f, -.004f, 1.004f, 1}, {.14f, 1.01f, -.004f, 1.004f, 1}});
            layer(vamps, {{.136f, .998f, .003f, .998f, 1},
                          {.20f, .99f, .006f, .99f, .9f},
                          {.30f, .955f, .008f, .96f, .7f},
                          {.37f, .92f, .015f, .90f, .5f},
                          {.445f, .87f, .02f, .775f, .3f},
                          {.56f, .825f, .03f, .63f},
                          {.745f, .81f, .038f, .505f},
                          {.88f, .85f, .042f, .46f},
                          {.97f, .73f, .08f, .42f}});
        }
        finish(vamps, "Vamps", fabric);
        finish(welt, "SoleTrim", gold);
        finish(soles, "Outsoles", leather);
    }
    // Intersect a polyline on the fitted garment with a vertical plane. Sample
    // every half column/row so the trim follows the subdivided fabric.
    static V sectionAtX(float x, int count, auto point) {
        V a = point(0.f);
        for (int k = 1; k <= count; ++k) {
            V b = point(k * .5f);
            if (x >= std::min(a.x(), b.x()) && x <= std::max(a.x(), b.x()) && a.x() != b.x())
                return a + (b - a) * ((x - a.x()) / (b.x() - a.x()));
            a = b;
        }
        return a;
    }
    // Pattern columns spread over the chest and converge at the neck.
    V chestPoint(float x, float row, float lift, bool back = false) const {
        const float axis = back ? 16.f : 0.f;
        const float dir = (x < 0) != back ? -1.f : 1.f;
        // The armhole begins at column five. Stay on the torso side of that edge.
        return sectionAtX(
            x, 10, [&](float col) { return onChest(axis + dir * std::min(col, 4.999f), row, lift); });
    }
    // A path through its corners, with the same number of steps on each span.
    static V along(std::initializer_list<V> corners, float t) {
        const int spans = int(corners.size()) - 1;
        const int i = std::min(int(t * spans), spans - 1);
        const V *k = corners.begin() + i;
        return k[0] + (k[1] - k[0]) * (t * spans - i);
    }
    // Pattern row at a height of the 1.8 m body, on the breastbone or on the spine.
    float rowAt(float height, bool back = false) const {
        const float y = place({0, height, 0}).y();
        float low = 5.2f, high = 18.6f;
        for (int i = 0; i < 18; ++i) {
            const float mid = .5f * (low + high);
            (onChest(back ? 16.f : 0.f, mid, 0).y() < y ? low : high) = mid;
        }
        return low;
    }
    // The brooch holds the lapel. The hooded mantle wears it on the chest, below the collar.
    float pinRow() const { return hooded ? rowAt(1428) : 13.65f; }
    V pin(float lift) const {
        return hooded ? chestPoint(76 * unit, pinRow(), lift) : onChest(2.3f, 13.65f, lift);
    }
    // The seams of the hooded tunic break at the ribs, on the chest and on the back.
    void tunicSeams(Mesh &seams) const {
        for (const bool back : {false, true})
            for (const float sign : {-1.f, 1.f})
                surface(seams, 1, tunicSteps, false, [&](float u, float v) {
                    const V q = back       ? along({{57, 1182, 0},
                                                    {54, 1236, 0},
                                                    {62, 1350, 0},
                                                    {89, 1398, 0},
                                                    {89, 1470, 0},
                                                    {104, 1500, 0}},
                                                   v)
                                : sign < 0 ? along({{40, 1200, 0},
                                                    {42, 1240, 0},
                                                    {42, 1276, 0},
                                                    {46, 1342, 0},
                                                    {80, 1378, 0},
                                                    {112, 1412, 0}},
                                                   v)
                                           : along({{68, 1182, 0},
                                                    {76, 1256, 0},
                                                    {80, 1346, 0},
                                                    {80, 1390, 0},
                                                    {80, 1420, 0},
                                                    {80, 1446, 0}},
                                                   v);
                    return chestPoint(sign * (q.x() + (u - .5f) * 4.2f) * unit, rowAt(q.y(), back),
                                      ease + 2, back);
                });
    }
    void crossover(Mesh &lapels, Mesh &seams) const {
        // One continuous strip with a shared mitre under the optional pin.
        // Keep the lower end inside the sash so the strap crosses in front.
        constexpr float sash = 5.72f;
        const float hem = p["belt"].toBool() ? sash : 2.12f;
        const float lift = ease + 6;
        const auto waist = onChest(-1.85f, hem, lift);
        const auto fastening = pin(lift);
        const float clasp = pinRow();
        const auto neck = onChest(-2.8f, 18.65f, lift);
        auto stripe = [&](float u, float v, float rise) {
            const bool top = v > 2.f / 3;
            const float t = top ? 3 * v - 2 : 1.5f * v;
            const float joint = clasp + .24f * u;
            const float row = top ? std::lerp(joint, 18.65f, t) : std::lerp(hem, joint, t);
            auto y = [&](float r) { return onChest(0, r, 0).y(); };
            const float a = y(top ? joint : hem), b = y(top ? 18.65f : joint);
            const float f = b > a ? (y(row) - a) / (b - a) : t;
            const float x =
                top ? std::lerp(fastening.x(), neck.x(), f) : std::lerp(waist.x(), fastening.x(), f);
            const float half = top ? std::lerp(13.f, 16.f, f) : std::lerp(11.f, 13.f, f);
            return chestPoint(x + u * half * unit, row, lift) + V(0, 0, rise * unit);
        };
        surface(lapels, 4, 96, false, [&](float u, float v) { return stripe(2 * u - 1, v, 0); });
        for (float edge : {-1.f, .73f})
            surface(seams, 1, 96, false,
                    [&](float u, float v) { return stripe(edge + .27f * u, v, 1.5f); });

        if (hooded)
            return tunicSeams(seams);
        // Each dart runs from the sash over the shoulder and back down to the sash.
        constexpr int sideSteps = 64, capSteps = 16, steps = 2 * sideSteps + capSteps;
        const float front = onChest(3.95f, 16, ease + 2).x();
        const float rear = onChest(12.05f, 16, ease + 2).x();
        for (float sign : {-1.f, 1.f})
            surface(seams, 1, steps, false, [&](float u, float v) {
                const int s = qRound(v * steps);
                const float offset = (u - .5f) * 4.4f * unit;
                if (s > sideSteps && s < sideSteps + capSteps) {
                    // Span the shoulder at the same width as the ends of the darts.
                    const float t = float(s - sideSteps) / capSteps;
                    const float col = sign * std::lerp(3.95f, 12.05f, t);
                    const float x = sign * std::lerp(front, rear, t) + offset;
                    return sectionAtX(x, 6, [&](float r) { return onChest(col, 16 + r, ease + 2); });
                }
                const bool back = s > sideSteps;
                const float axis = back ? 16.f : 0.f;
                const float base = std::abs(onChest(axis + 3.15f, sash, ease + 2).x());
                const float low = onChest(axis, sash, 0).y(), high = onChest(axis, 16, 0).y();
                const float row = std::lerp(hem, 16.f, float(back ? steps - s : s) / sideSteps);
                const float t =
                    std::max(0.f, (onChest(axis, row, 0).y() - low) / std::max(unit, high - low));
                const float center = std::lerp(base, back ? rear : front, t * t);
                const float limit = std::abs(onChest(axis + 4.35f, row, ease + 2).x());
                return chestPoint(sign * std::min(center, limit) + offset, row, ease + 2, back);
            });
    }
    void highCollar(QColor fabric, QColor leather, QColor gold) {
        Mesh collar, neck, edge;
        // Raised open collar with an inset dark underlayer.
        auto rim = [&](float u, float v, float lift) {
            float a = .52f + u * (2 * pi - 1.04f);
            auto base = onChest(16 * a / pi, hooded ? 17.9f : 18.55f, ease + (hooded ? 4 : 8));
            auto upper = onChest(0, 19.6f, 0);
            V top = V((86 + ease) * std::sin(a), upper.y() / unit + 31, (76 + ease) * std::cos(a) - 6) *
                    unit;
            return (1 - v) * base + v * top + lift * unit * V(std::sin(a), 0, std::cos(a));
        };
        surface(collar, 64, 6, false, [&](float u, float v) { return rim(u, v, 0); });
        surface(edge, 64, 1, false, [&](float u, float v) { return rim(u, .94f + .06f * v, 2); });
        for (float start : {0.f, .989f})
            surface(edge, 1, 6, false, [&](float u, float v) { return rim(start + .011f * u, v, 2); });
        surface(neck, 64, 5, true, [&](float u, float v) {
            return onChest(32 * u, 18.3f + 1.45f * v, ease + 3) + unit * V(0, 25 * v, 0);
        });
        finish(collar, "HighCollar", fabric, 4);
        finish(neck, "Neckline", leather, 2);
        finish(edge, "CollarTrim", gold, 1);
    }
    void waistband(QColor blue, QColor leather, QColor gold, QColor silver) {
        Mesh sash, strap, buckle, tails, ends;
        auto belt = [&](float u, float v, float lift) {
            return onChest(u * 32, 4.15f + .65f * std::sin(2 * pi * u) + .65f * v, ease + 21 + lift);
        };
        surface(sash, 96, 12, true, [&](float u, float v) {
            // The lower edge of the hooded sash stands clear of the gathers of the train.
            const float clear = hooded ? 9 * (1 - v) * (1 - v) : 0;
            return onChest(u * 32, 3.87f + 2.2f * v,
                           ease + 12 + clear + 2 * std::sin(13 * v + 2 * pi * u));
        });
        surface(strap, 96, 3, true, [&](float u, float v) { return belt(u, v, 0); });
        surface(buckle, hooded ? 6 : 16, 1, true, [&](float u, float v) {
            float a = 2 * pi * u + (hooded ? pi / 2 : 0);
            float col = 1.41f + (1.2f + .20f * v) * std::sin(a);
            return belt(col / 32, .5f - (.59f + .22f * v) * std::cos(a), 5);
        });
        for (int k = 0; k < 2; k++) {
            auto ribbon = [&](float u, float v, float lift) {
                float t = 1 - v;
                if (hooded && p["coat"].toBool()) {
                    const float point = 20 * (1 - std::abs(2 * u - 1));
                    const float drop = 14 + t * (128 + 46 * k + point);
                    return skirtAt(.30f + .19f * k + (.12f + .03f * t) * u + .05f * k * t, drop,
                                   (panelTrain(p) ? 27 : 11) + 5 * k + lift);
                }
                // Tuck the sewn end under the leather, clear of the buckle.
                float inset = 7 * std::clamp(1.5f - 5 * t, 0.f, 1.f);
                V top = onChest(1.6f + k * .97f + .8f * u, 4.4f, ease + 18 - inset);
                return top + unit * V((k ? 29 : -8) * t,
                                      -t * (136 + 44 * k + 22 * (1 - std::abs(2 * u - 1))),
                                      lift + t * (70 - 6 * k));
            };
            surface(tails, 4, 10, false, [&](float u, float v) { return ribbon(u, v, 0); });
            surface(ends, 4, 1, false, [&](float u, float v) { return ribbon(u, .06f * v, 2); });
        }
        finish(sash, "Sash", blue, 3);
        finish(strap, "Belt", leather, 4);
        finish(buckle, "BuckleTrim", silver, 2);
        finish(tails, "Ribbons", blue, 2);
        finish(ends, "RibbonTrim", gold, 1);
    }
    void shinGems(Mesh &silverwork, Mesh &crystals) {
        // Locate the shin crests from the actual boot fronts, not fixed world heights.
        const auto boots = std::ranges::find(parts, "Wear.Boots", &Mesh::name);
        require(boots != parts.end(), "Faltan las botas del conjunto");
        const float crest = .34f * onChest(0, 0, 0).y();
        for (int side : {-1, 1}) {
            V center;
            float best = 1e9f;
            for (const V &pt : boots->points) {
                if (pt.x() * side <= 0)
                    continue;
                float cost = std::abs(pt.y() - crest) - pt.z();
                if (cost < best) {
                    center = pt;
                    best = cost;
                }
            }
            oval(silverwork, center + unit * V(0, 0, 4), {17, 44, 8}, 4);
            oval(crystals, center + unit * V(0, 0, 11), {11, 32, 9}, 4);
        }
    }
    void limbSeams(QColor gold) {
        for (bool sleeve : {true, false}) {
            if (sleeve ? hooded : !p["boots"].toBool())
                continue;
            Mesh thread;
            for (const auto &path : seamPaths(body, p, sleeve)) {
                const int start = thread.points.size();
                for (int j = 0; j < path.size(); ++j) {
                    const int id = path[j];
                    const V normal = body.normals[id];
                    const V axis = body.points[path[std::min(j + 1, int(path.size()) - 1)]] -
                                   body.points[path[std::max(j - 1, 0)]];
                    const float width = sleeve ? std::min(2.25f, .4f + .95f * j) : 1.45f;
                    const V across = V::crossProduct(normal, axis).normalized() * unit * width;
                    const V pt = body.points[id] + normal * unit * (sleeve ? ease + 2.5f : 16);
                    const int i = start + 2 * j;
                    thread.points << pt - across << pt + across;
                    if (j)
                        quad(thread, i - 2, i - 1, i + 1, i);
                }
            }
            finish(thread, sleeve ? "SleeveTrim" : "ShinTrim", gold, 1);
        }
    }
    Limb limb(Zone zone, int side) const {
        const bool arm = zone == Zone::Arm;
        Limb result;
        auto joint = [&](float t) {
            return place({side * ((female ? 160 : 190) + .755f * t), 1450 - .656f * t, 0});
        };
        result.origin = arm ? joint(0) : V();
        result.axis = arm ? (joint(542) - joint(0)).normalized() : V(0, 1, 0);
        result.front = V(0, 0, 1);
        result.outer = arm ? V(side * -result.axis.y(), side * result.axis.x(), 0) : V(side, 0, 0);
        // Collect the half rows of the subdivided limb, as whole rings of points.
        const auto &patches = bodyPatches();
        QMap<int, std::array<int, 48>> rings;
        int start = 0;
        for (int k = 0; k < patches.size(); ++k) {
            const auto &q = patches.at(k);
            if (q.zone != zone || q.row > (arm ? 15 : 17))
                continue;
            if (k == 0 || patches.at(k - 1).zone != zone || patches.at(k - 1).row != q.row)
                start = k;
            const bool left = body.points[body.faces[4 * k].first()].x() > 0;
            if (left != (side > 0))
                continue;
            for (int child = 0; child < 4; ++child)
                for (int corner = 0; corner < 4; ++corner) {
                    int u = int(child == 1 || child == 2) + int(corner == 1 || corner == 2);
                    int v = int(child >= 2) + int(corner >= 2);
                    if (left != arm)
                        std::swap(u, v);
                    rings[2 * q.row + v][(2 * (k - start) + u) % 48] = body.faces[4 * k + child][corner];
                }
        }
        const auto rows = rings.values();
        auto reach = [&](int id) { return V::dotProduct(body.points[id] - result.origin, result.axis); };
        float low = 1e9f, high = -1e9f;
        for (const auto &ring : rows) {
            float mean = 0;
            for (int id : ring)
                mean += reach(id) / 48;
            low = std::min(low, mean);
            high = std::max(high, mean);
        }
        constexpr int sections = 64;
        result.from = low;
        result.step = (high - low) / (sections - 1);
        for (int s = 0; s < sections; ++s) {
            const float level = low + s * result.step;
            std::array<V, 48> cut;
            V centre;
            for (int c = 0; c < 48; ++c) {
                V p = body.points[rows.first()[c]];
                float best = std::abs(reach(rows.first()[c]) - level);
                for (int r = 0; r + 1 < rows.size(); ++r) {
                    const int a = rows[r][c], b = rows[r + 1][c];
                    const float da = reach(a) - level, db = reach(b) - level;
                    if (da * db <= 0 && da != db) {
                        p = body.points[a] + (body.points[b] - body.points[a]) * (da / (da - db));
                        break;
                    }
                    if (std::abs(db) < best) {
                        best = std::abs(db);
                        p = body.points[b];
                    }
                }
                cut[c] = p;
                centre += p / 48;
            }
            QList<std::pair<float, float>> polar;
            for (const V &p : cut) {
                const float x = V::dotProduct(p - centre, result.front),
                            y = V::dotProduct(p - centre, result.outer);
                polar.append({std::atan2(y, x) + (std::atan2(y, x) < 0 ? 2 * pi : 0), std::hypot(x, y)});
            }
            std::ranges::sort(polar);
            std::array<float, Limb::turns> radius;
            for (int j = 0; j < Limb::turns; ++j) {
                const float angle = 2 * pi * j / Limb::turns;
                int i = 0;
                while (i < polar.size() && polar[i].first < angle)
                    ++i;
                auto a = polar[(i + polar.size() - 1) % polar.size()], b = polar[i % polar.size()];
                if (i == 0)
                    a.first -= 2 * pi;
                if (i == polar.size())
                    b.first += 2 * pi;
                radius[j] = std::lerp(
                    a.second, b.second,
                    std::clamp((angle - a.first) / std::max(1e-5f, b.first - a.first), 0.f, 1.f));
            }
            result.centre << centre;
            result.radius << radius;
        }
        return result;
    }
    // Turn the faces added since first away from the middle of the limb or of the head.
    static void faceOut(Mesh &m, int first, auto middle) {
        float sum = 0;
        for (int i = first; i < m.faces.size(); ++i) {
            const auto &f = m.faces.at(i);
            const V a = m.points[f[0]], n = V::crossProduct(m.points[f[1]] - a, m.points[f[2]] - a);
            sum += V::dotProduct(n, a - middle(a));
        }
        if (sum < 0)
            for (int i = first; i < m.faces.size(); ++i)
                std::reverse(m.faces[i].begin(), m.faces[i].end());
    }
    // Leather bracers with a high point on the outer side and a notch over the sleeve seam.
    void vambraces(QColor leather, QColor gold, QColor silver) {
        Mesh plates, edges, bands;
        for (int side : {-1, 1}) {
            const auto arm = limb(Zone::Arm, side);
            const float fore =
                            (place({side * 599.f, 1094, 0}) - place({side * 419.f, 1251, 0})).length() /
                            239,
                        elbow = (place({side * 419.f, 1251, 0}) - arm.origin).length();
            auto away = [&](float a) { return std::abs(std::remainder(a - pi / 2, 2 * pi)); };
            auto top = [&](float a) {
                const float b = away(a), notch = pi / 2 + .12f;
                return b < notch ? std::lerp(26.f, 92.f, b / notch)
                                 : std::lerp(92.f, 66.f, (b - notch) / (pi - notch));
            };
            auto shell = [&](float a, float t, float lift) {
                const float slim = std::lerp(ease + 7.5f, 6.f, std::clamp((t - 120) / 100, 0.f, 1.f));
                return arm.at(a, elbow + t * fore, (slim + lift) * unit);
            };
            auto middle = [&](V p) {
                return arm.origin + arm.axis * V::dotProduct(p - arm.origin, arm.axis);
            };
            auto add = [&](Mesh &m, int nx, int ny, bool wrap, auto at) {
                const int first = m.faces.size();
                surface(m, nx, ny, wrap, at);
                faceOut(m, first, middle);
            };
            add(plates, 48, 12, true, [&](float u, float v) {
                return shell(2 * pi * u, std::lerp(top(2 * pi * u), 231.f, v), 0);
            });
            add(edges, 48, 1, true,
                [&](float u, float v) { return shell(2 * pi * u, top(2 * pi * u) + 6 * v - 1, 1.6f); });
            add(edges, 1, 14, false, [&](float u, float v) {
                const float t = std::lerp(94.f, 200.f, v);
                return shell(-.12f + .22f * v + (u - .5f) * .085f, t, 1.4f);
            });
            add(bands, 48, 1, true, [&](float u, float v) {
                return shell(2 * pi * u, std::lerp(160.f, 212.f, away(2 * pi * u) / pi) + 6.5f * v, 2);
            });
        }
        finish(plates, "Vambraces", leather, 2.5f);
        finish(edges, "VambraceTrim", gold, 1);
        finish(bands, "WristTrim", silver, 1.5f);
    }
    // Knee guards of four plates each. They meet in ridges over the shin and the calf.
    void kneeGuards(QColor silver) {
        Mesh plates;
        const float tall = place({0, 465, 0}).y() / 465;
        auto path = [](std::initializer_list<std::pair<float, float>> knots, float x) {
            auto b = knots.begin(), a = b++;
            while (b + 1 != knots.end() && x > b->first)
                a = b++;
            return std::lerp(a->second, b->second,
                             std::clamp((x - a->first) / (b->first - a->first), 0.f, 1.f));
        };
        for (int side : {-1, 1}) {
            const auto leg = limb(Zone::Leg, side);
            auto middle = [&](V p) {
                const int i =
                    std::clamp(int((p.y() - leg.from) / leg.step), 0, int(leg.centre.size()) - 1);
                return leg.centre.at(i);
            };
            for (float half : {-1.f, 1.f}) {
                int first = plates.faces.size();
                surface(plates, 22, 6, false, [&](float u, float v) {
                    const float a = pi * u;
                    const float top =
                        path({{0, 424}, {.72f, 484}, {1.5f, 452}, {2.35f, 458}, {pi, 428}}, a);
                    const float low =
                        path({{0, 404}, {.95f, 352}, {1.6f, 344}, {2.35f, 350}, {pi, 316}}, a);
                    const float ridge =
                        11 * std::max(0.f, 1 - a / .72f) + 6 * std::max(0.f, 1 - (pi - a) / .8f);
                    return leg.at(half * a, std::lerp(low, top, v) * tall, (15 + ridge + 3 * v) * unit);
                });
                faceOut(plates, first, middle);
                first = plates.faces.size();
                surface(plates, 8, 8, false, [&](float u, float v) {
                    const float a = .70f * u;
                    const float top = std::lerp(552.f, 486.f, u), low = std::lerp(428.f, 484.f, u);
                    return leg.at(half * a, std::lerp(low, top, v) * tall,
                                  (16 + 13 * (1 - u) + 3 * v) * unit);
                });
                faceOut(plates, first, middle);
            }
        }
        finish(plates, "KneePlates", silver, 3);
    }
    // Sleeve seams that break at the biceps and at the elbow.
    void sleeveSeams(QColor gold) {
        Mesh thread;
        for (int side : {-1, 1}) {
            const auto arm = limb(Zone::Arm, side);
            const float reach = (place({side * 419.f, 1251, 0}) - arm.origin).length() / 303;
            surface(thread, 1, 48, false, [&](float u, float v) {
                const V q = along({{-.62f, 62, 0},
                                   {-.60f, 116, 0},
                                   {-.28f, 166, 0},
                                   {-.30f, 244, 0},
                                   {-.10f, 300, 0},
                                   {-.13f, 322, 0},
                                   {.06f, 352, 0},
                                   {-.04f, 398, 0}},
                                  v);
                // About four millimetres around a sleeve of this size.
                return arm.at(q.x() + side * (u - .5f) * .09f, q.y() * reach, (ease + 2.5f) * unit);
            });
        }
        finish(thread, "SleeveTrim", gold, 1);
    }
    // It hangs from the shoulders, under the hood.
    void cape(QColor fabric, QColor blue, QColor gold) {
        const CapeCut cut(anatomy);
        std::array<Mesh, 4> parts_;
        for (const auto &g : capePattern())
            surface(parts_[g.part], g.nx, g.ny, false, [&](float u, float v) {
                const auto [across, down] = g.at(cut, u, v);
                return cut.at(across, down, g.lift);
            });
        finish(parts_[CapePatch::Cloth], "Cape", fabric, 2);
        finish(parts_[CapePatch::Lining], "CapeLining", blue, 1.5f);
        finish(parts_[CapePatch::Hem], "CapeHem", blue, 1.5f);
        finish(parts_[CapePatch::Trim], "CapeTrim", gold, 1);
    }
    // The hood with its lining and band, and the cloth that gathers around the collar.
    void hoodPieces(QColor fabric, QColor blue, QColor gold) {
        Mesh cloth, lining, band, edge, cowl;
        const bool down = !hoodUp(p);
        const Hood hood(anatomy, down);
        surface(cloth, 72, 56, false, [&](float u, float v) { return hood.at(u, v, 0); });
        surface(lining, 72, 40, false, [&](float u, float v) {
            // Worn down, the hood closes to a point beside the collar.
            const float end = down ? std::min(1.f, 5 * (1 - std::abs(2 * u - 1))) : 1;
            return hood.at(u, .004f + .99f * v, -4.5f * end);
        });
        // The band narrows from the brow to the cheek. Only its cord goes on to the throat.
        surface(band, 56, 3, false, [&](float u, float v) {
            const float s = .13f + .74f * u;
            return hood.at(s, .008f + Hood::band(s) * v, 1.6f);
        });
        surface(edge, 72, 1, false,
                [&](float u, float v) { return hood.at(u, .018f * v - .002f, 2.8f); });
        surface(edge, 56, 1, false, [&](float u, float v) {
            const float s = .13f + .74f * u;
            return hood.at(s, Hood::band(s) + .018f * v, 2.8f);
        });
        const V middle = place(down ? V(0, 1480, -150) : V(0, 1640, -20));
        for (Mesh *m : {&cloth, &lining, &band, &edge})
            faceOut(*m, 0,
                    [&](V at) { return down ? V(.8f * at.x(), middle.y(), middle.z()) : middle; });
        // It leaves from under the lapel, goes around the back of the neck and runs down to
        // the brooch. Columns and rows are about as far apart, so they serve as a plane.
        const float clasp = pinRow();
        auto route = [&](float t) {
            constexpr float turn = .74f;
            if (t < turn)
                return V(std::lerp(28.3f, 5.f, t / turn), 18, 0);
            const float k = (t - turn) / (1 - turn);
            return V(std::lerp(5.f, 3.1f, k), std::lerp(18.f, clasp + 1.4f, k), 0);
        };
        surface(cowl, 120, 18, false, [&](float u, float v) {
            const V at = route(u),
                    step =
                        (route(std::min(1.f, u + .02f)) - route(std::max(0.f, u - .02f))).normalized();
            const float full = std::min({1.f, 4 * u + .35f, 1.7f * (1 - u) + .34f});
            const float across = (v - .5f) * 2.5f * full;
            // Two soft rolls that twist slowly around the neck.
            const float wave = .5f - .5f * std::cos(2 * pi * (2 * v + .4f * u));
            const float edge = std::pow(std::max(0.f, std::sin(pi * v)), .6f);
            const float roll = edge * (5 + 10 * wave) * std::min(1.f, full + .2f);
            return onChest(at.x() - step.y() * across, at.y() + step.x() * across * -1, ease + 2 + roll);
        });
        faceOut(cowl, 0, [&](V p) { return V(0, p.y(), 0); });
        finish(cloth, "Hood", fabric, 2.5f);
        finish(lining, "HoodLining", blue, 1);
        finish(band, "HoodBand", blue, 1);
        finish(edge, "HoodTrim", gold, 7.2f);
        finish(cowl, "HoodCowl", fabric, 2.5f);
    }
    // The dark shirt shows between the lapel and the edge of the tunic, down to the brooch.
    void undershirt(QColor leather, QColor blue, QColor gold) {
        Mesh shirt, edge, inner;
        const float lift = ease + 4;
        auto border = [&](float t, bool left) {
            const float high = onChest(left ? -2.5f : 1.25f, 18.75f, lift).x();
            const float low = pin(lift).x() + (left ? -8 : 4) * unit;
            return V(std::lerp(high, low, t), std::lerp(18.75f, pinRow() + .1f, t), 0);
        };
        surface(shirt, 10, 30, false, [&](float u, float v) {
            const V a = border(1 - v, true), b = border(1 - v, false);
            return chestPoint(std::lerp(a.x(), b.x(), u), a.y(), lift);
        });
        surface(edge, 1, 30, false, [&](float u, float v) {
            const V b = border(1 - v, false);
            return chestPoint(b.x() + 5 * unit * u, b.y(), lift + 1.5f);
        });
        auto rim = [&](float u, float v) {
            const float a = .53f + u * (2 * pi - 1.06f);
            const V base = onChest(16 * a / pi, 18.6f, ease + 3.5f), upper = onChest(0, 19.6f, 0);
            const V top = V((81.5f + ease) * std::sin(a), upper.y() / unit + 30,
                            (71.5f + ease) * std::cos(a) - 6) *
                          unit;
            return (1 - v) * base + v * top;
        };
        surface(inner, 64, 4, false, rim);
        finish(shirt, "Undershirt", leather, 1);
        finish(edge, "TunicTrim", gold, 1);
        finish(inner, "CollarLining", blue, 1);
    }
    // A cut stone or its setting, laid on the cloth.
    void badge(Mesh &m, V center, V normal, V size) const {
        const int first = m.points.size();
        const V across = V::crossProduct(V(0, 1, 0), normal).normalized(),
                up = V::crossProduct(normal, across);
        for (int j = 0; j < 4; ++j) {
            const float a = 2 * pi * j / 4;
            m.points << center + unit * (across * std::sin(a) * size.x() + up * std::cos(a) * size.y());
        }
        m.points << center + unit * size.z() * normal << center - unit * size.z() * 1.6f * normal;
        for (int j = 0; j < 4; ++j) {
            const int a = first + j, b = first + (j + 1) % 4;
            m.faces.append({b, a, first + 4});
            m.faces.append({a, b, first + 5});
        }
    }
    void hoodedMantle(QColor fabric, QColor blue, QColor leather, QColor gold, QColor gem) {
        const QColor silver("#d3cfde");
        Mesh seams, lapels, silverwork, crystals, bezels;
        if (p["coat"].toBool())
            train(fabric, blue, gold);
        limbSeams(gold);
        sleeveSeams(gold);
        crossover(lapels, seams);
        if (p["collar"].toBool()) {
            highCollar(fabric, leather, gold);
            undershirt(leather, blue, gold);
        }
        if (p["hood"].toBool())
            hoodPieces(fabric, blue, gold);
        if (p["belt"].toBool())
            waistband(blue, leather, gold, silver);
        if (p["bracers"].toBool())
            vambraces(leather, gold, silver);
        if (p["boots"].toBool()) {
            kneeGuards(silver);
            shinGems(bezels, crystals);
        }
        if (p["brooch"].toBool()) {
            const float scale = p["jewel"].toInt() * .01f;
            const V center = pin(ease + 14), normal = (pin(ease + 34) - center).normalized();
            badge(silverwork, center, normal, V(33, 58, 9) * scale);
            badge(bezels, center + unit * scale * 6 * normal, normal, V(25, 46, 8) * scale);
            badge(crystals, center + unit * scale * 9 * normal, normal, V(19, 37, 13) * scale);
        }
        finish(lapels, "Lapels", blue, 2);
        finish(seams, "Braid", gold, 1);
        finish(silverwork, "Settings", silver);
        finish(bezels, "BezelTrim", gold);
        finish(crystals, "Jewels", gem);
    }
    void aurora(QColor fabric, QColor blue, QColor leather, QColor gold, QColor gem) {
        const QColor silver("#bdbbcf");
        Mesh seams, lapels, silverwork, crystals;
        if (p["coat"].toBool())
            train(fabric, blue, gold);
        limbSeams(gold);
        crossover(lapels, seams);
        if (p["collar"].toBool()) {
            highCollar(fabric, leather, gold);
            // Three folds sweep from the sternum, across the right shoulder to the back.
            Mesh mantle, shadows;
            float span = std::abs(onChest(-8, 16.2f, 0).x()) / unit;
            V front = onChest(-.59f, 13.1f, ease + 14);
            V back = onChest(17, 13.05f, ease + 12);
            for (int k = 0; k < 3; k++) {
                auto drape = [&](float u, float v, float inset) {
                    // Each ridge projects past the layer beneath. The straight
                    // front spans meet at a point, the side wraps around the arm.
                    float a = pi * u, fan = .055f + .945f * std::sin(a);
                    float fold = k + 1.14f * v, ridge = std::abs(2 * v - 1);
                    V axis = front * (1 - u) + back * u;
                    float across = span + 44 + 40 * fold + 13 * ridge;
                    float y = 103 - 49 * fold + 9 * ridge;
                    float depth = 113 + 7 * fold + 17 * ridge;
                    V pleat(-across + inset, y - inset, (depth - inset) * std::cos(a));
                    return axis + unit * fan * pleat;
                };
                // Close the top fold towards the collar so the shoulder stays
                // covered even when the arm swings forward.
                if (k == 0)
                    surface(mantle, 36, 8, false, [&](float u, float v) {
                        const V in = (1 - u) * front + u * back + unit * std::sin(pi * u) * V(-52, 92, 0);
                        return (1 - v) * in + v * drape(u, 0, 0);
                    });
                surface(mantle, 36, 6, false, [&](float u, float v) { return drape(u, v, 0); });
                surface(shadows, 36, 5, false,
                        [&](float u, float v) { return drape(u, .03f + 1.06f * v, 6); });
            }
            finish(mantle, "ShoulderMantle", fabric, 3);
            finish(shadows, "ShoulderLining", blue, 3);
        }
        if (p["belt"].toBool()) {
            waistband(blue, leather, gold, silver);
        }
        if (p["brooch"].toBool()) {
            float scale = p["jewel"].toInt() * .01f;
            auto center = onChest(2.3f, 13.65f, ease + 17);
            oval(silverwork, center, V(34, 55, 15) * scale, 4);
            oval(crystals, center + unit * scale * V(0, 0, 13), V(18, 36, 15) * scale, 4);
        }
        if (p["boots"].toBool()) {
            shinGems(silverwork, crystals);
        }
        finish(lapels, "Lapels", blue, 2);
        finish(seams, "Braid", gold, 1);
        finish(silverwork, "Settings", silver);
        finish(crystals, "Jewels", gem);
    }
    void make() {
        QColor fabric(p["fabric"].toString()), lining(p["lining"].toString()),
            leather(p["leather"].toString()), gold(p["metal"].toString()), gem(p["stone"].toString());
        const bool white = auroraCut(p);
        fit("Trousers", leather.darker(130), 6);
        fit("Doublet", fabric, ease);
        fit("Cuffs", gold, ease + 4);
        if (p["boots"].toBool()) {
            fit("Boots", white ? fabric : leather, hooded ? 9 : 14);
            if (white)
                shoes(fabric, gold, hooded ? mix(fabric, lining, .16f) : leather);
            else
                fit("Soles", leather.darker(170), 19);
            if (!hooded)
                fit("BootTrim", white ? QColor("#c3bfd6") : gold, 18);
        }
        if (p["bracers"].toBool()) {
            fit("Bracers", leather, hooded ? 3.f : ease + (white ? 6.5f : 8.f));
            if (!hooded)
                fit("Brass", white ? QColor("#c3bfd6") : gold, ease + (white ? 9.5f : 12.f));
        }
        if (caped(p))
            cape(fabric, lining, gold);
        if (hooded)
            return hoodedMantle(fabric, lining, leather, gold, gem);
        if (p["hood"].toBool())
            hoodPieces(fabric, lining, gold);
        if (white)
            return aurora(fabric, lining, leather, gold, gem);
        if (p["coat"].toBool())
            coat(fabric, lining, gold);
        if (p["collar"].toBool()) {
            Mesh mantle, band;
            // Keep the shoulder edge above the arm opening. Dip to a V over the
            // sternum and down the spine, with a separate line of metal braid.
            auto wrap = [&](float u, float v, float lift) {
                float col = u * 32;
                float along = std::abs(std::remainder(col, 16.f));
                bool front = col < 8 || col > 24;
                float drop = front ? (academy ? 5.7f : 4.8f) : 6.5f;
                float edge = 16.4f - drop * std::max(0.f, 1 - along / 4.95f);
                return onChest(col, std::lerp(edge, 18.9f, v), ease + 11 + lift);
            };
            surface(mantle, 128, 14, true, [&](float u, float v) { return wrap(u, v, 0); });
            surface(band, 128, 2, true, [&](float u, float v) { return wrap(u, v * .07f, 3); });
            finish(mantle, "Mantle", lining, 4);
            finish(band, "MantleTrim", gold, 2);
            if (!academy) {
                fit("Shoulders", leather, ease + 9);
                fit("ShoulderTrim", gold, ease + 12);
            }
            fit("Collar", leather, ease + 14);
        }
        Mesh filigree, panels, metal, stones;
        for (int side : {-1, 1}) {
            auto lapel = [&](float u, float v, float lift) {
                float row = 4.25f + v * (p["collar"].toBool() ? 10.7f : 12.6f);
                float x = (academy ? .58f : 1.18f) + v * .46f + .28f * std::sin(5 * v);
                if (ranger)
                    x = 1.52f + side * (v - .5f) * 2.f;
                float offset = ease + 6 + lift;

                return onChest(side * x + u * (academy ? 1.f : .67f), row, offset);
            };
            surface(panels, 4, 36, false, [&](float u, float v) { return lapel(u - .5f, v, 0); });
            for (float k : {-.5f, .39f})
                surface(filigree, 1, 36, false,
                        [&](float u, float v) { return lapel(k + .11f * u, v, 3); });
        }
        if (p["belt"].toBool()) {
            Mesh belt;
            surface(belt, 64, 8, true,
                    [&](float u, float v) { return onChest(32 * u, 3.77f + 1.45f * v, ease + 19); });
            for (float k : {3.8f, 5.07f})
                surface(filigree, 64, 1, true,
                        [&](float u, float v) { return onChest(32 * u, k + .11f * v, ease + 23); });
            V center = onChest(0, 4.43f, ease + 28);
            oval(metal, center, {53, 46, 14}, 4);
            oval(stones, center + V(0, 0, 14 * unit), {27, 31, 10}, 4);
            finish(belt, "Belt", leather, 3);
        }
        if (p["brooch"].toBool()) {
            float scale = p["jewel"].toInt() * .01f;
            V center = onChest(0, 13.4f, ease + (p["collar"].toBool() ? 20 : 12));
            oval(metal, center, V(44, 54, 15) * scale, 4);
            oval(stones, center + V(0, 0, 15 * unit * scale), V(25, 36, 10) * scale, 4);
            for (int sign : {-1, 1})
                for (int j = 0; j < 3; j++) {
                    V anchor = center + V(sign * (39.f + 13 * j), 4 + 13 * j, -4 - j * 3) * unit * scale;
                    oval(metal, anchor, V(13, 23, 8) * scale, 4);
                }
        }
        for (float row : {6.2f, 7.5f, 8.8f, 10.1f})
            oval(metal, onChest(0, row, ease + 5), {7, 10, 6}, 4);
        // Geometric clasp and tails on the back seam.
        for (float sign : {-1.f, 1.f}) {
            surface(filigree, 2, 32, false, [&](float u, float v) {
                float x = sign * (.16f + 1.34f * std::sin(pi * v)) + .13f * (u - .5f);
                return onChest(16 + x, 4.9f + v * 7.4f, ease + 4);
            });
        }
        if (p["brooch"].toBool()) {
            auto pin = onChest(16, 13, ease + (p["collar"].toBool() ? 18 : 8));
            oval(metal, pin, {40, 61, 12}, 4);
            oval(stones, pin - V(0, 0, 18 * unit), {17, 32, 6}, 4);
        }
        finish(panels, "Lapels", lining, 2);
        finish(filigree, "Braid", gold, 1);
        finish(metal, "Settings", gold);
        finish(stones, "Jewels", gem);
    }
};
// Inlaid trims sit between the rings of the fitted shell. Interpolate the
// shell's actual influences, including its pose corrections and twist helpers.
Skin sampleSkin(const SurfaceSample &hit, const QList<int> &origins, const QList<Skin> &skin) {
    std::array<float, maxPalette> weights{};
    Skin result;
    float strongest = 0;
    for (int j = 0; j < 3; j++) {
        const Skin &s = skin[origins[hit.vertices[j]]];
        const float t = std::max(0.f, hit.weights[j]);
        for (int k = 0; k < 4; k++)
            weights[s.joints[k]] += t * s.weights[k];
        const float amount = t * s.shape.toVector3D().length();
        if (amount > strongest) {
            strongest = amount;
            result.shape.setW(s.shape.w());
        }
    }
    for (int j = 0; j < 3; j++) {
        const Skin &s = skin[origins[hit.vertices[j]]];
        if (s.shape.w() == result.shape.w()) {
            result.shape += QVector4D(s.shape.toVector3D() * hit.weights[j], 0);
            result.normalDelta += s.normalDelta * hit.weights[j];
        }
    }
    // Round cumulative weights so the four strongest influences sum to 255.
    float total = 0;
    std::array<float, 4> cumulative{};
    for (int k = 0; k < 4; ++k) {
        auto best = std::ranges::max_element(weights);
        result.joints[k] = quint8(best - weights.begin());
        total += *best;
        cumulative[k] = total;
        *best = 0;
    }
    int assigned = 0;
    for (int k = 0; k < 4; ++k) {
        const int next = qRound(255 * cumulative[k] / total);
        result.weights[k] = quint8(next - assigned);
        assigned = next;
    }
    return result;
}
} // namespace
void WardrobeBinding::bindTrims(const Scene &source, const Mesh &layer, int outerFaces,
                                const QList<int> &origins) {
    // Reuse a single spatial index per garment. Only project onto the
    // validated outer faces, never the inner lining or the side walls.
    const bool hooded = source.anatomy.outfit["style"] == "hooded";
    QList<V> points;
    QList<std::pair<QString, int>> trims;
    for (const auto &detail : source.meshes) {
        const bool matches =
            layer.name == "Wear.Doublet"
                ? detail.name == "Wear.Braid" || detail.name == "Wear.Lapels" ||
                      (hooded && (detail.name == "Wear.SleeveTrim" || detail.name == "Wear.Undershirt" ||
                                  detail.name == "Wear.TunicTrim"))
            : layer.name == "Body"
                ? detail.name == "Wear.Vambraces" || detail.name == "Wear.VambraceTrim" ||
                      detail.name == "Wear.WristTrim"
                : detail.name == "Wear.Brass";
        if (!matches || !detail.visible || !detail.transform.matrix().isIdentity())
            continue;
        const int count = detail.points.size() / 2;
        trims.append({detail.name, count});
        points.append(detail.points.first(count));
    }
    if (!points.empty()) {
        Mesh outer;
        outer.points = layer.points;
        outer.faces = layer.faces.first(outerFaces);
        const auto hits = surfaceSamples(outer, points);
        int i = 0;
        for (const auto &[name, count] : trims) {
            auto &bound = trimSkin[name];
            bound.reserve(count);
            for (int j = 0; j < count; ++j)
                bound << sampleSkin(hits[i++], origins, bodySkin);
        }
    }
}
WardrobeBinding::WardrobeBinding(const Scene &source, const Mesh &body, const Rig *rig) {
    if (source.anatomy.outfit.empty() || !nativeBody(source) || !currentMaster(source))
        return;
    const auto &base = source.meshes.first();
    const auto &patches = bodyPatches();
    if (base.faces.size() != patches.size() * 4 || body.faces.size() % base.faces.size() ||
        body.points.size() < base.points.size())
        return;
    // Subdivision preserves the old vertices and emits adjacent children per face.
    stride = body.faces.size() / base.faces.size();
    if (stride != 1 && stride != 4 && stride != 16)
        return;
    auto cuts = pattern(source.anatomy.outfit);
    // Existing Aurora projects used four forearm rows, ending at ring 13.
    const auto bracer = std::ranges::find(source.meshes, "Wear.Bracers", &Mesh::name);
    if (bracer != source.meshes.end() && bracer->points.size() == 2 * 2 * 48 * 9) {
        cuts["Bracers"].a.to = 13;
        cuts["Brass"].b = {Zone::Arm, 13, 13};
    }
    if (rig)
        bodySkin = bindSkin(*rig, body);
    covered.resize(base.faces.size());
    for (int index = wardrobeStart(source), end = wardrobeEnd(source); index < end; ++index) {
        const auto &m = source.meshes.at(index);
        if (!m.visible || !m.transform.matrix().isIdentity())
            continue;
        if (m.name == "Wear.SleeveTrim" || m.name == "Wear.ShinTrim") {
            const bool sleeve = m.name == "Wear.SleeveTrim";
            auto anchorsFor = [&](bool legacy) {
                QList<int> seam;
                for (const auto &path : seamPaths(base, source.anatomy.outfit, sleeve, legacy))
                    for (int v : path)
                        seam << v << v;
                return seam;
            };
            auto seam = anchorsFor(false);
            // Existing DGEN sleeves started one ring below the armhole.
            if (sleeve && seam.size() * 2 != m.points.size())
                seam = anchorsFor(true);
            if (seam.size() * 2 == m.points.size())
                anchors.insert(m.name, seam);
            continue;
        }
        if (m.name == "Wear.Vamps" && auroraCut(source.anatomy.outfit)) {
            for (int k = 0; k < patches.size(); ++k)
                if (patches.at(k).zone == Zone::Leg && patches.at(k).row >= 17)
                    for (int j = k * 4; j < k * 4 + 4; ++j)
                        covered.setBit(j);
            continue;
        }
        const auto cut = cuts.constFind(m.name.mid(5));
        if (cut == cuts.cend())
            continue;
        // lineShell stores all outer quads first and duplicates their points in order.
        // Fail open for a non-standard mesh, even if it shares a preset name.
        QList<int> origins(m.points.size() / 2, -1), mask;
        bool valid = !origins.empty();
        for (int k = 0; valid && k < patches.size(); k++) {
            if (!cut->contains(patches.at(k)))
                continue;
            for (int j = k * 4; j < k * 4 + 4; ++j) {
                const auto &f = base.faces.at(j);
                if (mask.size() >= m.faces.size() || m.faces.at(mask.size()).size() != f.size()) {
                    valid = false;
                    break;
                }
                const auto &outer = m.faces.at(mask.size());
                for (int h = 0; h < f.size(); ++h) {
                    int id = outer[h];
                    if (id < 0 || id >= origins.size() || (origins[id] >= 0 && origins[id] != f[h])) {
                        valid = false;
                        break;
                    }
                    origins[id] = f[h];
                }
                mask << j;
            }
        }
        if (!valid || origins.contains(-1) || origins.size() * 2 != m.points.size())
            continue;
        anchors.insert(m.name, origins);
        if (rig && auroraCut(source.anatomy.outfit) &&
            (m.name == "Wear.Doublet" || m.name == "Wear.Bracers"))
            bindTrims(source, m, mask.size(), origins);
        // Decorative trims may be narrower than the underlying strip.
        if (m.name != "Wear.Brass" && m.name != "Wear.BootTrim")
            for (int j : mask)
                covered.setBit(j);
    }
    if (rig && source.anatomy.outfit["style"] == "hooded") {
        QList<int> same(base.points.size());
        std::iota(same.begin(), same.end(), 0);
        bindTrims(source, base, base.faces.size(), same);
    }
    // Keep a ring under the openings so looking into a sleeve never reveals a cut wrist.
    QBitArray exposed(base.points.size());
    for (int j = 0; j < base.faces.size(); ++j)
        if (!covered.testBit(j))
            for (int v : base.faces.at(j))
                exposed.setBit(v);
    for (int j = 0; j < base.faces.size(); ++j)
        if (covered.testBit(j))
            for (int v : base.faces.at(j))
                if (exposed.testBit(v)) {
                    covered.clearBit(j);
                    break;
                }
}
QList<Skin> WardrobeBinding::skin(const Rig &rig, const Mesh &mesh) const {
    if (!bodySkin.empty()) {
        if (mesh.name == "Body" && mesh.points.size() == bodySkin.size())
            return bodySkin;
        const auto trim = trimSkin.constFind(mesh.name);
        if (trim != trimSkin.cend() && trim->size() * 2 == mesh.points.size())
            return *trim + *trim;
        const auto it = anchors.constFind(mesh.name);
        if (it != anchors.cend() && 2 * it->size() == mesh.points.size()) {
            // Same influences, twist helpers and pose corrections on both sides of the seam.
            QList<Skin> result;
            result.reserve(mesh.points.size());
            for (int side = 0; side < 2; ++side)
                for (int i : *it)
                    result << bodySkin.at(i);
            return result;
        }
    }
    return bindSkin(rig, mesh);
}
QList<Mesh> tailor(const Scene &s) {
    Tailor t(s);
    t.make();
    return t.parts;
}
} // namespace deylam
