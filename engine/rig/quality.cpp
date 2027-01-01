#include "rig/quality.h"
#include "anatomy/anatomy.h"
#include "animation/locomotion.h"
#include "rig/strain.h"
#include <algorithm>
#include <numbers>

namespace deylam {
J runPreset() {
    // Preserve the artist's root export policy, duration, wind, keys and IK tracks.
    return {{"footLock", true},
            {"preserveVolume", true},
            {"dualQuaternion", 32},
            {"shoulderShape", 100},
            {"elbowShape", 100},
            {"kneeShape", 100},
            {"hipShape", 100},
            {"toeShape", 100},
            {"inertia", 100},
            {"weightShift", 55},
            {"gazeStability", 70},
            {"physics", true},
            {"secondaryDynamics", true},
            {"stiffness", 56},
            {"hairSwing", 82},
            {"clothSwing", 62},
            {"anime", 30},
            {"silhouette", 70},
            {"anticipation", 55},
            {"overlap", 65}};
}
namespace {
// Review thresholds, not anatomical constraints. Leave missing measurements
// null, especially when the artist has explicitly disabled the ground plane.
const J thresholds{{"slipMm", 2},       {"excursionMm", 5}, {"penetrationMm", .5},
                   {"boneErrorMm", .1}, {"turnDegS", 1200}, {"accelerationMps2", 25},
                   {"strainPct", 10},   {"collapsed", 0},   {"kneeDriftPct", 6},
                   {"elbowDriftPct", 6}};

struct Slip {
    double sum = 0;
    int count = 0;
    void add(double squaredMm) {
        sum += squaredMm;
        ++count;
    }
    QJsonValue rms() const {
        return count ? QJsonValue(std::sqrt(sum / count)) : QJsonValue(QJsonValue::Null);
    }
};

struct Interval {
    J row, times;
    explicit Interval(int f) : row{{"frame", f}, {"frameAccelerationMps2", QJsonValue::Null}} {
        for (auto it = thresholds.begin(); it != thresholds.end(); ++it)
            row[it.key()] = QJsonValue::Null;
    }
    bool peak(const QString &key, double value, float t) {
        if (row.value(key).toDouble(-1) >= value)
            return false;
        row[key] = value;
        times[key] = t;
        return true;
    }
    A finish(J &peaks) {
        A flags;
        for (auto it = thresholds.begin(); it != thresholds.end(); ++it) {
            auto key = it.key();
            auto v = row.value(key);
            if (!v.isDouble())
                continue;
            if (v.toDouble() > it.value().toDouble())
                flags.append(key);
            if (v.toDouble() <= peaks.value(key).toObject().value("value").toDouble(-1))
                continue;
            J where{{"frame", row.value("frame")}, {"fraction", times.value(key)}, {"value", v}};
            if (key == "kneeDriftPct" || key == "elbowDriftPct")
                where["bone"] = row[key + "Bone"];
            if (key == "turnDegS")
                where["bone"] = row.value("turnBone");
            if (key == "boneErrorMm")
                where["bone"] = row.value("lengthBone");
            if (key == "strainPct")
                where["region"] = row.value("region");
            peaks[key] = where;
        }
        row["alerts"] = flags;
        row["fractions"] = times;
        return flags;
    }
};

// Area can stay constant while a long bone appears to bend. Compare a band
// on each side of the hinge to the same skin carried rigidly by its shaft.
struct ShaftBand {
    int driver;
    QString metric;
    V axis;
    float length;
    QList<SkinPoint> points;

    void inspect(Interval &out, const Pose &pose, float t) const {
        if (points.isEmpty())
            return;
        const auto &rigid = pose.skin[driver];
        const V along = rigid.mapVector(axis);
        double sum = 0;
        for (const auto &vertex : points) {
            const V delta = vertex.position(pose) - rigid.map(vertex.point);
            // Allow longitudinal sliding of the skin during flexion.
            sum += (delta - along * V::dotProduct(delta, along)).lengthSquared();
        }
        if (out.peak(metric, 100 * std::sqrt(sum / points.size()) / length, t))
            out.row[metric + "Bone"] = boneNames[driver];
    }
};

QList<ShaftBand> shaftBands(const Rig &rig, const Mesh &body, const QList<Skin> &weights, bool full) {
    QList<ShaftBand> bands;
    const auto matrix = body.transform.matrix();
    const int count = full ? body.points.size() : std::min<qsizetype>(8192, body.points.size());
    for (int hinge : {KneeL, KneeR, ElbowL, ElbowR}) {
        const bool knee = hinge == KneeL || hinge == KneeR;
        for (int end : {hinge - 1, hinge + 1}) {
            const V shaft = rig[end] - rig[hinge];
            const float length = shaft.length();
            if (length < 1.e-5f)
                continue;
            const V axis = shaft / length;
            ShaftBand band{
                std::min(hinge, end), knee ? "kneeDriftPct" : "elbowDriftPct", axis, length, {}};
            for (int i = 0; i < count; ++i) {
                const int id = (2 * i + 1) * body.points.size() / (2 * count);
                const V p = matrix.map(body.points[id]);
                const V d = p - rig[hinge];
                const float along = V::dotProduct(d, axis);
                if (along >= .25f * length && along <= .33f * length &&
                    (d - axis * along).lengthSquared() <= .25f * .25f * length * length)
                    band.points.append({p, weights[id]});
            }
            bands.append(std::move(band));
        }
    }
    return bands;
}

void inspectBones(Interval &out, const Rig &r, const Pose &p, const Pose *next, float t, int hz) {
    for (int j = 0; j < JointCount; ++j) {
        if (j != Hips) {
            int parent = parentJoint[j];
            V a = p.skin[j].map(r[j]), b = p.skin[parent].map(r[parent]);
            double error = 1000. * std::abs(a.distanceToPoint(b) - r[j].distanceToPoint(r[parent]));
            if (out.peak("boneErrorMm", error, t))
                out.row["lengthBone"] = boneNames[j];
        }
        if (next) {
            // Shortest arc. atan2 remains accurate for tiny changes and sign flips.
            auto dq = p.rotations[j].conjugated() * next->rotations[j];
            double radians = 2. * std::atan2(dq.vector().length(), std::abs(dq.scalar()));
            if (out.peak("turnDegS", radians * 180 / std::numbers::pi * hz, t))
                out.row["turnBone"] = boneNames[j];
        }
    }
}

void inspectFoot(Interval &out, const Rig &r, const QList<Pose> &poses, float travel, Slip &total) {
    const auto &a = poses.first();
    const auto feet = soleContacts(r, a);
    bool left = feet[0].y() <= contactBand, right = feet[1].y() <= contactBand;
    out.row["support"] = a.clearance > 0 || !(left || right) ? "flight"
                         : left && right                     ? "both"
                         : left                              ? "left"
                                                             : "right";
    out.row["leftMm"] = 1000 * feet[0].y();
    out.row["rightMm"] = 1000 * feet[1].y();
    Slip step;
    std::array<Slip, 2> sides{};
    // The last pose here is the next integer frame. Never measure through
    // flight, or across the artificial restart of a one-shot take.
    if (poses.size() > 1 && a.clearance == 0 && poses.last().clearance == 0) {
        for (const auto &sample : r.soles) {
            const V start = sample.position(a);
            if (start.y() > contactBand)
                continue;
            float furthest = -1, when = 0, end = 0;
            for (int i = 1; i < poses.size(); ++i) {
                V p = sample.position(poses[i]);
                if (p.y() > contactBand) {
                    furthest = -1;
                    break;
                }
                float t = float(i) / (poses.size() - 1);
                V delta = p - start + V(0, 0, t * travel);
                delta.setY(0);
                end = delta.lengthSquared() * 1.e6f;
                if (end > furthest) {
                    furthest = end;
                    when = t;
                }
            }
            if (furthest < 0)
                continue;
            out.peak("excursionMm", std::sqrt(furthest), when);
            sides[sample.point.x() < 0].add(end);
            step.add(end);
            total.add(end);
        }
    }
    if (step.count)
        out.peak("slipMm", step.rms().toDouble(), 1);
    out.row["points"] = step.count;
    out.row["leftSlipMm"] = sides[0].rms();
    out.row["rightSlipMm"] = sides[1].rms();
}

J regionStats(const StrainCount &c) {
    J stats{{"samples", c.samples},
            {"compressed", c.compressed},
            {"stretched", c.stretched},
            {"collapsed", c.collapsed}};
    stats["percent"] =
        c.samples ? QJsonValue(c.percent(c.compressed + c.stretched)) : QJsonValue(QJsonValue::Null);
    return stats;
}
void inspectSkin(Interval &out, const StrainReport &counts, float t, StrainReport &total, J &zones) {
    int collapsed = 0;
    for (size_t j = 0; j < counts.size(); ++j) {
        const auto &c = counts[j];
        if (!c.samples)
            continue;
        auto &sum = total[j];
        sum.samples += c.samples;
        sum.compressed += c.compressed;
        sum.stretched += c.stretched;
        sum.collapsed += c.collapsed;
        collapsed += c.collapsed;
        const auto key = strainRegions[j];
        float pct = c.percent(c.compressed + c.stretched);
        if (pct > zones.value(key).toObject().value("percent").toDouble(-1)) {
            auto stats = regionStats(c);
            stats["fraction"] = t;
            zones[key] = stats;
        }
        if (out.peak("strainPct", pct, t))
            out.row["region"] = key;
    }
    out.peak("collapsed", collapsed, t);
}
} // namespace

J motionQuality(const Scene &s, bool full, const ReviewProgress &progress) {
    const auto &m = s.motion;
    require(duration(m) && motionReady(s), "Crea un clip en una base nativa activa");
    const auto preview = characterPreview(s);
    const auto rig = skeleton(preview);
    const auto poses = sampleClip(rig, m);
    const auto &body = preview.meshes.first();
    StrainProbe probe;
    const auto weights = bindSkin(rig, body);
    probe.bind(rig, body, weights, full);
    const auto bands = shaftBands(rig, body, weights, full);
    const int n = poses.size();
    const bool loop = !poses.last().hold;
    // Measure the quarter-frame root samples written by the ground solver
    // even on the uncorrected clip. Integer keys can hide a repeating bounce.
    const bool dense =
        m.rig.ground || std::ranges::any_of(poses, [](const Pose &p) { return !p.curves.empty(); });
    const int density = dense ? 4 : 2;
    const int hz = motionFps * density;
    const bool travelling = std::ranges::any_of(poses, [](const Pose &p) { return p.travel != 0; });
    const bool estimate = m.rig.ground && isGait(m) && !travelling;
    const auto footprints = estimate ? measureContacts(rig, poses) : Footprints{};
    auto travel = [&](int i) { return estimate ? footprints.frames.at(i).travel : poses[i].travel; };
    auto delta = [&](int i) { return poses[(i + 1) % n].offset - poses[i].offset + V(0, 0, travel(i)); };
    StrainReport totals{};
    Slip slip;
    A rows;
    J peaks;
    int alerts = 0, samples = 0;
    double distance = 0;
    V previousStep;
    if (loop) {
        const auto last = playbackPose(rig, poses, n - 1, 1.f - 1.f / density);
        previousStep = poses.first().offset - last.offset + V(0, 0, travel(n - 1) / density);
    }
    for (int f = 0; f < n; ++f) {
        if (progress && !progress(f, n))
            return {};
        Interval item(f);
        const int ticks = poses[f].hold ? 0 : density;
        QList<Pose> interval;
        interval.reserve(ticks + 1);
        interval.append(poses[f]);
        for (int k = 1; k <= ticks; ++k)
            interval.append(playbackPose(rig, poses, f, float(k) / density));
        J zones;
        for (int k = 0; k < std::max(ticks, 1); ++k) {
            const float t = float(k) / density;
            const Pose &p = interval.at(k);
            const auto *next = ticks ? &interval.at(k + 1) : nullptr;
            inspectBones(item, rig, p, next, t, hz);
            for (const auto &band : bands)
                band.inspect(item, p, t);
            if (next) {
                const V step = next->offset - p.offset + V(0, 0, travel(f) / density);
                if (loop || f || k)
                    item.peak("accelerationMps2", (step - previousStep).length() * hz * hz, t);
                previousStep = step;
            }
            inspectSkin(item, probe.evaluate(p), t, totals, zones);
            if (m.rig.ground) {
                const auto feet = soleContacts(rig, p);
                item.peak("penetrationMm", std::max(0.f, -1000 * std::min(feet[0].y(), feet[1].y())), t);
            }
            ++samples;
        }
        item.row["regions"] = zones;
        item.row["support"] = "off";
        if (m.rig.ground)
            inspectFoot(item, rig, interval, travel(f), slip);
        if (loop || (f > 0 && f < n - 1))
            item.row["frameAccelerationMps2"] =
                (delta(f) - delta((f + n - 1) % n)).length() * motionFps * motionFps;
        if (!item.finish(peaks).isEmpty())
            ++alerts;
        rows.append(item.row);
        distance += travel(f);
    }
    J regions;
    for (size_t j = 0; j < totals.size(); ++j)
        regions[strainRegions[j]] = regionStats(totals[j]);
    return {{"clip", m.clip},
            {"fps", motionFps},
            {"loop", loop},
            {"frameCount", n},
            {"sampleHz", hz},
            {"sampleCount", samples},
            {"full", full},
            {"ground", m.rig.ground},
            {"contactBandMm", contactBand * 1000},
            {"travel", estimate     ? "estimated"
                       : travelling ? "track"
                                    : "none"},
            {"distanceM", distance},
            {"rootMotion", m.rootMotion},
            {"points", slip.count},
            {"rmsSlipMm", slip.rms()},
            {"regions", regions},
            {"peaks", peaks},
            {"thresholds", thresholds},
            {"alertFrames", alerts},
            {"frames", rows}};
}
} // namespace deylam
