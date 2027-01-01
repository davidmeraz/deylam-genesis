#include "modeling/topology.h"
namespace deylam {
namespace {
struct Projection {
    V point, normal;
    float distance = std::numeric_limits<float>::max();
    std::array<int, 3> vertices{};
};
// Closest point on a triangle. If the projected point leaves the face, test its edges.
void consider(Projection &best, V position, V a0, V a1, V a2) {
    V tri[] = {a0, a1, a2};
    V n = V::crossProduct(tri[1] - tri[0], tri[2] - tri[0]);
    if (n.lengthSquared() < 1.e-24f)
        return;
    n /= n.length();
    float height = V::dotProduct(position - tri[0], n);
    if (height * height >= best.distance)
        return;
    V plane = position - n * height;
    bool inside = true;
    for (int j = 0; j < 3; j++) {
        V a = tri[j], edge = tri[(j + 1) % 3] - a;
        if (V::dotProduct(n, V::crossProduct(edge, plane - a)) < 0) {
            inside = false;
            V p = a + edge * qBound(0.f, V::dotProduct(position - a, edge) / edge.lengthSquared(), 1.f);
            float d = (position - p).lengthSquared();
            if (d < best.distance)
                best = {p, n, d};
        }
    }
    if (inside)
        best = {plane, n, height * height};
}
Projection project(const Mesh &source, V position) {
    Projection best;
    for (const auto &f : source.faces)
        for (int i = 2; i < f.size(); i++)
            consider(best, position, source.points[f[0]], source.points[f[i - 1]], source.points[f[i]]);
    require(best.distance < std::numeric_limits<float>::max(), "La superficie de origen está vacía");
    return best;
}
// Subdivision creates many new vertices. A median-split bounding volume hierarchy
// prunes triangles that cannot improve the current closest point.
class SurfaceIndex {
    struct Box {
        V lo, hi;
        void include(V v) {
            for (int k = 0; k < 3; k++) {
                lo[k] = std::min(lo[k], v[k]);
                hi[k] = std::max(hi[k], v[k]);
            }
        }
        float distance(V v) const {
            float d = 0;
            for (int k = 0; k < 3; k++) {
                float delta = std::max({0.f, lo[k] - v[k], v[k] - hi[k]});
                d += delta * delta;
            }
            return d;
        }
    };
    struct Node {
        Box box;
        int start, end, left = -1, right = -1;
    };
    struct Triangle {
        std::array<int, 3> ids;
        V center;
    };
    const Mesh &source;
    std::vector<Node> nodes;
    std::vector<Triangle> triangles;
    int build(int start, int end) {
        V p = source.points[triangles[start].ids[0]];
        Box box{p, p};
        for (int i = start; i < end; i++)
            for (int j : triangles[i].ids)
                box.include(source.points[j]);
        int id = nodes.size();
        nodes.push_back({box, start, end});
        if (end - start > 12) {
            V span = box.hi - box.lo;
            int axis = span.y() > span.x() ? 1 : 0;
            if (span.z() > span[axis])
                axis = 2;
            int half = start + (end - start) / 2;
            std::nth_element(triangles.begin() + start, triangles.begin() + half,
                             triangles.begin() + end,
                             [axis](auto &a, auto &b) { return a.center[axis] < b.center[axis]; });
            int left = build(start, half), right = build(half, end);
            nodes[id].left = left;
            nodes[id].right = right;
        }
        return id;
    }
    void visit(int id, V point, Projection &best) const {
        const auto &node = nodes[id];
        if (node.box.distance(point) >= best.distance)
            return;
        if (node.left < 0) {
            for (int i = node.start; i < node.end; i++) {
                auto ids = triangles[i].ids;
                const float previous = best.distance;
                consider(best, point, source.points[ids[0]], source.points[ids[1]],
                         source.points[ids[2]]);
                if (best.distance < previous)
                    best.vertices = ids;
            }
        } else {
            int a = node.left, b = node.right;
            if (nodes[b].box.distance(point) < nodes[a].box.distance(point))
                std::swap(a, b);
            visit(a, point, best);
            visit(b, point, best);
        }
    }

  public:
    explicit SurfaceIndex(const Mesh &mesh) : source(mesh) {
        for (auto &f : source.faces)
            for (int i = 2; i < f.size(); i++) {
                std::array<int, 3> ids{f[0], f[i - 1], f[i]};
                triangles.push_back(
                    {ids, (source.points[ids[0]] + source.points[ids[1]] + source.points[ids[2]]) / 3});
            }
        require(!triangles.empty(), "La superficie está vacía");
        build(0, triangles.size());
    }
    Projection nearest(V point) const {
        Projection best;
        visit(0, point, best);
        require(best.distance < std::numeric_limits<float>::max(), "Superficie sin caras válidas");
        return best;
    }
};
void validate(const Mesh &target, const Face &face, V normal) {
    QSet<int> corners(face.begin(), face.end());
    require(corners.size() == 4, "Elige cuatro vértices diferentes");
    for (int j = 0; j < 4; j++) {
        V p = target.points[face[j]], a = target.points[face[(j + 1) % 4]] - p,
          b = target.points[face[(j + 3) % 4]] - p;
        require(V::dotProduct(normal, V::crossProduct(a, b)) > 0,
                "Cara cruzada o cóncava. Sigue el contorno.");
    }
    for (const auto &f : target.faces)
        require(f.size() != 4 || QSet<int>(f.begin(), f.end()) != corners, "Ya existe esa cara");
}
} // namespace
QList<SurfaceSample> surfaceSamples(const Mesh &source, const QList<V> &points) {
    SurfaceIndex tree(source);
    QList<SurfaceSample> result;
    result.reserve(points.size());
    for (const V &point : points) {
        const auto hit = tree.nearest(point);
        const auto [i, j, k] = hit.vertices;
        const V a = source.points[i], u = source.points[j] - a, v = source.points[k] - a;
        const V p = hit.point - a, n = V::crossProduct(u, v);
        const float area = n.lengthSquared();
        const float b = V::dotProduct(n, V::crossProduct(p, v)) / area;
        const float c = V::dotProduct(n, V::crossProduct(u, p)) / area;
        result.append({hit.vertices, V(1 - b - c, b, c)});
    }
    return result;
}
J reproject(Scene &s) {
    auto &dst = s.active();
    require(!dst.source.isEmpty(), "Selecciona una pieza de retopología");
    const auto &meshes = std::as_const(s.meshes);
    auto src = std::find_if(meshes.begin(), meshes.end(), [&](auto &m) { return m.name == dst.source; });
    require(src != meshes.end(), "No se encuentra la malla original");
    require(dst.transform.matrix() == src->transform.matrix(), "Las transformaciones no coinciden");
    SurfaceIndex tree(*src);
    Mesh result = dst;
    for (auto &p : result.points)
        p = tree.nearest(p).point;
    auto report = result.update();
    require(report["degenerate"] == 0, "La proyección colapsaría caras. Revisa la posición de la pieza");
    dst = std::move(result);
    return topologyStats(dst);
}
int retopoIndex(const Scene &s) {
    if (s.selection.object < 0)
        return -1;
    auto &name = s.meshes.at(s.selection.object).name;
    for (int i = 0; i < s.meshes.size(); i++)
        if (i != s.selection.object && !name.isEmpty() && s.meshes[i].source == name)
            return i;
    return -1;
}
J addQuad(Scene &s, const J &j) {
    const Mesh &source = s.active();
    require(source.visible, "Muestra la superficie de origen");
    auto corners = j["corners"].toArray();
    require(corners.size() == 4, "Se necesitan cuatro esquinas");
    int idx = retopoIndex(s);
    Mesh target;
    if (idx >= 0)
        target = s.meshes.at(idx);
    else {
        target.name = source.name + ".Retopo";
        target.source = source.name;
        target.parent = "Retopología";
        target.transform = source.transform;
        target.color = QColor("#4edab8");
    }
    require(target.transform.matrix() == source.transform.matrix(),
            "La transformación de la malla de destino cambió");
    target.visible = true;
    Face face;
    V normal;
    for (auto v : corners) {
        if (v.isDouble()) {
            int id = v.toInt(-1);
            require(idx >= 0 && id >= 0 && id < s.meshes.at(idx).points.size(), "Esquina desconocida");
            face << id;
            normal += project(source, target.points[id]).normal;
        } else {
            auto hit = project(source, vec(v));
            normal += hit.normal;
            int id = -1;
            for (int i = 0; i < target.points.size(); i++)
                if ((target.points.at(i) - hit.point).lengthSquared() < 1e-14f) {
                    id = i;
                    break;
                }
            if (id < 0) {
                id = target.points.size();
                target.points << hit.point;
            }
            face << id;
        }
    }
    V a = target.points[face[0]], b = target.points[face[1]], c = target.points[face[2]];
    if (V::dotProduct(V::crossProduct(b - a, c - a), normal) < 0)
        std::reverse(face.begin(), face.end());
    validate(target, face, normal);
    target.faces << face;
    auto stats = topologyStats(target);
    require(stats["nonManifold"] == 0 && stats["orientation"] == 0,
            "La cara crearía una arista incompatible");
    if (idx < 0) {
        auto selection = s.selection;
        s.append(target);
        s.selection = selection;
        stats["object"] = s.meshes.last().name;
    } else {
        target.update();
        s.meshes[idx] = std::move(target);
    }
    return stats;
}
} // namespace deylam
