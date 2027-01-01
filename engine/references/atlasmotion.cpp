#include "rig/strain.h"
#include "references/atlas.h"
#include "animation/motion.h"
#include "anatomy/anatomy.h"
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

struct Stress {
    qint64 affected = 0, collapsed = 0;
    void add(const StrainCount &c) {
        affected += c.compressed + c.stretched;
        collapsed += c.collapsed;
    }
    bool betterThan(const Stress &other) const {
        return collapsed <= other.collapsed && affected <= other.affected &&
               (collapsed < other.collapsed || affected < other.affected);
    }
};
struct Scan {
    Stress total;
    std::array<Stress, correctiveRegions.size()> zones{};
    int peak = 0;
};
Scan scan(const Scene &s) {
    auto rig = skeleton(s);
    const auto &mesh = s.meshes.first();
    StrainProbe probe;
    probe.bind(rig, mesh, bindSkin(rig, mesh), true);
    Scan result;
    for (const auto &pose : sampleClip(rig, s.motion)) {
        auto frame = probe.evaluate(pose);
        int peak = 0;
        // The toe driver includes the ankle transition. The five correction
        // sliders and the six strain regions do not have the same order.
        constexpr int driver[]{0, 1, 2, 4, 4, 3};
        for (int k = 0; k < int(frame.size()); k++) {
            result.total.add(frame[k]);
            result.zones[driver[k]].add(frame[k]);
            peak += frame[k].collapsed;
        }
        result.peak = std::max(result.peak, peak);
    }
    return result;
}
J correct(Scene &s, const J &j) {
    require(motionReady(s) && duration(s.motion) > 0 && s.motion.preserveVolume,
            "Activa los pesos con conservación de volumen en el clip");
    require(!j.contains("preview") || j["preview"].isBool(), "preview requiere un booleano");
    auto study = characterPreview(s);
    auto &amounts = study.motion.correctives;
    auto original = amounts, proposal = original;
    auto baseline = scan(study);
    auto best = baseline.zones;
    for (int value : {0, 50, 100}) {
        amounts.fill(value);
        if (amounts == original)
            continue;
        auto sample = scan(study);
        for (size_t k = 0; k < best.size(); k++)
            if (sample.zones[k].betterThan(best[k])) {
                best[k] = sample.zones[k];
                proposal[k] = value;
            }
    }
    amounts = proposal;
    auto combined = proposal == original ? baseline : scan(study);
    bool accept = combined.total.betterThan(baseline.total) && combined.peak <= baseline.peak;
    for (size_t k = 0; k < best.size(); k++)
        accept &= combined.zones[k].collapsed <= baseline.zones[k].collapsed;
    bool apply = accept && !j["preview"].toBool();
    if (apply)
        s.motion.correctives = proposal;
    J settings;
    for (size_t k = 0; k < proposal.size(); k++)
        settings[correctiveRegions[k]] = accept ? proposal[k] : original[k];
    auto stats = [](const Scan &x) {
        return J{
            {"affected", x.total.affected}, {"collapsed", x.total.collapsed}, {"peakCollapsed", x.peak}};
    };
    return {{"before", stats(baseline)}, {"after", stats(accept ? combined : baseline)},
            {"accepted", accept},        {"applied", apply},
            {"values", settings},        {"frames", duration(s.motion)}};
}
} // namespace
J validateAtlas(const Scene &s, bool suite, const ReviewProgress &progress) {
    require(motionReady(s) && duration(s.motion) > 0, "Crea una pose o animación antes de validar");
    QList<Motion> clips{s.motion};
    if (suite) {
        // Exercise the same binding under standard motion on disposable clips.
        for (QString clip : {"walk", "run"}) {
            Scene copy = s;
            execute(copy, {{"command", "motion.create"}, {"clip", clip}});
            copy.motion.preserveVolume = s.motion.preserveVolume;
            copy.motion.dualQuaternion = s.motion.dualQuaternion;
            copy.motion.correctives = s.motion.correctives;
            copy.motion.rig.ground = true;
            copy.motion.footLock = true;
            clips << copy.motion;
        }
    }
    int total = 0, offset = 0, alerts = 0;
    for (const auto &m : clips)
        total += duration(m);
    A reports;
    for (const auto &m : clips) {
        Scene copy = s;
        copy.motion = m;
        auto report = motionQuality(
            copy, true, [&](int f, int) { return !progress || progress(offset + f, total); });
        if (report.isEmpty())
            return {};
        report["source"] = offset ? "test" : "active";
        reports << report;
        offset += duration(m);
        alerts += report["alertFrames"].toInt();
    }
    return {{"clips", reports}, {"frameCount", total}, {"alertFrames", alerts}};
}
J atlasMotion(Scene &s, const J &j) {
    const auto cmd = j["command"].toString();
    if (cmd == "atlas.validate") {
        require(!j.contains("suite") || j["suite"].isBool(), "suite requiere un booleano");
        return validateAtlas(s, j["suite"].toBool());
    }
    if (cmd == "atlas.weights")
        return bindAtlas(s);

    if (cmd == "atlas.correct")
        return correct(s, j);
    throw std::runtime_error("Comando de atlas desconocido");
}
} // namespace deylam
