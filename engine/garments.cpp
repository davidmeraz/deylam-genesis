#include "atelier.h"
#include "master.h"
#include <numbers>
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
            inner.prepend(n + a);
        }
        m.faces << inner;
    }
    auto edges = border.values();
    std::sort(edges.begin(), edges.end());
    for (auto [a, b] : edges)
        quad(m, b, a, n + a, n + b);
}
struct Tailor {
    const Mesh &body;
    const J &p;
    QList<Mesh> parts;
    int torso[21][32]{};
    float unit, ease;
    bool academy, ranger;
    Tailor(const Scene &s) : body(s.meshes.first()), p(s.anatomy.outfit) {
        unit = s.anatomy.params["height"].toDouble() / 180000.;
        ease = p["ease"].toInt();
        academy = p["style"] == "academy";
        ranger = p["style"] == "ranger";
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
    // The four child faces of each master quad retain their original corner
    // order. Use that correspondence instead of a spatial cut through the arms.
    void fit(QString name, QColor color, float offset, auto keep) {
        Mesh m;
        QHash<int, int> mapped;
        const auto &patches = bodyPatches();
        for (int k = 0; k < patches.size(); k++) {
            auto q = patches[k];
            if (!keep(q.zone, q.row))
                continue;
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
                        pt += unit * lift * body.normals[id];
                        m.points << pt;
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
        auto skirt = [&](float u, float v, float lift) {
            float t = 1 - v;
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
        Mesh skirtM, edge, hem;
        surface(skirtM, 128, 19, academy, [&](float u, float v) { return skirt(u, v, 0); });
        surface(hem, 128, 2, academy, [&](float u, float v) { return skirt(u, v * .064f, 3); });
        surface(edge, 128, 1, academy, [&](float u, float v) { return skirt(u, .064f + v * .018f, 4); });
        if (!academy) {
            for (float start : {0.f, .991f})
                surface(edge, 2, 19, false,
                        [&](float u, float v) { return skirt(start + .009f * u, v, 5); });
        }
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
    void make() {
        QColor fabric(p["fabric"].toString()), lining(p["lining"].toString()),
            leather(p["leather"].toString()), gold(p["metal"].toString()), gem(p["stone"].toString());
        int sleeve = p["sleeve"].toInt();
        fit("Trousers", leather.darker(130), 6,
            [](Zone z, int r) { return (z == Zone::Leg && r <= 15) || (z == Zone::Torso && r <= 4); });
        fit("Doublet", fabric, ease, [&](Zone z, int r) {
            return (z == Zone::Torso && r >= 3 && r <= 19) || (z == Zone::Arm && r <= sleeve);
        });
        fit("Cuffs", gold, ease + 4, [&](Zone z, int r) { return z == Zone::Arm && r == sleeve; });
        if (p["boots"].toBool()) {
            int high = academy ? 11 : ranger ? 10 : 9;
            fit("Boots", leather, 14, [&](Zone z, int r) { return z == Zone::Leg && r >= high; });
            fit("Soles", leather.darker(170), 19,
                [](Zone z, int r) { return z == Zone::Leg && r >= 20; });
            fit("BootTrim", gold, 18,
                [&](Zone z, int r) { return z == Zone::Leg && (r == high || r == 15); });
        }
        if (p["bracers"].toBool()) {
            fit("Bracers", leather, ease + 8,
                [](Zone z, int r) { return z == Zone::Arm && r >= 10 && r <= 13; });
            fit("Brass", gold, ease + 12,
                [](Zone z, int r) { return z == Zone::Arm && (r == 10 || r == 13); });
        }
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
                fit("Shoulders", leather, ease + 9,
                    [](Zone z, int r) { return z == Zone::Arm && r <= 2; });
                fit("ShoulderTrim", gold, ease + 12,
                    [](Zone z, int r) { return z == Zone::Arm && r == 2; });
            }
            fit("Collar", leather, ease + 14, [](Zone z, int r) { return z == Zone::Torso && r == 19; });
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
} // namespace
QList<Mesh> tailor(const Scene &s) {
    Tailor t(s);
    t.make();
    return t.parts;
}
} // namespace deylam
