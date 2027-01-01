#include "project/newcharacter.h"
#include "project/pieces.h"
#include "anatomy/reach.h"
#include "references/atlas.h"
#include "references/intelligence.h"
#include "animation/motion.h"
#include "appearance/celestial.h"
#include "wardrobe/atelier.h"
#include "appearance/strands.h"
#include "appearance/identity.h"
#include "scene.h"
#include "anatomy/anatomy.h"
#include "modeling/topology.h"
#include "modeling/sculpt.h"
#include "modeling/potion.h"
#include "modeling/staff.h"
#include <QFileInfo>
#include <QQuaternion>
#include <algorithm>
#include <map>
#include <numbers>
#include <numeric>
namespace deylam {
V vec(QJsonValue v) {
    auto a = v.toArray();
    require(a.size() == 3, "Se requieren tres coordenadas");
    for (auto c : a)
        require(c.isDouble() && std::abs(c.toDouble()) < 1e8, "Coordenada inválida");
    return V(a[0].toDouble(), a[1].toDouble(), a[2].toDouble());
}
QMatrix4x4 Transform::matrix() const {
    QMatrix4x4 m;
    m.translate(position);
    m.rotate(QQuaternion::fromEulerAngles(rotation));
    m.scale(scale);
    return m;
}
J Mesh::update() {
    normals = QList<V>(points.size());
    // Group every edge under its lower vertex. Each group stays tiny, so counting
    // the faces around an edge needs no hash table.
    std::vector<int> first(points.size() + 1);
    std::vector<bool> used(points.size());
    int bad = 0, non = 0, bound = 0, isolated = 0;
    for (const auto &f : std::as_const(faces)) {
        require(f.size() >= 3, "Polígono incompleto");
        V n;
        for (int i = 0; i < f.size(); i++) {
            int a = f[i], b = f[(i + 1) % f.size()];
            require(a >= 0 && b >= 0 && a < points.size() && b < points.size(), "Índice fuera de malla");
            used[a] = true;
            ++first[std::min(a, b) + 1];
            n += V::crossProduct(points[a] - points[f[0]], points[b] - points[f[0]]);
        }
        if (n.lengthSquared() < 1e-24f)
            bad++;
        for (int i : f)
            normals[i] += n;
    }
    for (auto &n : normals) {
        auto l = n.length();
        if (l > 0)
            n /= l;
    }
    std::partial_sum(first.begin(), first.end(), first.begin());
    std::vector<int> upper(first.back()), next(first.begin(), first.end() - 1);
    for (const auto &f : std::as_const(faces))
        for (int i = 0; i < f.size(); i++) {
            const auto [low, high] = std::minmax(f[i], f[(i + 1) % f.size()]);
            upper[next[low]++] = high;
        }
    for (int i = 0; i < points.size(); i++) {
        isolated += !used[i];
        const auto end = upper.begin() + first[i + 1];
        std::sort(upper.begin() + first[i], end);
        for (auto it = upper.begin() + first[i]; it != end;) {
            const auto other = std::upper_bound(it, end, *it);
            non += other - it > 2;
            bound += other - it == 1;
            it = other;
        }
    }
    return {{"object", name},
            {"isolated", isolated},
            {"degenerate", bad},
            {"nonManifold", non},
            {"boundary", bound}};
}
// Keep ray parameters in world units even when the object uses nonuniform scaling.
SurfaceHit trace(const Scene &scene, V origin, V ray, int skip, const QList<int> &subset) {
    SurfaceHit hit;
    float closest = std::numeric_limits<float>::max();
    for (int i = 0; i < scene.meshes.size(); i++) {
        if (i == skip)
            continue;
        const auto &m = scene.meshes[i];
        if (!m.visible)
            continue;
        auto mat = m.transform.matrix();
        auto local = mat.inverted();
        auto o = local.map(origin), d = local.mapVector(ray);
        require(subset.empty() || subset.size() == m.points.size(), "Máscara de selección incompatible");
        for (auto &f : m.faces) {
            if (!subset.empty() &&
                std::any_of(f.begin(), f.end(), [&](int j) { return subset.at(j) < 0; }))
                continue;
            for (int j = 2; j < f.size(); j++) {
                V a = m.points[f[0]], b = m.points[f[j - 1]] - a, c = m.points[f[j]] - a;
                V p = V::crossProduct(d, c);
                float det = V::dotProduct(b, p);
                if (std::abs(det) < 1e-14)
                    continue;
                V t = o - a;
                float u = V::dotProduct(t, p) / det;
                if (u < 0 || u > 1)
                    continue;
                V q = V::crossProduct(t, b);
                float v = V::dotProduct(d, q) / det;
                if (v < 0 || u + v > 1)
                    continue;
                float depth = V::dotProduct(c, q) / det;
                if (depth > 0 && depth < closest) {
                    closest = depth;
                    hit = {i, o + d * depth, V::crossProduct(b, c).normalized()};
                }
            }
        }
    }
    return hit;
}
Mesh &Scene::active() {
    require(selection.object >= 0 && selection.object < meshes.size(), "Selecciona un objeto");
    return meshes[selection.object];
}
void Scene::append(Mesh m) {
    if (m.name.isEmpty())
        m.name = "Mesh";
    QString base = m.name;
    int i = 1;
    while (std::ranges::any_of(meshes, [&](auto &o) { return o.name == m.name; }))
        m.name = base + "." + QString::number(i++);
    m.update();
    selection = {int(meshes.size()), {}};
    meshes << m;
}
void Scene::frame(bool selected) {
    V lo(1e15, 1e15, 1e15), hi = -lo;
    for (int i = 0; i < meshes.size(); i++) {
        const Mesh &m = meshes.at(i);
        if (!m.visible || (selected && i != selection.object))
            continue;
        auto mat = m.transform.matrix();
        for (int j = 0; j < m.points.size(); j++) {
            if (selected && edit && !selection.vertices.isEmpty() && !selection.vertices.contains(j))
                continue;
            V p = mat.map(m.points[j]);
            for (int k = 0; k < 3; k++) {
                lo[k] = std::min(lo[k], p[k]);
                hi[k] = std::max(hi[k], p[k]);
            }
        }
    }
    if (lo.x() <= hi.x()) {
        cam.target = (lo + hi) / 2;
        V size = hi - lo;
        cam.span = std::max({size.x(), size.y(), size.z(), .035f}) * 1.28f;
    }
}
J Scene::stats() const {
    int v = 0, f = 0;
    A names;
    for (auto &m : meshes) {
        v += m.points.size();
        f += m.faces.size();
        names.append(m.name);
    }
    return {{"objects", names}, {"vertices", v}, {"faces", f}};
}
void History::record(Scene a, Scene b, QString label) {
    items.resize(cursor);
    items.append({a, b, label});
    if (items.size() > 40)
        items.removeFirst();
    cursor = items.size();
}
void History::step(Scene &s, int d) {
    require(d < 0 ? cursor > 0 : cursor < items.size(), "Fin del historial");
    auto cam = s.cam;
    auto style = s.style;
    bool quad = s.quad, grid = s.grid, axes = s.axes, guides = s.guides, sym = s.sym;
    int divisions = s.divisions;
    s = d < 0 ? items[--cursor].before : items[cursor++].after;
    s.cam = cam;
    s.style = style;
    s.quad = quad;
    s.grid = grid;
    s.axes = axes;
    s.guides = guides;
    s.divisions = divisions;
    s.sym = sym;
}
Mesh primitive(QString type) {
    Mesh m;
    m.name = type;
    if (type == "cube" || type == "plane") {
        for (float y : {-.5f, .5f}) {
            if (type == "plane")
                y = 0;
            m.points << V(-.5, y, -.5) << V(.5, y, -.5) << V(.5, y, .5) << V(-.5, y, .5);
            if (type == "plane")
                break;
        }
        if (type == "plane")
            m.faces = {{3, 2, 1, 0}};
        else
            m.faces = {{0, 1, 2, 3}, {7, 6, 5, 4}, {0, 4, 5, 1},
                       {1, 5, 6, 2}, {2, 6, 7, 3}, {3, 7, 4, 0}};
    } else {
        bool dense = type == "sculpt_sphere";
        bool sphere = dense || type == "sphere";
        require(sphere || type == "cylinder", "Primitiva desconocida");
        int N = dense ? 160 : 32;
        int rings = sphere ? N / 2 - 1 : 2;
        Face bottom, top;
        for (int j = 0; j < rings; j++) {
            double a = (j + 1) * std::numbers::pi / (N / 2);
            float y = sphere ? -.5 * cos(a) : j - .5, r = sphere ? .5 * sin(a) : .5;
            for (int i = 0; i < N; i++) {
                double t = i * 2 * std::numbers::pi / N;
                m.points << V(r * cos(t), y, r * sin(t));
                int b = j * N + i, c = j * N + (i + 1) % N;
                if (j)
                    m.faces.append({b - N, b, c, c - N});
                if (!j)
                    bottom << b;
                if (j == rings - 1)
                    top.prepend(b);
            }
        }
        if (sphere) {
            int b = m.points.size();
            m.points << V(0, -.5, 0) << V(0, .5, 0);
            for (int i = 0; i < N; i++) {
                int k = (i + 1) % N;
                m.faces.append({b, i, k});
                m.faces.append({b + 1, top[i], top[k]});
            }
        } else {
            m.faces << bottom << top;
        }
    }
    return m;
}
static QSet<int> indices(const Mesh &m, QJsonValue value) {
    require(value.isArray(), "Se requiere vertices");
    QSet<int> result;
    for (auto v : value.toArray()) {
        int i = v.toInt(-1);
        require(i >= 0 && i < m.points.size(), "Vértice inválido");
        result.insert(i);
    }
    return result;
}
// Use world-space bounds so rotated, mirrored and imported pieces also clear the scene.
static void placeBeside(const Scene &s, Mesh &piece) {
    if (s.meshes.isEmpty() || piece.points.isEmpty())
        return;
    auto boundsX = [](const Mesh &m) {
        const auto transform = m.transform.matrix();
        float lo = std::numeric_limits<float>::max(), hi = -lo;
        for (auto p : m.points) {
            const auto x = transform.map(p).x();
            lo = std::min(lo, x);
            hi = std::max(hi, x);
        }
        return std::pair{lo, hi};
    };
    const auto [lo, hi] = boundsX(piece);
    float right = -std::numeric_limits<float>::max();
    for (const auto &m : s.meshes)
        right = std::max(right, boundsX(m).second);
    if (right > -std::numeric_limits<float>::max())
        piece.transform.position += V(right - lo + std::max(.005f, (hi - lo) * .12f), 0, 0);
}

// Import a copy. Remap links after append has resolved all name collisions.
static void appendObjects(Scene &dest, const QString &file, bool compound) {
    require(dest.anatomy.profile.isEmpty(), "Importa la pieza en el espacio de Objetos");
    const auto source = load(file);
    const auto first = dest.meshes.size();
    if (!first && dest.celestial.empty())
        dest.celestial = source.celestial;
    QString group;
    if (compound) {
        const auto base = QFileInfo(file).completeBaseName();
        group = base;
        for (int n = 2; std::ranges::any_of(dest.meshes, [&](const Mesh &m) { return m.parent == group; }); ++n)
            group = base + "." + QString::number(n);
    }
    QMap<QString, QString> renamed;
    for (const auto &mesh : source.meshes) {
        dest.append(mesh);
        auto &added = dest.active();
        if (compound)
            added.parent = group;
        renamed.insert(mesh.name, added.name);
        dest.materials[added.name] = source.materials.contains(mesh.name)
            ? source.materials.value(mesh.name).toObject() : surface(source, mesh).settings();
    }
    for (auto i = first; i < dest.meshes.size(); ++i) {
        auto &mesh = dest.meshes[i];
        if (!mesh.source.isEmpty())
            mesh.source = renamed.value(mesh.source);
    }
}

J execute(Scene &s, J j) {
    QString cmd = j["command"].toString();
    if (cmd.startsWith("arms.") || cmd.startsWith("legs."))
        return reachCommand(s, j);
    if (cmd.startsWith("atlas."))
        return atlasCommand(s, j);
    if (cmd.startsWith("intelligence."))
        return intelligenceCommand(s, j);
    if (cmd.startsWith("motion."))
        return motionCommand(s, j);
    if (cmd.startsWith("celestial."))
        return celestialCommand(s, j);
    if (cmd.startsWith("atelier."))
        return atelierCommand(s, j);
    if (cmd.startsWith("strands."))
        return strandsCommand(s, j);
    if (cmd.startsWith("identity."))
        return identityCommand(s, j);
    if (cmd.startsWith("anatomy."))
        return anatomyCommand(s, j);
    if (cmd.startsWith("character."))
        return characterCommand(s, j);
    if (cmd.startsWith("piece."))
        return pieceCommand(s, j);
    if (cmd == "scene.stats")
        return s.stats();
    if (cmd == "scene.import") {
        require(j.contains("path") != j.contains("paths"), "Indica path o paths");
        const auto paths = j.contains("paths") ? j.value("paths").toArray() : A{j.value("path")};
        require(!paths.empty(), "Selecciona archivos para importar");
        Scene next = s;
        bool rig = false;
        for (const auto &item : paths) {
            const auto file = item.toString();
            require(!file.isEmpty(), "Ruta de importación vacía");
            const auto suffix = QFileInfo(file).suffix().toLower();
            if (suffix == "dgo" || suffix == "dgx") {
                appendObjects(next, file, suffix == "dgx");
            } else {
                bool hasRig = false;
                const auto models = loadModel(file, hasRig);
                for (const auto &mesh : models)
                    next.append(mesh);
                rig |= hasRig;
            }
        }
        next.frame();
        s = std::move(next);
        auto result = s.stats();
        if (rig)
            result["warning"] = "Importación estática. Se omiten huesos, animación y morphs.";
        return result;
    }
    if (cmd == "staff.create")
        return createStaff(s, j);
    if (cmd == "potion.create")
        return createPotion(s, j);
    if (cmd == "mesh.create") {
        const auto type = j["type"].toString();
        auto piece = primitive(type);
        const double size = j.value("size").toDouble(1);
        if (j.contains("size")) {
            require(j.value("size").isDouble() && size >= .01 && size <= 100, "Usa un tamaño entre 1 cm y 100 m");
            for (auto &p : piece.points)
                p *= float(size);
        }
        if (j.contains("name")) {
            piece.name = j["name"].toString().trimmed();
            require(!piece.name.isEmpty(), "Falta el nombre de la pieza");
        }
        if (j.value("beside").toBool()) {
            if (type != "plane")
                piece.transform.position.setY(float(size * .5));
            placeBeside(s, piece);
        }
        s.append(std::move(piece));
        s.frame();
        return s.stats();
    }
    if (cmd == "camera.set") {
        QString side = j["view"].toString();
        require(QStringList{"front", "back", "side", "sideRight", "top", "orbit"}.contains(side), "Vista inválida");
        s.cam.side = side;
        s.cam.ortho = side != "orbit";
        s.cam.yaw = side == "back" ? 180 : side == "side" ? 90 : side == "sideRight" ? -90 : side == "orbit" ? 25 : 0;
        s.cam.pitch = side == "top" ? 90 : side == "orbit" ? 13 : 0;
        return {};
    }
    if (cmd == "mesh.validate") {
        A r;
        for (auto &m : s.meshes)
            r.append(m.update());
        return {{"results", r}};
    }
    if (cmd == "object.transform") {
        require(s.anatomy.profile.isEmpty(), "Transforma el conjunto en Objetos");
        QSet<QString> names;
        for (const auto &name : j.value("objects").toArray()) {
            require(!name.toString().isEmpty(), "Nombre de objeto inválido");
            names.insert(name.toString());
        }
        require(!names.empty(), "Selecciona los objetos de la pieza");
        const V move = j.contains("offset") ? vec(j.value("offset")) : V{};
        const V turn = j.contains("rotation") ? vec(j.value("rotation")) : V{};
        const V scale = j.contains("scale") ? vec(j.value("scale")) : V(1, 1, 1);
        require(scale.x() > 0 && scale.y() > 0 && scale.z() > 0, "Escala inválida");
        // Use a common pivot in world space without merging or rewriting the meshes.
        Scene group;
        for (const auto &mesh : std::as_const(s.meshes))
            if (names.contains(mesh.name))
                group.meshes.append(mesh);
        require(group.meshes.size() == names.size(), "Objeto desconocido");
        group.frame();
        const auto center = group.cam.target;
        const auto rotation = QQuaternion::fromEulerAngles(turn);
        for (auto &mesh : s.meshes) {
            if (!names.contains(mesh.name))
                continue;
            auto &t = mesh.transform;
            t.position = center + move + rotation.rotatedVector((t.position - center) * scale);
            if (!turn.isNull())
                t.rotation = (rotation * QQuaternion::fromEulerAngles(t.rotation)).toEulerAngles();
            t.scale *= scale;
        }
        return {{"objects", int(names.size())}};
    }
    if (cmd == "object.duplicate" || cmd == "object.delete")
        require(s.anatomy.profile.isEmpty(), "Esta operación solo está disponible en Objetos");
    if (cmd == "object.delete" && j.contains("objects")) {
        const auto list = j["objects"].toArray();
        require(!list.empty() && !j.contains("object"), "Indica una lista de piezas");
        QSet<QString> names;
        for (const auto &item : list) {
            require(!item.toString().isEmpty(), "Nombre de pieza inválido");
            names.insert(item.toString());
        }
        int matches = 0;
        for (const auto &piece : std::as_const(s.meshes)) {
            if (names.contains(piece.name))
                ++matches;
            else
                require(!names.contains(piece.source), "La pieza se usa como superficie de retopología");
        }
        require(matches == names.size(), "Objeto desconocido");
        s.meshes.removeIf([&](const Mesh &piece) { return names.contains(piece.name); });
        for (const auto &name : names)
            s.materials.remove(name);
        s.selection = {};
        s.edit = false;
        return {{"removed", list}};
    }
    if (j.contains("object")) {
        int idx = -1;
        for (int i = 0; i < s.meshes.size(); i++)
            if (s.meshes.at(i).name == j["object"].toString())
                idx = i;
        require(idx != -1, "Objeto desconocido");
        if (idx != s.selection.object)
            s.selection = {idx, {}};
    }
    if (cmd.startsWith("topology."))
        return topologyCommand(s, j);
    auto &m = s.active();
    if (cmd == "object.duplicate") {
        auto copy = m;
        copy.source.clear(); // A translated copy is no longer projected on its source.
        copy.visible = true;
        const auto material = surface(s, m).settings();
        placeBeside(s, copy);
        s.append(std::move(copy));
        const auto name = s.active().name;
        s.materials[name] = material;
        s.edit = false;
        s.frame();
        return {{"selected", name}};
    }
    if (cmd == "object.delete") {
        const auto name = m.name;
        require(std::ranges::none_of(std::as_const(s.meshes), [&](const Mesh &other) {
            return other.source == name;
        }), "La pieza se usa como superficie de retopología");
        s.materials.remove(name);
        s.meshes.removeAt(s.selection.object);
        s.selection = {};
        s.edit = false;
        return {{"removed", name}};
    }
    if (cmd == "sculpt.dab")
        return sculptCommand(m, j, s.sym);
    if (j.contains("vertices"))
        s.selection.vertices = indices(m, j["vertices"]);
    if (cmd == "scene.select") {
        s.edit = j.contains("vertices");
        return {{"selected", m.name}};
    }
    if (cmd == "object.set") {
        auto &t = m.transform;
        if (j.contains("position"))
            t.position = vec(j["position"]);
        if (j.contains("rotation"))
            t.rotation = vec(j["rotation"]);
        if (j.contains("scale")) {
            V scale = vec(j["scale"]);
            for (int i = 0; i < 3; i++)
                require(std::abs(scale[i]) >= .0001, "Escala nula");
            t.scale = scale;
        }
        if (j.contains("visible"))
            m.visible = j["visible"].toBool();
        return {};
    }
    require(cmd == "mesh.move_vertices" || cmd == "mesh.transform", "Comando desconocido");
    auto set = s.selection.vertices;
    require(!set.empty(), "Selecciona vértices");
    V center;
    for (int i : set)
        center += m.points[i];
    center /= set.size();
    Transform t;
    t.position = vec(j["offset"]);
    if (j.contains("rotation"))
        t.rotation = vec(j["rotation"]);
    if (j.contains("scale"))
        t.scale = vec(j["scale"]);
    bool sym = j["symmetry"].toBool(s.sym);
    constexpr float eps = .0001f;
    using Key = std::array<long, 3>;
    auto key = [](V p) -> Key {
        return {lround(p.x() / eps), lround(p.y() / eps), lround(p.z() / eps)};
    };
    std::map<Key, QList<int>> lookup;
    if (sym)
        for (int i = 0; i < m.points.size(); i++)
            lookup[key(m.points[i])] << i;
    // Use the original mesh for mirror queries and apply a selected pair only once.
    auto old = m.points;
    QSet<int> done;
    A unmatched;
    auto order = set.values();
    std::sort(order.begin(), order.end(), [&](int a, int b) { return old[a].x() > old[b].x(); });
    auto mat = t.matrix();
    for (int i : order) {
        if (done.contains(i))
            continue;
        V p = old[i], q = center + mat.map(p - center);
        if (sym) {
            if (std::abs(p.x()) < eps)
                q.setX(0);
            else {
                p.setX(-p.x());
                auto k = key(p);
                bool found = false;
                for (int x = -1; x <= 1; x++)
                    for (int y = -1; y <= 1; y++)
                        for (int z = -1; z <= 1; z++) {
                            auto it = lookup.find({k[0] + x, k[1] + y, k[2] + z});
                            if (it == lookup.end())
                                continue;
                            for (int b : it->second)
                                if ((old[b] - p).length() < eps) {
                                    m.points[b] = V(-q.x(), q.y(), q.z());
                                    done.insert(b);
                                    found = true;
                                }
                        }
                if (!found)
                    unmatched.append(i);
            }
        }
        m.points[i] = q;
        done.insert(i);
    }
    m.update();
    return {{"unmatched", unmatched}};
}
} // namespace deylam
