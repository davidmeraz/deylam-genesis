#include "rig/strain.h"
#include "anatomy/anatomy.h"

namespace deylam {
namespace {
int regionAt(const Rig &rig, V p) {
    const bool left = p.x() > 0;
    const int arm = left ? ArmL : ArmR;
    const int foot = left ? FootL : FootR;
    const float unit = rig[Head].y() / 1.574f;
    if (p.distanceToPoint(rig[arm]) < .11f * unit)
        return 0;
    if (p.distanceToPoint(rig[arm + 1]) < .11f * unit)
        return 1;
    if (p.distanceToPoint(rig[foot - 1]) < .14f * unit)
        return 2;
    if (p.y() < rig[foot].y() + .11f * unit)
        return p.z() > rig[toeJoint(left ? 0 : 5)].z() - .02f * unit ? 4 : 3;
    if (p.distanceToPoint(rig[foot - 2]) < .145f * unit)
        return 5;
    return -1;
}
float area(V a, V b, V c) { return V::crossProduct(b - a, c - a).length(); }
} // namespace

void StrainProbe::bind(const Rig &rig, const Mesh &body, const QList<Skin> &weights, bool full) {
    triangles.clear();
    vertices.clear();
    require(weights.size() == body.points.size(), "Faltan pesos para medir la piel");
    const auto mat = body.transform.matrix();
    // Adjacent triangles share weighted vertices. Evaluate each distinct point
    // once per pose, also for the exhaustive review of a subdivided character.
    QList<int> index(body.points.size(), -1);
    auto store = [&](int id, V point) {
        if (index[id] == -1) {
            index[id] = vertices.size();
            vertices.append({point, weights.at(id)});
        }
        return index[id];
    };
    const int count = full ? body.faces.size() : std::min<qsizetype>(8192, body.faces.size());
    for (int i = 0; i < count; ++i) {
        const auto &face = body.faces.at((2 * i + 1) * body.faces.size() / (2 * count));
        auto vertex = [&](int k) { return mat.map(body.points.at(face.at(k))); };
        for (int k = 2; k < face.size(); ++k) {
            auto a = vertex(0), b = vertex(k - 1), c = vertex(k);
            int region = regionAt(rig, (a + b + c) / 3);
            float original = area(a, b, c);
            if (region >= 0 && original > 1.e-10f)
                triangles.append(
                    {{store(face[0], a), store(face[k - 1], b), store(face[k], c)}, original, region});
        }
    }
}
StrainReport StrainProbe::evaluate(const Pose &pose) const {
    StrainReport result{};
    QList<V> positions;
    positions.reserve(vertices.size());
    for (const auto &v : vertices)
        positions.append(v.position(pose));
    for (const auto &triangle : triangles) {
        auto [a, b, c] = triangle.indices;
        float scale = area(positions.at(a), positions.at(b), positions.at(c)) / triangle.area;
        auto &region = result[triangle.region];
        ++region.samples;
        region.compressed += scale < .7f;
        region.stretched += scale > 1.3f;
        region.collapsed += scale < .3f;
    }
    return result;
}
J motionStrain(const Scene &s, int frame) {
    const auto preview = characterPreview(s);
    const auto rig = skeleton(preview);
    const auto &body = preview.meshes.first();
    StrainProbe probe;
    probe.bind(rig, body, bindSkin(rig, body));
    const auto report = probe.evaluate(sampleClip(rig, s.motion).at(frame));
    J regions;
    for (int i = 0; i < int(report.size()); ++i) {
        const auto &zone = report[i];
        regions[strainRegions[i]] = J{{"samples", zone.samples},
                                      {"compressed", zone.compressed},
                                      {"stretched", zone.stretched},
                                      {"collapsed", zone.collapsed}};
    }
    return {{"frame", frame}, {"threshold", .3}, {"regions", regions}};
}
} // namespace deylam
