#include "topology.h"
namespace deylam {
namespace {
struct Projection {
    V point, normal;
    float distance = std::numeric_limits<float>::max();
};
// Closest point on a triangle. If the projected point leaves the face, test its edges.
Projection project(const Mesh &source, V position) {
    Projection best;
    for (const auto &f : source.faces)
        for (int i = 2; i < f.size(); i++) {
            V tri[] = {source.points[f[0]], source.points[f[i - 1]], source.points[f[i]]};
            V n = V::crossProduct(tri[1] - tri[0], tri[2] - tri[0]);
            if (n.lengthSquared() < 1.e-24f)
                continue;
            n /= n.length();
            float height = V::dotProduct(position - tri[0], n);
            if (height * height >= best.distance)
                continue;
            V plane = position - n * height;
            bool inside = true;
            for (int j = 0; j < 3; j++) {
                V a = tri[j], edge = tri[(j + 1) % 3] - a;
                if (V::dotProduct(n, V::crossProduct(edge, plane - a)) < 0) {
                    inside = false;
                    V p =
                        a + edge * qBound(0.f, V::dotProduct(position - a, edge) / edge.lengthSquared(),
                                          1.f);
                    float d = (position - p).lengthSquared();
                    if (d < best.distance)
                        best = {p, n, d};
                }
            }
            if (inside)
                best = {plane, n, height * height};
        }
    require(best.distance < std::numeric_limits<float>::max(), "La superficie de origen está vacía");
    return best;
}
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
