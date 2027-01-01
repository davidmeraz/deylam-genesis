#include "modeling/topology.h"
#include <QtMath>
namespace deylam {
namespace {
constexpr int maxFaces = 400000;
struct Link {
    int a, b;
    int first, second = -1;
    int count = 1;
    bool flipped = false;
};
struct Graph {
    QList<Link> links;
    QHash<Edge, int> index;
    QList<V> centers;
    int boundary = 0, nonManifold = 0, orientation = 0, repeated = 0;
    explicit Graph(const Mesh &m) {
        links.reserve(2 * m.faces.size());
        index.reserve(2 * m.faces.size());
        centers.reserve(m.faces.size());
        for (int k = 0; k < m.faces.size(); k++) {
            const auto &f = m.faces[k];
            V p;
            for (int j = 0; j < f.size(); j++) {
                int a = f[j], b = f[(j + 1) % f.size()];
                p += m.points[a];
                auto key = Edge(std::minmax(a, b));
                int id = index.value(key, -1);
                if (id < 0) {
                    index.insert(key, links.size());
                    links.append({a, b, k});
                } else {
                    auto &e = links[id];
                    e.count++;
                    e.second = k;
                    e.flipped |= e.a == a;
                    if (k == e.first)
                        repeated++;
                }
            }
            centers << p / f.size();
        }
        for (auto &e : links) {
            boundary += e.count == 1;
            nonManifold += e.count > 2;
            orientation += e.flipped;
        }
    }
};
void refine(Mesh &m, bool smooth) {
    qsizetype faces = 0;
    for (const auto &f : std::as_const(m.faces))
        faces += f.size();
    require(faces <= maxFaces, "Se superarían 400 000 caras en la pieza. Reduce los niveles.");
    Graph graph(m);
    require(!graph.nonManifold && !graph.repeated,
            "La subdivisión requiere aristas con una o dos caras distintas");
    const auto &src = std::as_const(m.points);
    int n = src.size(), firstEdge = n + graph.centers.size();
    QList<V> out = src;
    out.reserve(firstEdge + graph.links.size());
    out += graph.centers;
    struct Ring {
        V sumFaces, sumEdges, border;
        int count = 0, open = 0, incidents = 0;
    };
    QList<Ring> rings(n);
    for (const auto &e : graph.links) {
        V mid = (src[e.a] + src[e.b]) * .5f;
        bool open = e.count == 1;
        out.append(smooth && !open ? (mid * 2 + graph.centers[e.first] + graph.centers[e.second]) * .25f
                                   : mid);
        for (int i : {e.a, e.b}) {
            auto &r = rings[i];
            r.count++;
            r.sumEdges += mid;
            if (open) {
                r.open++;
                r.border += src[i == e.a ? e.b : e.a];
            }
        }
    }
    QList<Face> quads;
    quads.reserve(faces);
    for (int k = 0; k < m.faces.size(); k++) {
        const auto &f = m.faces.at(k);
        auto edge = [&](int i) {
            return firstEdge + graph.index.value(std::minmax(f[i], f[(i + 1) % f.size()]));
        };
        int prev = edge(f.size() - 1);
        for (int j = 0; j < f.size(); j++) {
            auto &r = rings[f[j]];
            r.sumFaces += graph.centers[k];
            r.incidents++;
            int next = edge(j);
            quads.append({f[j], next, n + k, prev});
            prev = next;
        }
    }
    if (smooth)
        for (int i = 0; i < n; i++) {
            const auto &r = rings[i];
            float count = r.count;
            // Cubic boundary rule. Pin isolated points and ambiguous junctions.
            if (r.open == 2 && r.incidents + 1 == r.count)
                out[i] = (6 * src[i] + r.border) / 8;
            else if (!r.open && count >= 3 && r.incidents == r.count)
                out[i] = ((r.sumFaces + 2 * r.sumEdges) / count + (count - 3) * src[i]) / count;
        }
    m.points = std::move(out);
    m.faces = std::move(quads);
}
// Use the original diagonal as the fan triangulation so that even a mildly curved
// pair keeps its original rendered surface.
int opposite(const Face &f, const Link &e) {
    for (int i : f)
        if (i != e.a && i != e.b)
            return i;
    return -1;
}
void pairTriangles(Mesh &m, double degrees) {
    require(degrees >= 0 && degrees <= 90, "Ángulo fuera de rango (0–90°)");
    Graph graph(m);
    struct Candidate {
        float cost;
        int first, second;
        Face quad;
    };
    QList<Candidate> list;
    const auto &points = std::as_const(m.points);
    for (const auto &e : graph.links) {
        if (e.count != 2 || e.flipped || e.first == e.second)
            continue;
        const auto &f = m.faces.at(e.first);
        const auto &g = m.faces.at(e.second);
        if (f.size() != 3 || g.size() != 3)
            continue;
        int c = opposite(f, e), d = opposite(g, e);
        if (c < 0 || d < 0 || c == d)
            continue;
        Face quad{e.a, d, e.b, c};
        auto normal = [&](int j) {
            auto n = V::crossProduct(points[e.b] - points[e.a], points[j] - points[e.a]);
            return n.lengthSquared() > 1e-24f ? n / n.length() : V();
        };
        auto n = normal(c), other = -normal(d);
        float dot = V::dotProduct(n, other);
        if (n.isNull() || other.isNull() || dot + 1.e-6 < std::cos(qDegreesToRadians(degrees)))
            continue;
        float cost = 1 - dot;
        bool convex = true;
        for (int i = 0; i < 4; i++) {
            auto u = points[quad[(i + 1) % 4]] - points[quad[i]],
                 v = points[quad[(i + 3) % 4]] - points[quad[i]];
            if (V::dotProduct(V::crossProduct(u, v), n + other) <= 0) {
                convex = false;
                break;
            }
            cost += std::abs(V::dotProduct(u, v)) / (u.length() * v.length());
        }
        if (convex)
            list.append({cost, e.first, e.second, quad});
    }
    std::stable_sort(list.begin(), list.end(),
                     [](const auto &a, const auto &b) { return a.cost < b.cost; });
    for (auto &pair : list) {
        auto &f = m.faces[pair.first];
        auto &g = m.faces[pair.second];
        if (f.size() == 3 && g.size() == 3) {
            f = pair.quad;
            g.clear();
        }
    }
    auto removed = m.faces.removeIf([](const Face &f) { return f.isEmpty(); });
    require(removed, "No hay triángulos compatibles con este ángulo");
}
void weld(Mesh &m) {
    QHash<std::pair<float, std::pair<float, float>>, int> ids;
    QList<V> points;
    QList<int> remap;
    for (auto p : std::as_const(m.points)) {
        auto key = std::pair{p.x(), std::pair{p.y(), p.z()}};
        int id = ids.value(key, -1);
        if (id < 0) {
            id = points.size();
            ids.insert(key, id);
            points << p;
        }
        remap << id;
    }
    require(points.size() < m.points.size(), "No hay vértices coincidentes");
    for (auto &f : m.faces) {
        QSet<int> seen;
        for (int &i : f) {
            i = remap[i];
            require(!seen.contains(i), "La unión colapsaría una cara");
            seen.insert(i);
        }
    }
    m.points = points;
    Graph graph(m);
    require(!graph.nonManifold && !graph.orientation, "La unión crearía aristas incompatibles");
}
} // namespace
void updateSurfaceNormals(Mesh &m) {
    m.normals.fill(V(), m.points.size());
    const auto &points = std::as_const(m.points);
    for (const auto &f : std::as_const(m.faces)) {
        V n;
        auto origin = points[f.first()];
        for (int j = 2; j < f.size(); j++)
            n += V::crossProduct(points[f[j - 1]] - origin, points[f[j]] - origin);
        for (int i : f)
            m.normals[i] += n;
    }
    for (auto &n : m.normals) {
        auto len = n.length();
        if (len > 0)
            n /= len;
    }
}
void subdivideSurface(Mesh &mesh, const QList<V> &offsets, float scale) {
    refine(mesh, true);
    if (!offsets.isEmpty()) {
        require(offsets.size() == mesh.points.size(), "Capa incompatible con la base");
        for (int k = 0; k < offsets.size(); ++k)
            mesh.points[k] += offsets[k] * scale;
    }
    updateSurfaceNormals(mesh);
}
J topologyStats(const Mesh &m) {
    Graph g(m);
    int tris = 0, quads = 0;
    qsizetype next = 0;
    for (auto &f : m.faces) {
        tris += f.size() == 3;
        quads += f.size() == 4;
        next += f.size();
    }
    return {{"object", m.name},
            {"vertices", m.points.size()},
            {"faces", m.faces.size()},
            {"edges", g.links.size()},
            {"triangles", tris},
            {"quads", quads},
            {"ngons", m.faces.size() - tris - quads},
            {"boundary", g.boundary},
            {"nonManifold", g.nonManifold},
            {"orientation", g.orientation},
            {"nextFaces", next}};
}
J topologyCommand(Scene &s, const J &j) {
    auto &m = s.active();
    const auto cmd = j["command"].toString();
    if (cmd == "topology.quad")
        return addQuad(s, j);
    if (cmd == "topology.stats")
        return topologyStats(m);
    require(m.visible, "La pieza está oculta");
    if (cmd == "topology.project")
        return reproject(s);
    Mesh result = m;
    if (cmd == "topology.subdivide") {
        QString method = j.value("method").toString("catmull_clark");
        require(method == "catmull_clark" || method == "linear", "Método desconocido");
        int levels = j.contains("levels") ? j["levels"].toInt() : 1;
        require(levels >= 1 && levels <= 3, "Elige entre 1 y 3 niveles");
        for (int i = 0; i < levels; i++)
            refine(result, method == "catmull_clark");
    } else if (cmd == "topology.quads") {
        pairTriangles(result, j.contains("angle") ? j["angle"].toDouble(-1) : 25);
    } else if (cmd == "topology.weld") {
        weld(result);
    } else
        require(false, "Comando de topología desconocido");
    result.update();
    // Pairing triangles can change generated facial surfaces without moving any
    // vertices. Bake them before the next expression can replace the new faces.
    if ((!s.anatomy.identity.isEmpty() || !s.anatomy.outfit.isEmpty() ||
         !s.anatomy.hair.locks.empty()) &&
        s.selection.object > 0 && m.faces != result.faces)
        s.anatomy = {};
    m = std::move(result);
    s.selection.vertices.clear();
    return topologyStats(m);
}
} // namespace deylam
