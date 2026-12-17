#include "locomotion.h"
#include "anatomy.h"

namespace deylam {
Footprints measureContacts(const Rig &rig, const QList<Pose> &poses) {
    Footprints out;
    if (poses.isEmpty())
        return out;
    const int n = poses.size();
    out.frames.resize(n);
    float distance = 0;
    int intervals = 0;
    for (int i = 0; i < n; ++i) {
        auto &frame = out.frames[i];
        const auto &a = poses[i], &b = poses[(i + 1) % n];
        frame.sole = soleContacts(rig, a);
        // Rolling from heel to toes changes the lowest vertex. Compare the
        // same material points in the 6 mm floor band at both ends instead.
        if (a.hold || a.clearance > 0 || b.clearance > 0)
            continue;
        for (const auto &point : rig.soles) {
            V prev = point.position(a);
            if (prev.y() > .006f)
                continue;
            V next = point.position(b);
            if (next.y() > .006f)
                continue;
            int side = point.point.x() < 0;
            frame.delta[side] += next - prev;
            ++frame.count[side];
        }
        for (int side : {0, 1}) {
            if (!frame.count[side])
                continue;
            auto &delta = frame.delta[side];
            delta /= frame.count[side];
            delta.setY(0);
            distance -= delta.z();
            ++intervals;
        }
    }
    // Equal weight per interval, independent of tessellation and patch size.
    const float estimated = intervals ? std::clamp(distance / intervals, 0.f, .45f) : 0;
    const bool authored = std::ranges::any_of(poses, [](const Pose &p){return p.travel != 0;});
    double total = 0;
    for (int i = 0; i < n; ++i) {
        auto &frame = out.frames[i];
        frame.distance = total;
        frame.travel = poses[i].hold ? 0 : authored ? poses[i].travel : estimated;
        total += frame.travel;
        for (int side : {0, 1})
            if (frame.count[side])
                frame.delta[side] += V(0, 0, frame.travel);
    }
    out.step = total / n;
    return out;
}

namespace {
QList<V> corrections(const Footprints &track, int side) {
    int n = track.frames.size();
    QList<V> shift(n);
    auto active = [&](int i) { return track.frames[i % n].count[side] > 0; };
    // Find a break so a contact spanning frame zero is solved as one unit.
    int first = 0;
    while (first < n && active(first))
        ++first;
    if (first == n)
        return shift;
    for (int i = first + 1; i < first + n;) {
        if (!active(i)) {
            ++i;
            continue;
        }
        const int start = i;
        V mean;
        while (active(i)) {
            shift[(i + 1) % n] = shift[i % n] - track.frames[i % n].delta[side];
            mean += shift[(i + 1) % n];
            ++i;
        }
        mean /= i - start + 1;
        for (int k = start; k <= i; ++k) {
            auto &v = shift[k % n];
            v -= mean;
            if (v.length() > .06f)
                v = .06f * v.normalized();
        }
        // Ease through the free swing, with zero slope at contact boundaries.
        int gap = 1;
        while (!active(i + gap))
            ++gap;
        for (int k = 1; k < gap; ++k) {
            float t = float(k) / gap;
            t = t * t * (3 - 2 * t);
            shift[(i + k) % n] += (1 - t) * shift[i % n];
        }
        gap = 1;
        while (!active(start - gap + n - 1))
            ++gap;
        for (int k = 1; k < gap; ++k) {
            float t = float(k) / gap;
            t = t * t * (3 - 2 * t);
            shift[(start - k + n) % n] += (1 - t) * shift[start % n];
        }
    }
    return shift;
}
} // namespace

void solveContacts(const Rig &r, const Motion &m, QList<Pose> &poses) {
    auto track = measureContacts(r, poses);
    for (int i = 0; i < poses.size(); ++i) {
        poses[i].travel = track.frames[i].travel;
        poses[i].distance = track.frames[i].distance;
    }
    if (!m.footLock || !track.step)
        return;
    for (int side : {0, 1}) {
        int foot = side ? FootR : FootL;
        auto shift = corrections(track, side);
        for (int i = 0; i < poses.size(); ++i) {
            if (shift[i].isNull() || (m.ik.contains(foot) && controlAt(m, foot, i).weight > 0))
                continue;
            auto &p = poses[i];
            auto goal = matchIK(r, p, foot);
            goal.target += shift[i];
            solveIK(p, r, foot, goal);
            bakePose(p, r, m);
        }
    }
    for (auto &p : poses) {
        const auto sole = soleContacts(r, p);
        float y = std::min(sole[0].y(), sole[1].y());
        if (p.clearance > 0)
            p.clearance = std::max(p.clearance, y);
        p.offset += V(0, p.clearance - y, 0);
        bakePose(p, r, m);
    }
}

J contactData(const Scene &s) {
    require(isGait(s.motion), "Se necesita una caminata o carrera");
    auto preview = characterPreview(s);
    preview.motion.rig.ground = true;
    auto r = skeleton(preview);
    auto clip = sampleClip(r, preview.motion);
    const auto report = measureContacts(r, clip);
    A frames;
    double peak = 0, total = 0;
    int samples = 0;
    for (const auto &f : report.frames) {
        J value;
        for (int side : {0, 1}) {
            J item{{"position", arr(f.sole[side])}, {"points", f.count[side]}};
            if (f.count[side]) {
                double slip = 1000. * f.delta[side].length();
                peak = std::max(peak, slip);
                total += slip;
                ++samples;
                item["slipMm"] = slip;
            }
            value[side ? "right" : "left"] = item;
        }
        frames.append(value);
    }
    return {{"frames", frames},
            {"speedMps", report.step * motionFps},
            {"distanceM", report.step * frames.size()},
            {"meanSlipMm", samples ? total / samples : 0},
            {"peakSlipMm", peak},
            {"intervals", samples}};
}
} // namespace deylam
