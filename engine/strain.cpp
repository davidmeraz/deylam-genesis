#include "strain.h"
#include "anatomy.h"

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
    return -1;
}
float area(V a, V b, V c) { return V::crossProduct(b - a, c - a).length(); }
} // namespace

void StrainProbe::bind(const Rig &rig, const Mesh &body, const QList<Skin> &weights) {
    triangles.clear();
    require(weights.size() == body.points.size(), "Faltan pesos para medir la piel");
    const auto mat = body.transform.matrix();
    const int count = std::min<qsizetype>(8192, body.faces.size());
    for (int i = 0; i < count; ++i) {
        const auto &face = body.faces.at((2 * i + 1) * body.faces.size() / (2 * count));
        auto vertex = [&](int k) {
            int id = face.at(k);
            return SkinPoint{mat.map(body.points.at(id)), weights.at(id)};
        };
        for (int k = 2; k < face.size(); ++k) {
            auto a = vertex(0), b = vertex(k - 1), c = vertex(k);
            int region = regionAt(rig, (a.point + b.point + c.point) / 3);
            float original = area(a.point, b.point, c.point);
            if (region >= 0 && original > 1.e-10f)
                triangles.append({{a, b, c}, original, region});
        }
    }
}
StrainReport StrainProbe::evaluate(const Pose &pose) const {
    StrainReport result{};
    for (const auto &triangle : triangles) {
        auto moved = [&](int i) { return triangle.vertices[i].position(pose); };
        float scale = area(moved(0), moved(1), moved(2)) / triangle.area;
        auto &region = result[triangle.region];
        ++region.samples;
        region.compressed += scale < .7f;
        region.stretched += scale > 1.3f;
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
        regions[strainRegions[i]] =
            J{{"samples", zone.samples}, {"compressed", zone.compressed}, {"stretched", zone.stretched}};
    }
    return {{"frame", frame}, {"threshold", .3}, {"regions", regions}};
}
} // namespace deylam
