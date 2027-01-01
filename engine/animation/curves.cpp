#include "animation/cliptime.h"
#include "animation/curves.h"
#include "anatomy/osteology.h"
namespace deylam {
namespace {
// Cyclic spherical Bezier. Match incoming and outgoing angular velocities in
// the key's local space, even for uneven spacing. Stop at direction reversals.
using Key = QMap<int, V>::const_iterator;
QQuaternion handle(const QMap<int, V> &keys, Key key, int length, int span) {
    auto left = key == keys.begin() ? std::prev(keys.end()) : std::prev(key);
    auto right = std::next(key) == keys.end() ? keys.begin() : std::next(key);
    auto q = QQuaternion::fromEulerAngles(*key);
    auto velocity = [&](Key neighbour, int frames) {
        auto relative = q.conjugated() * QQuaternion::fromEulerAngles(*neighbour);
        if (relative.scalar() < 0)
            relative = -relative;
        V axis;
        float angle;
        relative.getAxisAndAngle(&axis, &angle);
        return axis * (angle / frames);
    };
    auto in = -velocity(left, (key.key() - left.key() + length) % length);
    auto out = velocity(right, (right.key() - key.key() + length) % length);
    if (V::dotProduct(in, out) <= 0)
        return q;
    // Bound each handle to a third of the shorter arc at its local speed.
    const float speed = std::min(in.length(), out.length());
    return q * QQuaternion::fromAxisAndAngle((in + out).normalized(), speed * span / 3.f);
}
// Qt returns pitch in [-90, 90]. Select the equivalent branch nearest
// the authored angles so a bent knee can pass through 90 without a jump.
V nearAngles(QQuaternion q, V reference) {
    auto canonical = q.toEulerAngles();
    V alternate{180 - canonical.x(), canonical.y() + 180, canonical.z() + 180};
    for (int i = 0; i < 3; ++i)
        alternate[i] = std::remainder(alternate[i], 360.f);
    return (canonical - reference).lengthSquared() < (alternate - reference).lengthSquared() ? canonical
                                                                                             : alternate;
}
float slope(const Motion &m, const QMap<int, V> &keys, Key k, const Tangent &tangent, int axis,
            float secant, bool in) {
    if (tangent.mode == "manual")
        return in ? tangent.in : tangent.out;
    if (tangent.mode == "flat")
        return 0;
    if (tangent.mode == "linear" || m.interpolation == "linear")
        return secant;
    if (openTake(m) && (k == keys.cbegin() || k.key() == keys.lastKey()))
        return 0;
    if (m.interpolation != "flow" || keys.size() < 3)
        return 0;
    const auto left = k == keys.begin() ? std::prev(keys.end()) : std::prev(k);
    const auto right = std::next(k) == keys.end() ? keys.begin() : std::next(k);
    const int n = duration(m);
    const float a = ((*k)[axis] - (*left)[axis]) / ((k.key() - left.key() + n) % n);
    const float b = ((*right)[axis] - (*k)[axis]) / ((right.key() - k.key() + n) % n);
    return a * b > 0 ? 2 * a * b / (a + b) : 0.f;
}
QQuaternion evaluate(const Motion &m, int joint, float frame, V *display) {
    const auto track = m.keys.constFind(joint);
    const int length = duration(m);
    if (track == m.keys.cend() || track->empty() || !length)
        return {};
    const auto &keys = *track;
    if (openTake(m))
        frame = std::clamp(frame, float(keys.firstKey()), float(keys.lastKey()));
    else {
        frame = std::fmod(frame, float(length));
        if (frame < 0)
            frame += length;
    }
    auto next = keys.upperBound(int(frame));
    auto prev = next == keys.begin() ? std::prev(keys.end()) : std::prev(next);
    if (next == keys.end())
        next = keys.begin();
    const float elapsed = frame - prev.key() + (frame < prev.key() ? length : 0);
    const int span = (next.key() - prev.key() + length) % length;
    auto a = QQuaternion::fromEulerAngles(*prev);
    if (!span || !elapsed) {
        if (display)
            *display = *prev;
        return a;
    }
    auto b = QQuaternion::fromEulerAngles(*next);
    const float t = elapsed / span;
    QQuaternion rotation;
    if (m.interpolation == "flow" && keys.size() >= 3) {
        auto c = openTake(m) && prev == keys.cbegin() ? a : handle(keys, prev, length, span);
        auto d = openTake(m) && next.key() == keys.lastKey() ? b : handle(keys, next, length, -span);
        auto mix = [t](auto x, auto y) { return QQuaternion::slerp(x, y, t); };
        auto mid = mix(c, d);
        rotation = mix(mix(mix(a, c), mid), mix(mid, mix(d, b)));
    } else
        rotation = QQuaternion::slerp(a, b, m.interpolation == "linear" ? t : t * t * (3 - 2 * t));
    const auto handles = m.tangents.constFind(joint);
    if (!display && handles == m.tangents.cend())
        return rotation;
    V angles = nearAngles(rotation, (1 - t) * *prev + t * *next);
    if (handles != m.tangents.cend() &&
        (handles->contains(prev.key()) || handles->contains(next.key()))) {
        const auto p = handles->value(prev.key()), q = handles->value(next.key());
        for (int i = 0; i < 3; ++i) {
            if (p[i].mode == "auto" && q[i].mode == "auto")
                continue;
            float x = (*prev)[i], y = (*next)[i], secant = (y - x) / span;
            const float out = slope(m, keys, prev, p[i], i, secant, false);
            const float in = slope(m, keys, next, q[i], i, secant, true);
            const float v =
                std::lerp(x, y, t * t * (3 - 2 * t)) + span * t * (1 - t) * ((1 - t) * out - t * in);
            angles[i] = std::clamp(v, -120.f, 120.f);
        }
        rotation = QQuaternion::fromEulerAngles(angles);
    }
    if (display)
        *display = angles;
    return rotation;
}
} // namespace

V curveAngles(const Motion &m, int joint, float frame) {
    V out;
    evaluate(m, joint, frame, &out);
    return out;
}
V keyAngles(const Motion &m, int joint) { return curveAngles(m, joint, m.frame); }
QQuaternion curveRotation(const Motion &m, int joint, float frame) {
    return evaluate(m, joint, frame, nullptr);
}
void editTangent(Motion &m, const J &j, bool replace) {
    const int joint = boneNames.indexOf(j["bone"].toString()), frame = j["frame"].toInt(-1);
    require(m.keys.value(joint).contains(frame), "Primero selecciona una clave FK");
    const auto name = j["axis"].toString(), mode = j["mode"].toString();
    const int axis = QStringLiteral("XYZ").indexOf(name);
    require(name.size() == 1 && axis >= 0, "Usa X, Y o Z");
    require(mode == "linear" || mode == "flat" || mode == "manual" || (replace && mode == "auto"),
            "Modo de tangente inválido");
    Tangent t{mode};
    if (mode == "manual") {
        t.in = j["in"].toDouble(121);
        t.out = j["out"].toDouble(121);
        require(std::abs(t.in) <= 120 && std::abs(t.out) <= 120, "Pendiente fuera de ±120° por cuadro");
    }
    auto &track = m.tangents[joint];
    auto &axes = track[frame];
    require(replace || axes[axis].mode == "auto", "Tangente repetida");
    axes[axis] = t;
    if (axes == KeyTangents{})
        track.remove(frame);
    if (track.empty())
        m.tangents.remove(joint);
}
A tangentData(const Motion &m) {
    A output;
    for (auto it = m.tangents.cbegin(); it != m.tangents.cend(); ++it)
        for (auto k = it->cbegin(); k != it->cend(); ++k)
            for (int i = 0; i < 3; ++i) {
                const auto &t = (*k)[i];
                if (t.mode == "auto")
                    continue;
                J entry{{"bone", boneNames.at(it.key())},
                        {"frame", k.key()},
                        {"axis", QString("XYZ").mid(i, 1)},
                        {"mode", t.mode}};
                if (t.mode == "manual") {
                    entry["in"] = t.in;
                    entry["out"] = t.out;
                }
                output.append(entry);
            }
    return output;
}
// Carry only the nonlinear part of an edited channel into the baked poses.
// This keeps the underlying gait and any automatic compensation intact.
void sampleCurves(const Motion &m, QList<Pose> &poses) {
    for (auto it = m.tangents.cbegin(); it != m.tangents.cend(); ++it) {
        const int j = it.key();
        const auto keys = m.keys.value(j);
        if (keys.size() < 2)
            continue;
        for (int f = 0; f < poses.size(); ++f) {
            if (openTake(m) && (f < keys.firstKey() || f >= keys.lastKey()))
                continue;
            auto right = keys.upperBound(f);
            const auto left = right == keys.begin() ? std::prev(keys.end()) : std::prev(right);
            if (right == keys.end())
                right = keys.begin();
            if (!it->contains(left.key()) && !it->contains(right.key()))
                continue;
            const int g = (f + 1) % poses.size();
            bool ik = false;
            for (int end : effectors)
                if (j >= end - 2 && j <= end && m.ik.contains(end) &&
                    (controlAt(m, end, f).weight > 0 || controlAt(m, end, g).weight > 0))
                    ik = true;
            if (ik)
                continue;
            const auto a = curveRotation(m, j, f), b = curveRotation(m, j, g);
            CurveSamples sample{j, {}};
            for (int k = 1; k < 4; ++k) {
                const float t = k * .25f;
                auto delta = QQuaternion::slerp(a, b, t).conjugated() * curveRotation(m, j, f + t);
                auto q = QQuaternion::slerp(poses[f].rotations[j], poses[g].rotations[j], t) * delta;
                sample.rotations[k - 1] = m.rig.limits ? limitedRotation(j, q) : q;
            }
            poses[f].curves.append(sample);
        }
    }
}
} // namespace deylam
