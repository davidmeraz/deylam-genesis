#include "project/formats.h"
#include "animation/blend.h"
#include "project/pieces.h"
#include "animation/cliptime.h"
#include "animation/locomotion.h"
namespace deylam {
namespace {
void configure(Motion &m, const J &j) {
    auto &l = m.layer;
    for (auto it = j.constBegin(); it != j.constEnd(); ++it) {
        const auto k = it.key();
        const auto v = it.value();
        if (k == "mode") {
            require(v == "mix" || v == "window" || v == "transition", "Modo de mezcla desconocido");
            l.mode = v.toString();
        } else if (k == "scope") {
            require(v == "upper" || v == "lower" || v == "arms" || v == "full",
                    "Zona de mezcla desconocida");
            l.scope = v.toString();
        } else if (k == "amount") {
            l.amount = v.toInt(-1);
            require(l.amount >= 0 && l.amount <= 100, "Peso de mezcla fuera de 0–100");
        } else if (k == "sync") {
            require(v.isBool(), "sync requiere un booleano");
            l.sync = v.toBool();
        } else if (k == "start")
            l.start = v.toInt(-1);
        else if (k == "end")
            l.end = v.toInt(-1);
        else if (k == "offset") {
            l.offset = v.toInt(-601);
            require(l.offset >= -600 && l.offset <= 600, "Desfase fuera de ±600 cuadros");
        } else
            require(false, "Ajuste de mezcla desconocido: " + k);
    }
    require(l.start >= 0 && l.start < l.end && l.end < duration(m), "Tramo de mezcla fuera del clip");
    require(l.mode != "window" || l.end - l.start >= 2, "El tramo necesita al menos tres cuadros");
}

bool selected(const QString &scope, int joint) {
    if (scope == "full")
        return true;
    int ancestor = joint;
    while (ancestor != Hips && ancestor != Spine && ancestor != ClavicleL && ancestor != ClavicleR)
        ancestor = parentJoint[ancestor];
    if (scope == "arms")
        return ancestor == ClavicleL || ancestor == ClavicleR;
    return scope == "lower" ? ancestor == Hips : ancestor != Hips;
}

float rate(const Motion &m) {
    const auto &l = m.layer;
    if (!l.sync)
        return 1;
    int end = openTake(*l.source) ? 1 : 0;
    return float(duration(*l.source) - end) / (duration(m) - end);
}
Pose sampleLayer(const Motion &m, const Rig &r, const QList<Pose> &samples, float frame) {
    const auto &l = m.layer;
    const int n = samples.size();
    float t = (frame - (l.sync || l.mode == "mix" ? 0 : l.start)) * rate(m) + l.offset;
    if (samples.last().hold)
        t = std::clamp(t, 0.f, float(n - 1));
    else {
        t = std::fmod(t, float(n));
        if (t < 0)
            t += n;
        if (t >= n)
            t = 0;
    }
    return playbackPose(r, samples, int(t), t - int(t));
}
// Re-evaluate only joints carrying handles. The two endpoint corrections
// account for the support and IK solve performed on the blended result.
void mixCurves(const Rig &r, const Motion &m, const QList<Pose> &a, const QList<Pose> &b,
               QList<Pose> &out) {
    const auto &l = m.layer;
    if (m.tangents.empty() && l.source->tangents.empty())
        return;
    auto joints = m.tangents.keys();
    for (int j : l.source->tangents.keys())
        if (!joints.contains(j) && selected(l.scope, j))
            joints << j;
    const int count = out.size();
    for (int f = 0; f < count; ++f) {
        auto &p = out[f];
        p.curves.clear();
        if (p.hold)
            continue;
        const int next = (f + 1) % count;
        QList<Pose> left, right;
        for (int i = 0; i <= 4; ++i) {
            const float u = i * .25f;
            left << playbackPose(r, a, f, u);
            right << sampleLayer(m, r, b, i == 4 ? next : f + u);
        }
        for (int j : joints) {
            bool manual = false;
            for (int end : effectors)
                if (j >= end - 2 && j <= end && m.ik.contains(end) &&
                    (controlAt(m, end, f).weight > 0 || controlAt(m, end, next).weight > 0))
                    manual = true;
            if (manual)
                continue;
            auto raw = [&](int k) {
                const float t = selected(l.scope, j) ? layerWeight(l, k == 4 ? next : f + .25f * k) : 0;
                return QQuaternion::slerp(left[k].rotations[j], right[k].rotations[j], t);
            };
            const auto start = raw(0).conjugated() * p.rotations[j];
            const auto end = raw(4).conjugated() * out[next].rotations[j];
            CurveSamples sample{j, {}};
            for (int k = 1; k < 4; ++k)
                sample.rotations[k - 1] =
                    (raw(k) * QQuaternion::slerp(start, end, k * .25f)).normalized();
            p.curves.append(sample);
        }
    }
}
} // namespace

void editLayer(const Scene &s, Motion &m, const J &op) {
    J values = op;
    values.remove("command");
    const auto clip = values.take("clip"), path = values.take("path");
    require(clip.isUndefined() || path.isUndefined(), "Elige clip o path");
    if (!clip.isUndefined() || !path.isUndefined()) {
        Motion source;
        if (!path.isUndefined()) {
            const auto file = path.toString();
            if (file.endsWith(".dga", Qt::CaseInsensitive))
                source = readMotion(readPiece(file).data["motion"].toObject());
            else {
                require(isDocument(file), "Elige un documento Genesis o una animación .dga");
                source = load(file).motion;
            }
            require(duration(source) > 0, "El proyecto no tiene un clip");
            require(!source.layer.source, "La segunda toma ya contiene una mezcla");
        } else {
            Scene scratch = s;
            execute(scratch, {{"command", "motion.create"}, {"clip", clip}});
            source = scratch.motion;
            if (isGait(source) && isGait(m)) {
                source.footLock = m.footLock;
                source.rootMotion = m.rootMotion;
            }
        }
        m.layer = {};
        m.layer.source = std::make_shared<const Motion>(std::move(source));
        m.layer.end = duration(m) - 1;
    }
    require(bool(m.layer.source), "Elige una segunda toma para mezclar");
    configure(m, values);
}
J layerData(const MotionLayer &l) {
    return {{"source", motionData(*l.source)},
            {"scope", l.scope},
            {"mode", l.mode},
            {"amount", l.amount},
            {"start", l.start},
            {"end", l.end},
            {"offset", l.offset},
            {"sync", l.sync}};
}
void readLayer(Motion &m, const J &data) {
    auto values = data;
    auto source = values.take("source").toObject();
    require(!source.isEmpty() && !source.contains("blend"), "Capa ausente o mezcla anidada");
    m.layer.source = std::make_shared<const Motion>(readMotion(source));
    m.layer.end = duration(m) - 1;
    configure(m, values);
}
float layerWeight(const MotionLayer &l, float frame) {
    if (!l.source || !l.amount)
        return 0;
    float weight = l.amount * .01f;
    if (l.mode == "mix")
        return weight;
    float t = std::clamp((frame - l.start) / (l.end - l.start), 0.f, 1.f);
    if (l.mode == "window")
        t = std::min(1.f, 4 * std::min(t, 1 - t));
    return weight * t * t * (3 - 2 * t);
}

QList<Pose> blendClip(const Rig &r, const Motion &m) {
    const auto &l = m.layer;
    auto base = m;
    base.layer = {};
    // Simulate chains once on the final head trajectory, after contact correction.
    if (!r.hairChains.empty())
        base.hairSwing = 0;
    auto primary = sampleClip(r, base);
    auto second = *l.source;
    // Both takes must use the same target bind skeleton. Do not copy meshes
    // or the rig offsets stored in the second project.
    second.rig.pelvis = m.rig.pelvis;
    second.rig.limits = m.rig.limits;
    second.preserveVolume = m.preserveVolume;
    if (!r.hairChains.empty())
        second.hairSwing = 0;
    const auto source = sampleClip(r, second);
    bool root = selected(l.scope, Hips);
    const int n = primary.size();
    QList<Pose> result;
    result.reserve(n);
    for (int f = 0; f < n; ++f) {
        const auto &a = primary.at(f);
        auto p = a;
        const float t = layerWeight(l, f);
        if (t > 0) {
            auto b = sampleLayer(m, r, source, f);
            p.curves.clear();
            for (int j = 0; j < JointCount; ++j)
                if (selected(l.scope, j))
                    p.rotations[j] = QQuaternion::slerp(a.rotations[j], b.rotations[j], t);
            if (root) {
                p.offset += (b.offset - a.offset) * t;
                p.travel = std::lerp(a.travel, b.travel * rate(m), t);
            }
            bakePose(p, r, m);
            // The active rig's keyed targets remain authoritative. Match
            // their already solved positions, including fractional weights.
            for (auto it = m.ik.cbegin(); it != m.ik.cend(); ++it)
                if (controlAt(m, it.key(), f).weight > 0) {
                    solveIK(p, r, it.key(), matchIK(r, a, it.key()));
                    bakePose(p, r, m);
                }
            if (root && m.rig.ground) {
                p.clearance = std::lerp(std::max(0.f, a.clearance), std::max(0.f, b.clearance), t);
                auto soles = soleContacts(r, p);
                p.offset += V(0, p.clearance - std::min(soles[0].y(), soles[1].y()), 0);
                bakePose(p, r, m);
            }
        }
        p.hold = openTake(m) && f == n - 1;
        result << p;
    }
    if (root && isGait(m) && (m.footLock || m.rootMotion))
        solveContacts(r, m, result);
    if (!r.hairChains.empty()) {
        auto hair = m;
        hair.clothSwing = 0;
        secondaryMotion(r, hair, result);
    }
    mixCurves(r, m, primary, source, result);
    return result;
}
} // namespace deylam
