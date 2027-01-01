#include "rig/footprobe.h"
#include "rig/footrig.h"
#include "anatomy/anatomy.h"
#include <algorithm>
#include <numeric>

namespace deylam {
int FootReading::outside() const { return std::ranges::count(joints, false, &Pivot::inside); }

void FootProbe::bind(const Rig &r, const Mesh &m, const QList<Skin> &weights) {
    require(weights.size() == m.points.size(), "Faltan pesos para medir los pies");
    feet = {};
    QList<int> index(m.points.size(), -1);
    auto mat = m.transform.matrix();
    for (int i = 0; i < m.points.size(); ++i) {
        auto v = mat.map(m.points[i]);
        int side = v.x() < 0;
        auto &foot = feet[side];
        int ankle = footJoint(side, 0);
        // Leave enough calf above the moving ankle for a complete section.
        if (v.y() > std::lerp(r[ankle].y(), r[ankle - 1].y(), .46f))
            continue;
        int patch = -1;
        if (v.y() <= 1.12f * r[ankle].y()) {
            int base = toeJoint(5 * side);
            for (int d = 1; d < 5; ++d) {
                int j = toeJoint(5 * side + d);
                if (std::abs(v.x() - r[j].x()) < std::abs(v.x() - r[base].x()))
                    base = j;
            }
            patch = v.z() < r[ankle].z() ? 0 : v.z() < r[base].z() ? 1 : 2;
        }
        index[i] = foot.vertices.size();
        foot.vertices.append({{v, weights[i]}, patch});
    }
    for (const auto &face : m.faces) {
        if (face.size() < 3 || index[face[0]] < 0)
            continue;
        int side = mat.map(m.points[face[0]]).x() < 0;
        for (int k = 2; k < face.size(); ++k) {
            int b = face[k - 1], c = face[k];
            if (index[b] < 0 || index[c] < 0 || (mat.map(m.points[b]).x() < 0) != side ||
                (mat.map(m.points[c]).x() < 0) != side)
                continue;
            feet[side].triangles.append({index[face[0]], index[b], index[c]});
        }
    }
}

FootReading FootProbe::read(const Rig &r, const Pose &p, int side, int slice) const {
    FootReading out;
    const auto &foot = feet.at(side);
    auto inv = p.skin[footJoint(side, 0)].inverted();
    QList<V> points;
    points.reserve(foot.vertices.size());
    for (const auto &v : foot.vertices) {
        V world = v.source.position(p);
        points.append(inv.map(world));
        if (v.patch >= 0) {
            auto &h = out.heightMm[v.patch];
            if (!h || world.y() * 1000 < *h)
                h = world.y() * 1000;
        }
    }
    std::array<int, footPivots> order;
    std::iota(order.begin(), order.end(), 0);
    for (int i : order) {
        int j = footJoint(side, i);
        out.joints[i].local = inv.map(p.skin[j].map(r[j]));
    }
    auto depth = [&](int i) { return out.joints[i].local.z(); };
    std::ranges::stable_sort(order, {}, depth);
    // Intersect a transverse plane through each pivot. Count crossings on
    // the lateral ray, independently for every loop (the toes can overlap
    // in projection). Half-open edges count a shared vertex only once.
    for (auto t : foot.triangles) {
        V v[] = {points.at(t[0]), points.at(t[1]), points.at(t[2])};
        auto [lo, hi] = std::minmax({v[0].z(), v[1].z(), v[2].z()});
        auto it = std::ranges::upper_bound(order, lo, {}, depth);
        for (; it != order.end() && depth(*it) <= hi; ++it) {
            int i = *it;
            auto &joint = out.joints[i];
            V c = joint.local;
            V ends[2];
            int n = 0;
            for (int k = 0; k < 3; ++k) {
                auto a = v[k], b = v[(k + 1) % 3];
                if ((a.z() < c.z()) == (b.z() < c.z()))
                    continue;
                ends[n++] = a + (b - a) * ((c.z() - a.z()) / (b.z() - a.z())) - c;
            }
            if (n != 2)
                continue;
            auto a = ends[0], b = ends[1];
            if (i == slice)
                out.section.append(QLineF(a.x() * 1000, -a.y() * 1000, b.x() * 1000, -b.y() * 1000));
            if ((a.y() < 0) == (b.y() < 0))
                continue;
            float x = std::lerp(a.x(), b.x(), a.y() / (a.y() - b.y())) * 1000;
            if (x > 0)
                joint.inside = !joint.inside;
            if (!joint.lateralMm || std::abs(x) < *joint.lateralMm)
                joint.lateralMm = std::abs(x);
        }
    }
    return out;
}

J footRigData(const Scene &s, int frame, float fraction, bool rest) {
    require(motionReady(s) && duration(s.motion), "Crea un clip en un cuerpo nativo");
    auto preview = characterPreview(s);
    const auto r = skeleton(preview);
    const auto &body = preview.meshes.first();
    FootProbe probe;
    probe.bind(r, body, bindSkin(r, body));
    Pose p;
    if (!rest)
        p = playbackPose(r, sampleClip(r, s.motion), frame, fraction);
    J result{{"rest", rest},
             {"adaptiveFeet", bool(r.toeFit)},
             {"frame", rest ? QJsonValue(QJsonValue::Null) : QJsonValue(frame + fraction)}};
    A outside;
    for (int side : {0, 1}) {
        auto sample = probe.read(r, p, side);
        J joints, heights;
        for (int i = 0; i < footPivots; ++i) {
            auto name = boneNames[footJoint(side, i)];
            const auto &v = sample.joints[i];
            if (!v.inside)
                outside.append(name);
            joints[name] =
                J{{"inside", v.inside},
                  {"lateralMm", v.lateralMm ? QJsonValue(*v.lateralMm) : QJsonValue(QJsonValue::Null)}};
        }
        for (int i = 0; i < 3; ++i) {
            const auto h = sample.heightMm[i];
            heights[std::array{"heel", "ball", "toes"}[i]] =
                h ? QJsonValue(*h) : QJsonValue(QJsonValue::Null);
        }
        result[side ? "right" : "left"] =
            J{{"fitted", r.toeFit && r.toeFit->fitted[side]}, {"joints", joints}, {"heightMm", heights}};
    }
    result["outside"] = outside;
    return result;
}
} // namespace deylam
