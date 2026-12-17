#include "atlas.h"
#include "motion.h"
#include "anatomy.h"
#include <numeric>

namespace deylam {
namespace {
double enclosed(const Mesh &body, const QList<V> &points) {
    double sum = 0;
    // Sum signed tetrahedra so shared interior faces cancel.
    for (const auto &face : body.faces) {
        auto a = points.at(face[0]);
        for (int j = 2; j < face.size(); j++)
            sum += V::dotProduct(a, V::crossProduct(points.at(face[j - 1]), points.at(face[j])));
    }
    return std::abs(sum) / 6;
}
J bindAtlas(Scene &s) {
    require(motionReady(s) && duration(s.motion) > 0, "Crea primero una base y una pose");
    Scene study = characterPreview(s);
    auto &m = study.motion;
    m.rig.autoFit = m.rig.twist = m.rig.adaptiveFeet = true;
    m.preserveVolume = true;
    if (!m.rig.muscle)
        m.rig.muscle = 45;
    const auto &mesh = study.meshes.first();
    auto rig = skeleton(study);
    const auto skin = bindSkin(rig, mesh);
    int blended = 0;
    require(skin.size() == mesh.points.size(), "Faltan pesos de piel");
    for (const auto &w : skin) {
        require(std::accumulate(w.weights.begin(), w.weights.end(), 0) == 255, "Pesos sin normalizar");
        int influences = 0;
        for (int k = 0; k < 4; k++)
            if (w.weights[k]) {
                require(w.joints[k] < rig.jointCount(), "Peso fuera de la paleta");
                ++influences;
            }
        blended += influences > 1;
    }
    const auto matrix = mesh.transform.matrix();
    QList<V> rest;
    for (auto p : mesh.points)
        rest << matrix.map(p);
    auto base = enclosed(mesh, rest);
    require(base > 1.e-6, "Volumen de reposo inválido");
    QList<V> posed(rest.size());
    double best = 1e9;
    A trials;
    for (int mix : {0, 38, 70, 100}) {
        rig.dualMix = mix * .01f;
        double worst = 0;
        for (const auto &pose : {legTestPose(rig, 3), legTestPose(rig, 5), armTestPose(rig, 4)}) {
            for (int k = 0; k < rest.size(); k++)
                posed[k] = SkinPoint{rest.at(k), skin.at(k)}.position(pose);
            auto error = std::abs(1 - enclosed(mesh, posed) / base) * 100;
            require(std::isfinite(error), "Volumen fuera de rango");
            worst = std::max(worst, error);
        }
        trials << J{{"dualQuaternion", mix}, {"maxDeltaPct", worst}};
        if (worst < best) {
            best = worst;
            m.dualQuaternion = mix;
        }
    }
    s.motion = m;
    return {{"vertices", skin.size()}, {"blended", blended},  {"litres", base * 1000},
            {"trials", trials},        {"maxDeltaPct", best}, {"dualQuaternion", m.dualQuaternion}};
}

} // namespace
J atlasMotion(Scene &s, const J &j) {
    const auto cmd = j["command"].toString();
    if (cmd == "atlas.weights")
        return bindAtlas(s);

    throw std::runtime_error("Comando de atlas desconocido");
}
} // namespace deylam
