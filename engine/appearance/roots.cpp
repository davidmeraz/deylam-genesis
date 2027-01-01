#include "appearance/strands.h"
#include "appearance/identity.h"
#include <algorithm>
#include <array>

namespace deylam {
namespace {
// Nearest point on a triangle, including its edge and vertex regions.
struct Triangle {
    V a, b, c, normal;
    V closest(V p) const {
        V u = b - a, v = c - a, d = p - a;
        auto dot = V::dotProduct;
        float uu = dot(u, u), vv = dot(v, v), uv = dot(u, v), du = dot(d, u), dv = dot(d, v);
        float det = uu * vv - uv * uv, s = du * vv - dv * uv, t = dv * uu - du * uv;
        if (det > 0 && s >= 0 && t >= 0 && s + t <= det)
            return a + (s * u + t * v) / det;
        auto edge = [&](V x, V y) {
            V e = y - x;
            return x + e * std::clamp(dot(e, p - x) / e.lengthSquared(), 0.f, 1.f);
        };
        V q = edge(a, b);
        for (auto r : {edge(b, c), edge(c, a)})
            if ((r - p).lengthSquared() < (q - p).lengthSquared())
                q = r;
        return q;
    }
};
struct Hit {
    V q, n;
    float d2 = std::numeric_limits<float>::max();
    float distance(V p) const { return std::copysign(std::sqrt(d2), V::dotProduct(p - q, n)); }
};
struct Node {
    V lo{100, 100, 100}, hi{-100, -100, -100};
    int begin, end, left = -1, right = -1;
    float bound(V p) const {
        float d = 0;
        for (int k = 0; k < 3; k++) {
            float e = p[k] - std::clamp(p[k], lo[k], hi[k]);
            d += e * e;
        }
        return d;
    }
};
class Scalp {
    std::vector<Triangle> tris;
    std::vector<Node> nodes;
    int build(int begin, int end) {
        Node node;
        node.begin = begin;
        node.end = end;
        for (int i = begin; i < end; i++)
            for (V p : {tris[i].a, tris[i].b, tris[i].c})
                for (int k = 0; k < 3; k++) {
                    node.lo[k] = std::min(node.lo[k], p[k]);
                    node.hi[k] = std::max(node.hi[k], p[k]);
                }
        if (end - begin > 8) {
            V size = node.hi - node.lo;
            int k = size.x() > size.y() ? 0 : 1;
            if (size.z() > size[k])
                k = 2;
            int mid = (begin + end) / 2;
            std::nth_element(tris.begin() + begin, tris.begin() + mid, tris.begin() + end,
                             [k](const Triangle &a, const Triangle &b) { return a.a[k] < b.a[k]; });
            node.left = build(begin, mid);
            node.right = build(mid, end);
        }
        nodes.push_back(node);
        return int(nodes.size()) - 1;
    }
    void search(int i, V p, Hit &hit) const {
        const auto &node = nodes[i];
        if (node.bound(p) >= hit.d2)
            return;
        if (node.left >= 0) {
            int l = node.left, r = node.right;
            if (nodes[l].bound(p) > nodes[r].bound(p))
                std::swap(l, r);
            search(l, p, hit);
            search(r, p, hit);
            return;
        }
        for (int j = node.begin; j < node.end; j++) {
            auto q = tris[j].closest(p);
            float d2 = (q - p).lengthSquared();
            if (d2 < hit.d2)
                hit = {q, tris[j].normal, d2};
        }
    }

  public:
    explicit Scalp(const Scene &s) {
        auto preview = characterPreview(s);
        const auto &body = preview.meshes.first();
        float unit = headUnit(s.anatomy);
        V origin(0, s.anatomy.params["height"].toDouble() * .01 - 225 * unit, 0);
        // Only the upper skull and posterior scalp, never the face or neck.
        auto allowed = [&](V p) {
            V v = (p - origin) / unit;
            return std::abs(v.x()) < 120 && v.y() > std::clamp(113.f + .44f * v.z(), 65.f, 147.f);
        };
        for (const auto &f : body.faces) {
            V a = body.points[f[0]];
            if (!allowed(a))
                continue;
            for (int k = 2; k < f.size(); k++) {
                V b = body.points[f[k - 1]], c = body.points[f[k]];
                if (!allowed(b) || !allowed(c))
                    continue;
                V n = V::normal((b - a) / unit, (c - a) / unit);
                if (n.isNull())
                    continue;
                if (V::dotProduct(n, a - (origin + V(0, 130, -6) * unit)) < 0)
                    n = -n;
                tris.push_back({a, b, c, n});
            }
        }
        require(!tris.empty(), "No se encontró superficie craneal");
        build(0, int(tris.size()));
    }
    Hit nearest(V p) const {
        Hit hit;
        search(int(nodes.size()) - 1, p, hit);
        return hit;
    }
};
float smooth(float x) {
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3 - 2 * x);
}
} // namespace

static J integrate(Scene &s, const J &j, bool linked) {
    const QString cmd = j["command"].toString();
    bool diagnose = cmd == "strands.diagnose", fit = cmd == "strands.fit",
         line = cmd == "strands.hairline" || fit;
    auto &a = s.anatomy;
    auto &locks = a.hair.locks;
    require(!locks.empty(), "Crea un peinado primero");
    int index = j.contains("index") ? j["index"].toInt(-2) : -1;
    require(index >= -1 && index < locks.size(), "Guía inválida");
    auto number = [&](QString key, int lo, int hi, int initial) {
        int n = j.contains(key) ? j[key].toInt(lo - 1) : initial;
        require(n >= lo && n <= hi, "Valor inválido: " + key);
        return float(n);
    };
    float drop = number("lowerMm", -25, 25, 0) * .001f, width = number("width", 75, 125, 100) * .01f;
    float temple = number("coverage", 0, 100, 0) * .01f, peak = number("peakMm", 0, 20, 0) * .001f;
    float adhesion = number("adhesion", 0, 100, 40) * .01f;
    const Scalp scalp(s);
    A report;
    int changed = 0, issues = 0;
    for (int i = 0; i < locks.size(); i++) {
        if ((linked && !locks.at(i).anchored) || (index >= 0 && index != i) ||
            !s.meshes.at(firstLock(s) + i).visible)
            continue;
        auto &g = locks[i];
        auto points = guidePoints(a, i);
        V root = points.first();
        auto hit = scalp.nearest(root);
        const float before = hit.distance(root) * 1000;
        if (!diagnose && !g.protectedRoot) {
            Guide original = g;
            const V tip = g.points.last();
            bool frontal = tip.z() > 60 && tip.y() < 175;
            if (line && frontal) {
                float zone = smooth(std::abs(tip.x()) / 75.f);
                V offset(root.x() * (width - 1), -drop - peak * (1 - zone), drop * .75f);
                hit = scalp.nearest(root + offset);
            }
            V shift = hit.q - hit.n * .001f - root;
            for (int k = 0; k + 1 < points.size(); k++) {
                float t = float(k) / (points.size() - 1);
                V p = points[k] + shift * (1 - smooth(t * 3));
                if (k && line && frontal) {
                    float zone = smooth(std::abs(tip.x()) / 75.f);
                    float influence = 4 * t * (1 - t);
                    p += V(p.x() * (width - 1 - .17f * temple * zone),
                           -drop - peak * (1 - zone) - .012f * temple * zone, 0) *
                         influence;
                }
                if (k && fit && t < .65f) {
                    auto near = scalp.nearest(p);
                    float d = near.distance(p);
                    if (d > .004f && d < .055f)
                        p += (near.q + near.n * .004f - p) * adhesion * (1 - smooth((t - .23f) / .42f));
                }
                if (p != points[k])
                    g.points[k] = guidePosition(a, i, k, p);
            }
            for (int k = 1; k < g.points.size(); k++)
                require(g.points[k].distanceToPoint(g.points[k - 1]) >= 1,
                        "Puntos demasiado próximos en guía " + QString::number(i + 1));
            g.anchored = true;
            changed += g != original;
            root = guidePoints(a, i).first();
            hit = scalp.nearest(root);
        }
        float mm = hit.distance(root) * 1000;
        QString state = g.protectedRoot ? "protected"
                        : mm > 5        ? "floating"
                        : mm > 2        ? "gap"
                        : mm < -2       ? "deep"
                                        : "ok";
        if (state != "protected" && state != "ok")
            issues++;
        report << J{{"index", i}, {"state", state}, {"beforeMm", before}, {"distanceMm", mm}};
    }
    if (changed)
        rebuildHair(s, locks.size());
    return {{"changed", changed}, {"issues", issues}, {"roots", report}};
}
J fitRoots(Scene &s, const J &j) { return integrate(s, j, false); }
void refitRoots(Scene &s) {
    for (const auto &g : std::as_const(s.anatomy.hair.locks))
        if (g.anchored && !g.protectedRoot) {
            integrate(s, {}, true);
            return;
        }
}
// Unwrap the frontal scalp in a chin-relative frame. The lower boundary stays
// above the brows, descending towards each temple. Project every sample onto
// the sculpt rather than measuring proximity to a generic cap.
namespace {
constexpr int columns = 27, rows = 7;
using Band = std::array<std::array<Hit, rows>, columns>;
struct Hairline {
    const Scalp &scalp;
    V origin;
    float unit, drop;

    float lower(float col) const { return 162 - drop - 29 * smooth((std::abs(col) - 4) / 9); }
    Hit point(float col, float y) const {
        const float theta = col * .105f;
        const V radial(82 * std::sin(theta), 0, 116 * std::cos(theta));
        V start = origin + V(0, y, -3) * unit;
        // Refine the horizontal intersection using the local tangent plane.
        V p = start + radial * (unit * (1 - .29f * smooth((y - 125) / 84)));
        for (int i = 0; i < 4; ++i) {
            const Hit h = scalp.nearest(p);
            float d = V::dotProduct(radial, h.n);
            if (d < 12)
                return h;
            p += radial * (V::dotProduct(h.q - p, h.n) / d);
        }
        return scalp.nearest(p);
    }
    Band sample() const {
        Band band;
        for (int x = 0; x < columns; ++x) {
            int col = x - columns / 2;
            for (int y = 0; y < rows; ++y)
                band[x][y] = point(col, lower(col) + 5.f * y);
        }
        return band;
    }
};
// Segment/triangle intersection in world space, double-sided for closed locks.
struct Ray {
    V p, segment;
    bool crosses(V a, V b, V c) const {
        const auto dot = V::dotProduct;
        const V u = b - a, v = c - a, h = V::crossProduct(segment, v);
        const float det = dot(u, h);
        if (std::abs(det) < 1e-15f)
            return false;
        V r = p - a;
        float s = dot(r, h) / det;
        if (s < 0 || s > 1)
            return false;
        V q = V::crossProduct(r, u);
        float t = dot(segment, q) / det;
        if (t < 0 || s + t > 1)
            return false;
        float f = dot(v, q) / det;
        return f >= 0 && f <= 1;
    }
};
struct Coverage {
    std::array<int, columns> gaps{};
    A map;
    int open = 0;
    explicit Coverage(const Scene &s, const Band &band) {
        // Cull whole locks first. The cap is intentionally excluded because it
        // can conceal a hole in the actual groom.
        struct Surface {
            const Mesh *mesh;
            V lo, hi;
        };
        std::vector<Surface> hair;
        for (int i = firstLock(s); i < s.meshes.size(); ++i) {
            const auto &m = s.meshes.at(i);
            if (!m.visible || m.points.empty())
                continue;
            Surface obj{&m, m.points[0], m.points[0]};
            for (auto p : m.points)
                for (int k = 0; k < 3; ++k) {
                    obj.lo[k] = std::min(obj.lo[k], p[k]);
                    obj.hi[k] = std::max(obj.hi[k], p[k]);
                }
            hair.push_back(obj);
        }
        auto covered = [&](const Hit &h) {
            constexpr float reach = .010f;
            Ray ray{h.q, h.n * reach};
            for (auto &obj : hair) {
                bool skip = false;
                for (int k = 0; k < 3; ++k)
                    if (h.q[k] < obj.lo[k] - reach || h.q[k] > obj.hi[k] + reach)
                        skip = true;
                if (skip)
                    continue;
                const auto &points = obj.mesh->points;
                for (const auto &f : obj.mesh->faces)
                    for (int k = 2; k < f.size(); ++k)
                        if (ray.crosses(points[f[0]], points[f[k - 1]], points[f[k]]))
                            return true;
            }
            return false;
        };
        for (int y = rows - 1; y >= 0; --y) {
            QString line;
            for (int x = 0; x < columns; ++x) {
                bool gap = !covered(band[x][y]);
                line += gap ? '1' : '0';
                gaps[x] += gap;
                open += gap;
            }
            map << line;
        }
    }
};
} // namespace

J scalpCoverage(Scene &s, const J &j) {
    auto &a = s.anatomy;
    auto &locks = a.hair.locks;
    int count = locks.size();
    require(count > 0, "Crea un peinado primero");
    const bool fill = j["command"] == "strands.fill";
    require(!j.contains("replaceFill") || (fill && j["replaceFill"].isBool()),
            "replaceFill solo es válido como booleano en strands.fill");
    // Generated layers stay editable. Never replace a hand-edited fill implicitly.
    int removed = 0;
    if (j["replaceFill"].toBool()) {
        const int first = firstLock(s);
        const int active = selectedLock(s);
        QList<Guide> kept;
        for (int i = 0; i < count; ++i) {
            const auto &g = locks.at(i);
            if (g.layer >= innerLayer) {
                require(!g.protectedRoot, "Hay una guía de relleno protegida");
                if (i == active)
                    s.selection = {first, {}};
                ++removed;
                continue;
            }
            if (i == active)
                s.selection = {first + int(kept.size()), {}};
            const bool visible = s.meshes.at(first + i).visible;
            s.meshes[first + kept.size()].visible = visible;
            kept << g;
        }
        if (removed) {
            require(!kept.isEmpty(), "Se necesita al menos un mechón exterior");
            locks = kept;
            rebuildHair(s, count);
            count = locks.size();
        }
    }
    const int drop = j.value("lowerMm").toInt(8);
    require(!j.contains("lowerMm") || (j["lowerMm"].toInt(-99) >= -8 && drop <= 10),
            "Ajusta el borde entre −8 y 10 mm");
    const float unit = headUnit(a);
    const Scalp scalp(s);
    const Hairline line{scalp, V(0, a.params["height"].toDouble() * .01f - 225 * unit, 0), unit,
                        drop * .001f / unit};
    const auto band = line.sample();
    const Coverage before(s, band);
    int inner = 0, transition = 0;
    bool layered = false;
    for (const auto &g : std::as_const(locks))
        layered |= g.layer >= innerLayer;
    if (fill && !layered) {
        auto add = [&](int col, bool middle) {
            Guide g;
            g.layer = middle ? transitionLayer : innerLayer;
            g.width = middle ? 19 : 18;
            g.thickness = middle ? 45 : 36;
            g.shade = middle ? 92 : 80;
            g.follow = 100;
            g.taper = middle ? 28 : 4;
            g.anchored = true;
            g.points.resize(6);
            const int id = locks.size();
            const float sign = col < 1 ? -1 : 1;
            g.mirrored = sign < 0;
            locks << g;
            const float end = line.lower(col) - (middle ? 17 : 6) - (std::abs(col) * 3 % 5);
            const float start = std::min(204.f, line.lower(col) + (middle ? 46 : 38));
            for (int k = 0; k < 6; ++k) {
                float t = k * .2f;
                // Fan out from the part, then sweep the tips under adjacent locks.
                const float sweep = middle ? 2.5f : 1.15f;
                float c = col + sign * sweep * (2 * t * t - 1);
                c = std::clamp(c, -14.f, 14.f);
                Hit h = line.point(c, std::lerp(start, end, t));
                float lift =
                    k == 0 ? -.001f : unit * (middle ? 2.2f + 2.4f * std::sin(2.9f * t) : 1.15f);
                V p = h.q + h.n * lift;
                auto &pts = locks[id].points;
                pts[k] = guidePosition(a, id, k, p);
                require(!k || (pts[k] - pts[k - 1]).length() >= 1, "Separa los puntos de relleno");
            }
            if (middle)
                ++transition;
            else
                ++inner;
        };
        for (int x = 0; x < columns; ++x) {
            if (!before.gaps[x])
                continue;
            int col = x - columns / 2;
            add(col, false);
            if (before.gaps[x] >= 2 && std::abs(col) < 13 && col % 2 == 0)
                add(col, true);
        }
        require(locks.size() <= maxLocks, "No hay espacio para el relleno completo");
        if (inner)
            rebuildHair(s, count);
    }
    const auto after = inner ? Coverage(s, band) : before;
    return {{"samples", columns * rows},
            {"exposed", before.open},
            {"remaining", after.open},
            {"before", before.map},
            {"after", after.map},
            {"layered", layered},
            {"removed", removed},
            {"changed", removed + inner + transition},
            {"inner", inner},
            {"transition", transition}};
}
} // namespace deylam
