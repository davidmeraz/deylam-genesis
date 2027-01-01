#include "modeling/sculpt.h"
#include "modeling/field.h"
#include "modeling/topology.h"

namespace deylam {
Sculpt::Sculpt(const Mesh &m, QList<float> weights)
    : mask(std::move(weights)), adjacent(m.points.size()) {
    require(mask.empty() || mask.size() == m.points.size(), "Máscara de escultura incompatible");
    QHash<std::pair<float, std::pair<float, float>>, int> first;
    for (int i = 0; i < m.points.size(); i++) {
        auto p = m.points[i];
        auto key = std::pair{p.x(), std::pair{p.y(), p.z()}};
        int id = first.value(key, i);
        if (id == i) {
            first.insert(key, i);
            representatives << i;
        }
        group << id;
    }
    for (auto &face : m.faces)
        for (int j = 0; j < face.size(); j++) {
            int a = group[face[j]], b = group[face[(j + 1) % face.size()]];
            if (a == b)
                continue;
            if (!adjacent[a].contains(b)) {
                adjacent[a] << b;
                adjacent[b] << a;
            }
        }
}
static V reflect(V p) { return {-p.x(), p.y(), p.z()}; }
int Sculpt::apply(Mesh &m, const Dab &d) const {
    require(m.visible, "La malla está oculta");
    require(d.radius > 0 && d.radius <= 1e6 && d.strength >= 0 && d.strength <= 1,
            "Radio o intensidad inválidos");
    if (!d.strength)
        return 0;
    // Measure the footprint in scene units and mirror across the object's local X plane.
    const auto mat = m.transform.matrix();
    bool valid = false;
    const auto inverse = mat.inverted(&valid);
    require(valid, "Transformación singular");
    const auto nm = inverse.transposed();
    const auto &points = std::as_const(m.points);
    QList<V> ns(points.size()), deltas(points.size());
    for (int i = 0; i < group.size(); i++)
        ns[group[i]] += m.normals[i];
    for (int i : representatives)
        ns[i] = nm.mapVector(ns[i]).normalized();
    QList<float> weights(points.size());
    for (int pass = 0; pass <= (d.mirror ? 1 : 0); pass++) {
        V center = pass ? reflect(d.center) : d.center;
        float nearest = d.radius * d.radius;
        int seed = -1;
        for (int i : representatives) {
            float dist = mat.mapVector(points[i] - center).lengthSquared();
            if (dist < nearest) {
                seed = i;
                nearest = dist;
            }
        }
        if (seed < 0)
            continue;
        // Only traverse the connected patch under the brush. Avoid the back of thin surfaces.
        QList<int> queue{seed};
        QList<bool> seen(points.size(), false);
        seen[seed] = true;
        V avg, normal;
        float total = 0;
        QList<std::pair<int, float>> patch;
        for (int k = 0; k < queue.size(); k++) {
            int i = queue[k];
            float t = mat.mapVector(points[i] - center).length() / d.radius;
            if (t >= 1 || V::dotProduct(ns[seed], ns[i]) < 0)
                continue;
            float w = (1 - t) * (1 - t) * (1 + 2 * t);
            patch.append({i, w});
            total += w;
            avg += (points[i] - center) * w;
            normal += ns[i] * w;
            for (int j : adjacent[i])
                if (!seen[j]) {
                    seen[j] = true;
                    queue << j;
                }
        }
        if (!total)
            continue;
        avg = center + avg / total;
        normal.normalize();
        for (auto [i, weight] : patch) {
            if (weight <= weights[i])
                continue;
            weights[i] = weight;
            V delta;
            float sign = d.invert ? -1 : 1;
            switch (d.brush) {
            case Brush::Draw:
                delta = inverse.mapVector(normal * (d.radius * .12f * sign));
                break;
            case Brush::Volume: {
                // Blend a buried sphere into the local surface, projecting
                // along the brush axis to avoid spreading opposing slopes.
                V q = mat.mapVector(points[i] - center) + normal * (sign * .86f * d.radius);
                float sdf = smoothUnion(0, q.length() - d.radius, .28f * d.radius);
                delta = inverse.mapVector(normal * (-sign * std::max(sdf, -.2f * d.radius)));
                break;
            }
            case Brush::Inflate:
                delta = inverse.mapVector(ns[i] * (d.radius * .12f * sign));
                break;
            case Brush::Smooth:
                if (!adjacent[i].empty()) {
                    for (int j : adjacent[i])
                        delta += points[j] - points[i];
                    delta /= adjacent[i].size();
                }
                break;
            case Brush::Flatten:
                delta =
                    inverse.mapVector(normal * V::dotProduct(mat.mapVector(avg - points[i]), normal));
                break;
            case Brush::Pinch: {
                V toward = mat.mapVector(center - points[i]);
                delta =
                    inverse.mapVector((toward - normal * V::dotProduct(toward, normal)) * .35f * sign);
                break;
            }
            case Brush::Grab:
                delta = pass ? reflect(d.offset) : d.offset;
                // On the mirror plane both passes have identical weights. Keep only tangential motion.
                if (d.mirror && std::abs(d.center.x()) < 1e-6f)
                    delta.setX(0);
                break;
            }
            delta *= d.strength * weight;
            if (d.mirror && std::abs(points[i].x()) < 1e-6f)
                delta.setX(0);
            deltas[i] = delta;
        }
    }
    int changed = 0;
    for (int i = 0; i < group.size(); i++) {
        auto delta = deltas[group[i]];
        if (!mask.empty())
            delta *= mask[i];
        if (delta.lengthSquared() > 0) {
            m.points[i] += delta;
            changed++;
        }
    }
    if (changed)
        updateSurfaceNormals(m);
    return changed;
}
J sculptCommand(Mesh &m, J j, bool sym, QList<float> weights) {
    static const QStringList names{"draw", "inflate", "smooth", "flatten", "pinch", "grab", "volume"};
    int brush = names.indexOf(j["brush"].toString());
    require(brush >= 0, "Pincel desconocido");
    Dab d;
    d.brush = Brush(brush);
    d.center = vec(j["center"]);
    d.radius = j["radius"].toDouble(-1);
    require(!j.contains("strength") || j["strength"].isDouble(), "Intensidad no numérica");
    d.strength = j.value("strength").toDouble(.4);
    d.mirror = j.value("symmetry").toBool(sym);
    d.invert = j.value("invert").toBool();
    if (d.brush == Brush::Grab)
        d.offset = vec(j["offset"]);
    int n = Sculpt(m, std::move(weights)).apply(m, d);
    return {{"modified", n}, {"object", m.name}};
}
} // namespace deylam
