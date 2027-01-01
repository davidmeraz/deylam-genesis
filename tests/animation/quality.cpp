#include "rig/quality.h"
#include "animation/motion.h"
#include "rig/strain.h"
#include <QtMath>
#include <algorithm>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Review line %1: ").arg(__LINE__) + #x)

namespace {
const J preset{{"command", "motion.preset"}, {"name", "run"}};
const J scan{{"command", "motion.quality"}};
void reject(Scene &s, J op) {
    auto data = motionData(s.motion);
    bool caught = false;
    try {
        execute(s, op);
    } catch (const std::runtime_error &) {
        caught = true;
    }
    CHECK(caught && data == motionData(s.motion));
}
double peak(const J &q, const QString &metric) {
    return q["peaks"].toObject()[metric].toObject()["value"].toDouble(-1);
}
void loopSeam(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    execute(s, {{"command", "motion.set"},
                {"values", J{{"frames", 12}, {"physics", false}, {"interpolation", "linear"}}}});
    reject(s, preset);
    reject(s, {{"command", "motion.quality"}, {"full", 1}});
    reject(s, {{"command", "motion.quality"}, {"summary", "true"}});
    const auto neutral = execute(s, scan);
    CHECK(neutral["loop"] == true && neutral["sampleCount"] == 24);
    CHECK(neutral["rmsSlipMm"].isNull() && neutral["points"] == 0);
    CHECK(!neutral["peaks"].toObject().contains("penetrationMm"));
    CHECK(peak(neutral, "strainPct") == 0 && neutral["alertFrames"] == 0);
    for (auto key : {"kneeDriftPct", "elbowDriftPct"})
        CHECK(peak(neutral, key) >= 0 && peak(neutral, key) < .01);
    CHECK(neutral["frames"].toArray().first().toObject()["support"] == "off");
    for (int f : {0, 11})
        execute(s, {{"command", "motion.key"},
                    {"bone", "Head"},
                    {"frame", f},
                    {"rotation", A{f ? 33 : -33, 0, 0}}});
    const auto jump = execute(s, scan);
    auto last = jump["frames"].toArray().last().toObject();
    CHECK(last["turnBone"] == "Head");
    CHECK(last["alerts"].toArray().contains("turnDegS"));
    CHECK(std::abs(peak(jump, "turnDegS") - 1980) < 1);
    CHECK(jump["alertFrames"] == 1);
    CHECK(jump["peaks"].toObject()["turnDegS"].toObject()["frame"] == 11);
    auto summary = execute(s, {{"command", "motion.quality"}, {"summary", true}});
    CHECK(!summary.contains("frames") && summary["peaks"] == jump["peaks"]);
    int calls = 0;
    CHECK(motionQuality(s, false, [&](int i, int n) {
              CHECK(n == 12 && i == calls++);
              return i < 2;
          }).empty());
    CHECK(calls == 3 && execute(s, scan) == jump);
}
void checkHip(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    auto legacy = motionData(s.motion);
    legacy.remove("hipShape");
    CHECK(readMotion(legacy).correctives[3] == 0);
    reject(s, {{"command", "motion.set"}, {"values", J{{"hipShape", 101}}}});
    execute(s, {{"command", "motion.set"}, {"values", J{{"hipShape", 100}}}});
    auto r = skeleton(s);
    Pose p;
    driveCorrectives(r, p);
    CHECK(p.shapeWeights[6] == 0 && p.shapeWeights[7] == 0);
    const V thigh = (r[KneeL] - r[ThighL]).normalized();
    p.rotations[ThighL] = QQuaternion::fromAxisAndAngle(thigh, 60);
    p.rotations[ThighR] = QQuaternion::fromAxisAndAngle(1, 0, 0, 35);
    driveCorrectives(r, p);
    CHECK(p.shapeWeights[6] == 0 && p.shapeWeights[7] == 0);
    p.rotations[ThighL] = QQuaternion::fromAxisAndAngle(1, 0, 0, -65);
    driveCorrectives(r, p);
    CHECK(p.shapeWeights[6] == 1 && p.shapeWeights[7] == 0);
    // Returning to the neutral position must release the shape.
    p.rotations[ThighL] = {};
    driveCorrectives(r, p);
    CHECK(p.shapeWeights[6] == 0);
}
// Correctives must relax the skin without thinning the joint. Compare the
// signed volume of the closed body and its triangle areas with the rest pose.
void checkVolume(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    execute(s, {{"command", "motion.set"},
                {"values", J{{"preserveVolume", true},
                             {"dualQuaternion", 38},
                             {"shoulderShape", 100},
                             {"elbowShape", 100},
                             {"kneeShape", 100},
                             {"hipShape", 100}}}});
    const auto r = skeleton(s);
    const auto &body = s.meshes.first();
    const auto skin = bindSkin(r, body);
    StrainProbe probe;
    probe.bind(r, body, skin, true);
    struct Shape {
        double volume = 0; // Cubic centimetres
        float reach = 0;   // Left side, in millimetres
    };
    auto measure = [&](const Pose &pose) {
        QList<V> points;
        Shape shape;
        for (int i = 0; i < skin.size(); ++i) {
            points << SkinPoint{body.transform.matrix().map(body.points[i]), skin[i]}.position(pose);
            shape.reach = std::max(shape.reach, 1000 * points.last().x());
        }
        for (const auto &f : body.faces)
            for (int k = 2; k < f.size(); ++k)
                shape.volume += V::dotProduct(points[f[0]], V::crossProduct(points[f[k - 1]], points[f[k]])) /
                                6.e-6;
        return shape;
    };
    auto bend = [&](int joint, V angle) {
        auto m = s.motion;
        m.keys[joint][0] = angle;
        return sampleClip(r, m).first();
    };
    const double rest = measure(sampleClip(r, s.motion).first()).volume;
    CHECK(rest > 0);
    struct Limit {
        int joint, region;
        V angle;
        double loss; // Cubic centimetres
        float strain;
    };
    for (const auto &limit : {Limit{KneeL, 2, {60, 0, 0}, 90, 4}, Limit{KneeL, 2, {90, 0, 0}, 150, 4},
                              Limit{KneeL, 2, {120, 0, 0}, 180, 6}, Limit{ThighL, 5, {-45, 0, 0}, 260, 4},
                              Limit{ThighL, 5, {-65, 0, 0}, 420, 9}, Limit{ArmL, 0, {0, 0, -45}, 450, 6}}) {
        const auto pose = bend(limit.joint, limit.angle);
        const auto zone = probe.evaluate(pose)[limit.region];
        const double loss = rest - measure(pose).volume;
        const float strain = zone.percent(zone.compressed + zone.stretched);
        if (loss > limit.loss || strain > limit.strain)
            std::cerr << "joint " << limit.joint << " loss " << loss << " strain " << strain << '\n';
        CHECK(loss < limit.loss && strain < limit.strain);
    }
    // The deltoid must not balloon sideways when the arms hang.
    auto hang = bend(ArmL, {0, 0, -45});
    const float corrected = measure(hang).reach;
    hang.shapeWeights[0] = 0;
    CHECK(corrected <= measure(hang).reach);
}
// The calf belongs to the shin. If the knee band reaches the muscle from behind, it sinks
// next to the crease and leaves a corner where the shin takes over.
void checkCalfLine(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    execute(s, {{"command", "motion.set"},
                {"values", J{{"preserveVolume", true}, {"dualQuaternion", 38}, {"kneeShape", 100}}}});
    const auto r = skeleton(s);
    const auto &body = s.meshes.first();
    const auto skin = bindSkin(r, body);
    const V knee = r[KneeL], ankle = r[FootL];
    struct Crossing {
        int a, b;
        float mix, height;
    };
    QList<Crossing> line;
    for (const auto &f : body.faces)
        for (int k = 0; k < f.size(); ++k) {
            const int a = f[k], b = f[(k + 1) % f.size()];
            const float u = body.points[a].x() - knee.x(), v = body.points[b].x() - knee.x();
            if (a > b || (u < 0) == (v < 0))
                continue;
            const V p = body.points[a] + (body.points[b] - body.points[a]) * (u / (u - v));
            const float height = (p.y() - ankle.y()) / (knee.y() - ankle.y());
            if (p.z() < knee.z() && height > .4f && height < 1.3f)
                line.append({a, b, u / (u - v), height});
        }
    CHECK(line.size() > 10);
    std::sort(line.begin(), line.end(), [](auto &a, auto &b) { return a.height > b.height; });
    auto m = s.motion;
    m.keys[KneeL][0] = V(120, 0, 0);
    const auto pose = sampleClip(r, m).first();
    // Largest outward turn between consecutive 30 mm chords below the crease, in degrees.
    QList<V> samples;
    QList<float> heights;
    V last;
    float walked = 0;
    for (int i = 0; i < line.size(); ++i) {
        const auto &c = line[i];
        const V a = SkinPoint{body.points[c.a], skin[c.a]}.position(pose);
        const V b = SkinPoint{body.points[c.b], skin[c.b]}.position(pose);
        V p = a + (b - a) * c.mix;
        p.setX(0);
        if (i) {
            const float length = (p - last).length();
            for (; walked < length; walked += .005f) {
                samples << last + (p - last) * (walked / length);
                heights << std::lerp(line[i - 1].height, c.height, walked / length);
            }
            walked -= length;
        }
        last = p;
    }
    float peak = 0;
    for (int i = 6; i + 6 < samples.size(); ++i) {
        if (heights[i] > .97f)
            continue;
        const V a = samples[i] - samples[i - 6], b = samples[i + 6] - samples[i];
        peak = std::max(peak, qRadiansToDegrees(std::atan2(a.z() * b.y() - a.y() * b.z(),
                                                           a.z() * b.z() + a.y() * b.y())));
    }
    if (peak >= 24)
        std::cerr << "calf corner " << peak << '\n';
    CHECK(peak > 0 && peak < 24);
}
// The hinge of a sculpted knee moves up to the patella and forward to the middle of the limb.
// The skin has to follow it. Watch also the front of the thigh, out of the region of the report,
// because the stretch can hide there.
void checkKneePivot(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    execute(s, {{"command", "motion.set"},
                {"values", J{{"preserveVolume", true}, {"dualQuaternion", 38}, {"kneeShape", 100}}}});
    for (const auto bone : {"Shin.L", "Shin.R"})
        execute(s, {{"command", "motion.pivot"}, {"bone", bone}, {"offset", A{0, 14, 25}}});
    const auto r = skeleton(s);
    const auto &body = s.meshes.first();
    const auto skin = bindSkin(r, body);
    StrainProbe probe;
    probe.bind(r, body, skin, true);
    auto m = s.motion;
    m.keys[KneeL][0] = V(120, 0, 0);
    const auto pose = sampleClip(r, m).first();
    const auto zone = probe.evaluate(pose)[2];
    const float strain = zone.percent(zone.compressed + zone.stretched);
    auto area = [](V a, V b, V c) { return V::crossProduct(b - a, c - a).length(); };
    float total = 0, stretched = 0;
    for (const auto &f : body.faces)
        for (int k = 2; k < f.size(); ++k) {
            const std::array<int, 3> id{f[0], f[k - 1], f[k]};
            const V mean = (body.points[id[0]] + body.points[id[1]] + body.points[id[2]]) / 3;
            const V d = mean - r[KneeL];
            if (mean.x() < 0 || d.y() < .05f || d.y() > .24f || d.z() < .02f)
                continue;
            std::array<V, 3> bent;
            for (int i = 0; i < 3; ++i)
                bent[i] = SkinPoint{body.points[id[i]], skin[id[i]]}.position(pose);
            const float rest = area(body.points[id[0]], body.points[id[1]], body.points[id[2]]);
            total += rest;
            stretched += area(bent[0], bent[1], bent[2]) > 1.3f * rest ? rest : 0;
        }
    const float thigh = 100 * stretched / total;
    if (strain >= 7.5f || thigh >= 10)
        std::cerr << "knee pivot strain " << strain << " thigh " << thigh << '\n';
    CHECK(total > 0 && strain < 7.5f && thigh < 10);
}
// A bent elbow must keep its thickness. Without it the arm folds like a hose:
// the crease opens in a round gap and the joint gets thinner.
void checkElbowVolume(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    execute(s, {{"command", "motion.set"},
                {"values", J{{"preserveVolume", true}, {"dualQuaternion", 38}, {"elbowShape", 100}}}});
    const auto r = skeleton(s);
    const auto &body = s.meshes.first();
    const auto skin = bindSkin(r, body);
    const V elbow = r[ElbowL], along = (r[HandL] - r[ArmL]).normalized();
    // Close the piece of arm around the joint at both open borders.
    QList<std::array<int, 3>> piece;
    QMap<std::pair<int, int>, int> border;
    for (const auto &f : body.faces) {
        bool inside = true;
        for (int i : f)
            inside &= body.points[i].distanceToPoint(elbow) < .14f &&
                      std::abs(V::dotProduct(body.points[i] - elbow, along)) < .075f;
        if (!inside)
            continue;
        for (int k = 0; k < f.size(); ++k) {
            const std::pair<int, int> edge{f[k], f[(k + 1) % f.size()]};
            if (!border.remove({edge.second, edge.first}))
                border[edge] = 1;
        }
        for (int k = 2; k < f.size(); ++k)
            piece << std::array<int, 3>{f[0], f[k - 1], f[k]};
    }
    QList<std::pair<int, int>> ends[2];
    for (const auto &edge : border.keys())
        ends[V::dotProduct(body.points[edge.first] - elbow, along) > 0] << edge;
    auto volume = [&](auto point) {
        double sum = 0;
        for (const auto &t : piece)
            sum += V::dotProduct(point(t[0]), V::crossProduct(point(t[1]), point(t[2])));
        for (const auto &end : ends) {
            V centre;
            for (const auto &edge : end)
                centre += point(edge.first) / float(end.size());
            for (const auto &edge : end)
                sum += V::dotProduct(centre, V::crossProduct(point(edge.second), point(edge.first)));
        }
        return sum;
    };
    auto m = s.motion;
    const V hinge = V::crossProduct(r[HandL] - elbow, V(0, 0, 1)).normalized();
    m.keys[ElbowL][0] = QQuaternion::fromAxisAndAngle(hinge, 110).toEulerAngles();
    const auto pose = sampleClip(r, m).first();
    const double kept = 100 * volume([&](int i) { return SkinPoint{body.points[i], skin[i]}.position(pose); }) /
                        volume([&](int i) { return body.points[i]; });
    StrainProbe probe;
    probe.bind(r, body, skin, true);
    const auto zone = probe.evaluate(pose)[1];
    const float strain = zone.percent(zone.compressed + zone.stretched);
    if (kept <= 88 || kept >= 106 || strain >= 8)
        std::cerr << "elbow volume " << kept << " strain " << strain << '\n';
    CHECK(!ends[0].isEmpty() && !ends[1].isEmpty() && kept > 88 && kept < 106 && strain < 8);
}
// Flesh meets in a line inside a bent elbow or knee. A round pocket there makes the limb look like a
// bent hose. Cut the limb through the plane of the bend and rest a ball on the bottom of the fold.
void checkFolds(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    execute(s, {{"command", "motion.set"},
                {"values",
                 J{{"preserveVolume", true}, {"dualQuaternion", 38}, {"elbowShape", 100}, {"kneeShape", 100}}}});
    const auto r = skeleton(s);
    const auto &body = s.meshes.first();
    const auto skin = bindSkin(r, body);
    struct Limit {
        int joint;
        float angle, ball; // Radius in millimetres
    };
    for (const auto &limit :
         {Limit{ElbowL, 70, 14}, Limit{ElbowL, 95, 8}, Limit{KneeL, 70, 20}, Limit{KneeL, 95, 14}}) {
        const int j = limit.joint;
        const V down = r[j + 1] - r[j];
        auto m = s.motion;
        m.keys[j][0] = j == KneeL ? V(limit.angle, 0, 0)
                                  : QQuaternion::fromAxisAndAngle(
                                        V::crossProduct(down, V(0, 0, 1)).normalized(), limit.angle)
                                        .toEulerAngles();
        const auto pose = sampleClip(r, m).first();
        const V centre = pose.skin[j].map(r[j]);
        const V upper = (pose.skin[j - 1].map(r[j - 1]) - centre).normalized();
        const V lower = (pose.skin[j].map(r[j + 1]) - centre).normalized();
        const V open = (upper + lower).normalized(), hinge = V::crossProduct(upper, lower).normalized();
        const V side = V::crossProduct(open, hinge);
        auto place = [&](int i) { return SkinPoint{body.points[i], skin[i]}.position(pose) - centre; };
        QList<QLineF> cut;
        for (const auto &f : body.faces) {
            QList<QPointF> ends;
            for (int k = 0; k < f.size() && body.points[f[k]].distanceToPoint(r[j]) < .2f; ++k) {
                const V a = place(f[k]), b = place(f[(k + 1) % f.size()]);
                const float u = V::dotProduct(a, hinge), v = V::dotProduct(b, hinge);
                if ((u < 0) == (v < 0))
                    continue;
                const V p = 1000 * (a + (b - a) * (u / (u - v)));
                ends << QPointF(V::dotProduct(p, side), V::dotProduct(p, open));
            }
            if (ends.size() == 2)
                cut << QLineF(ends[0], ends[1]);
        }
        double bottom = -1.e9;
        for (const auto &e : cut)
            if ((e.x1() < 0) != (e.x2() < 0))
                bottom = std::max(bottom, e.pointAt(e.x1() / (e.x1() - e.x2())).y());
        CHECK(cut.size() > 20 && bottom > 0);
        auto fits = [&](double radius) {
            const QPointF c(0, bottom + radius);
            for (const auto &e : cut) {
                const QPointF d = e.p2() - e.p1(), o = c - e.p1();
                const double t = std::clamp(QPointF::dotProduct(o, d) / QPointF::dotProduct(d, d), 0., 1.);
                const QPointF gap = o - t * d;
                if (std::hypot(gap.x(), gap.y()) < radius - 1.5)
                    return false;
            }
            return true;
        };
        double ball = 0;
        while (ball < 80 && fits(ball + .5))
            ball += .5;
        if (ball >= limit.ball)
            std::cerr << "joint " << j << " at " << limit.angle << " leaves a pocket of " << ball << " mm\n";
        CHECK(ball < limit.ball);
    }
}
// Raising the arm to the horizontal lifts the collar and leaves the rib cage in
// place. Without it the side of the chest swings out and bulges below the armpit.
void checkRaisedArm(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    execute(s, {{"command", "motion.set"},
                {"values", J{{"preserveVolume", true}, {"dualQuaternion", 38}, {"shoulderShape", 100}}}});
    const auto r = skeleton(s);
    const auto &body = s.meshes.first();
    const auto skin = bindSkin(r, body);
    const float mm = r[Head].y() / 1574;
    const V joint = r[ArmL], axis = (r[ElbowL] - joint).normalized();
    auto m = s.motion;
    m.keys[ArmL][0] = V(0, 0, -qRadiansToDegrees(std::asin(axis.y())));
    const auto pose = sampleClip(r, m).first();
    const float lift = (pose.skin[ArmL].map(joint).y() - joint.y()) / mm;
    float bulge = 0;
    for (int i = 0; i < body.points.size(); ++i) {
        const V d = (body.points[i] - joint) / mm;
        if (body.points[i].x() < 60 * mm || d.x() > 0 || d.y() > -40 || d.y() < -125)
            continue;
        const V p = SkinPoint{body.points[i], skin[i]}.position(pose);
        bulge = std::max(bulge, (p.x() - body.points[i].x()) / mm);
    }
    StrainProbe probe;
    probe.bind(r, body, skin, true);
    const auto zone = probe.evaluate(pose)[0];
    const float strain = zone.percent(zone.compressed + zone.stretched);
    // The crown must not gain a crease. Compare the angle at each edge with the rest pose.
    auto normal = [&](int face, bool raised) {
        const auto &f = body.faces[face];
        auto at = [&](int i) { return raised ? SkinPoint{body.points[i], skin[i]}.position(pose) : body.points[i]; };
        V sum;
        for (int k = 2; k < f.size(); ++k)
            sum += V::crossProduct(at(f[k - 1]) - at(f[0]), at(f[k]) - at(f[0]));
        return sum.normalized();
    };
    auto angle = [&](int a, int b, bool raised) {
        return qRadiansToDegrees(
            std::acos(std::clamp(V::dotProduct(normal(a, raised), normal(b, raised)), -1.f, 1.f)));
    };
    QMap<std::pair<int, int>, int> open;
    QList<float> sharper;
    for (int face = 0; face < body.faces.size(); ++face) {
        const auto &f = body.faces[face];
        for (int k = 0; k < f.size(); ++k) {
            const int a = f[k], b = f[(k + 1) % f.size()];
            const V d = ((body.points[a] + body.points[b]) / 2 - joint) / mm;
            if (body.points[a].x() < 0 || d.length() > 105 || d.y() < 5 || d.x() < -60)
                continue;
            const std::pair<int, int> edge = std::minmax(a, b);
            if (open.contains(edge))
                sharper << angle(face, open[edge], true) - angle(face, open[edge], false);
            else
                open[edge] = face;
        }
    }
    std::sort(sharper.begin(), sharper.end());
    CHECK(sharper.size() > 100);
    const float crease = sharper[int(.97f * sharper.size())];
    if (lift <= 12 || lift >= 34 || bulge >= 18 || strain >= 10 || crease >= 14)
        std::cerr << "raised arm lift " << lift << " bulge " << bulge << " strain " << strain << " crease "
                  << crease << '\n';
    CHECK(lift > 12 && lift < 34 && bulge < 18 && strain < 10 && crease < 14);
}
// A lifted thigh must keep a continuous front line. Without contour control
// the skin sinks at the groin and leaves a hump where the shaft turns rigid.
void checkThighLine(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
    execute(s, {{"command", "motion.set"},
                {"values",
                 J{{"preserveVolume", true}, {"dualQuaternion", 38}, {"kneeShape", 100}, {"hipShape", 100}}}});
    const auto r = skeleton(s);
    const auto &body = s.meshes.first();
    const auto skin = bindSkin(r, body);
    const V hip = r[ThighL], knee = r[KneeL];
    struct Crossing {
        int a, b;
        float mix, along; // Along the thigh: 0 at the hip and 1 at the knee
    };
    QList<Crossing> line;
    auto along = [&](V p) { return (hip.y() - p.y()) / (hip.y() - knee.y()); };
    auto side = [&](V p) { return p.x() - std::lerp(hip.x(), knee.x(), std::max(0.f, along(p))); };
    for (const auto &f : body.faces)
        for (int k = 0; k < f.size(); ++k) {
            const int a = f[k], b = f[(k + 1) % f.size()];
            const float u = side(body.points[a]), v = side(body.points[b]);
            if (a > b || (u < 0) == (v < 0))
                continue;
            const V p = body.points[a] + (body.points[b] - body.points[a]) * (u / (u - v));
            if (p.z() > hip.z() && along(p) > -.3f && along(p) < 1)
                line.append({a, b, u / (u - v), along(p)});
        }
    CHECK(line.size() > 10);
    std::sort(line.begin(), line.end(), [](auto &a, auto &b) { return a.along < b.along; });
    // Largest outward turn between consecutive 35 mm chords, in degrees.
    auto hump = [&](const Pose &pose) {
        QList<V> samples;
        QList<float> position;
        V last;
        float walked = 0;
        for (int i = 0; i < line.size(); ++i) {
            const auto &c = line[i];
            const V a = SkinPoint{body.points[c.a], skin[c.a]}.position(pose);
            const V b = SkinPoint{body.points[c.b], skin[c.b]}.position(pose);
            V p = a + (b - a) * c.mix;
            p.setX(0);
            if (i) {
                const float length = (p - last).length();
                for (; walked < length; walked += .007f) {
                    samples << last + (p - last) * (walked / length);
                    position << std::lerp(line[i - 1].along, c.along, walked / length);
                }
                walked -= length;
            }
            last = p;
        }
        float peak = 0;
        for (int i = 5; i + 5 < samples.size(); ++i) {
            if (position[i] < .22f || position[i] > .8f)
                continue;
            const V a = samples[i] - samples[i - 5], b = samples[i + 5] - samples[i];
            peak = std::max(peak, -qRadiansToDegrees(std::atan2(a.z() * b.y() - a.y() * b.z(),
                                                                a.z() * b.z() + a.y() * b.y())));
        }
        return peak;
    };
    for (float angle : {45.f, 65.f}) {
        auto m = s.motion;
        m.keys[ThighL][0] = V(-angle, 0, 0);
        const float turn = hump(sampleClip(r, m).first());
        if (turn > 16)
            std::cerr << "thigh " << angle << " hump " << turn << '\n';
        CHECK(turn > 0 && turn < 16);
    }
}
void stableRun(Scene s) {
    const J create{{"command", "motion.create"}, {"clip", "run"}, {"stable", true}};
    reject(s, {{"command", "motion.create"}, {"clip", "walk"}, {"stable", true}});
    reject(s, {{"command", "motion.create"}, {"clip", "run"}, {"stable", 1}});
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    auto stride = s.motion.keys;
    execute(s, {{"command", "motion.rig"}, {"values", J{{"autoFit", true}, {"ground", true}}}});
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    const auto raw = motionQuality(s, true);
    execute(s, create);
    CHECK(s.motion.keys == stride && s.motion.footLock && s.motion.rig.autoFit);
    CHECK(s.motion.rig.adaptiveFeet && s.motion.rig.limits && s.motion.rig.twist);
    const auto stable = motionQuality(s, true);
    CHECK(stable["sampleCount"] == 240 && peak(stable, "slipMm") < 2);
    CHECK(peak(stable, "accelerationMps2") < peak(raw, "accelerationMps2"));
    // The stable run also turns the forearm around its own axis. That moves the skin without bending
    // the limb, so compare the shafts without it, as in the raw run.
    auto untwisted = s;
    untwisted.motion.rig.twist = false;
    const auto straight = motionQuality(untwisted, true);
    CHECK(peak(stable, "elbowDriftPct") < 5 && peak(straight, "elbowDriftPct") < 3);
    for (auto key : {"kneeDriftPct", "elbowDriftPct"}) {
        CHECK(peak(straight, key) > 0 && peak(straight, key) < peak(raw, key));
        CHECK(!stable["peaks"].toObject()[key].toObject()["bone"].toString().isEmpty());
    }
    for (auto zone : {"knees", "hips", "elbows"}) {
        auto percent = [&](const J &report) {
            return report["regions"].toObject()[zone].toObject()["percent"].toDouble();
        };
        CHECK(percent(stable) < percent(raw));
    }
    const auto data = motionData(s.motion);
    execute(s, create);
    CHECK(motionData(s.motion) == data && motionData(readMotion(data)) == data);
    execute(s, {{"command", "motion.pivot"}, {"bone", "Shin.L"}, {"offset", A{0, 0, 5}}});
    auto pivots = s.motion.rig.pivots;
    execute(s, create);
    CHECK(s.motion.rig.pivots == pivots && s.motion.keys[KneeL] != stride[KneeL]);
}
void run(Scene s) {
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    execute(s, {{"command", "motion.rig"},
                {"values", J{{"ground", true}, {"limits", true}, {"autoFit", true}, {"balance", 30}}}});
    execute(s, {{"command", "motion.seek"}, {"frame", 13}});
    reject(s, {{"command", "motion.preset"}, {"name", "bad"}});
    const auto before = execute(s, scan);
    CHECK(before["travel"] == "estimated" && before["points"].toInt() > 0);
    auto keys = s.motion.keys;
    execute(s, preset);
    auto applied = motionData(s.motion);
    CHECK(s.motion.keys == keys && s.motion.frame == 13 && !s.motion.rootMotion && s.motion.footLock);
    CHECK(s.motion.correctives[4] == 100);
    CHECK(s.motion.correctives[3] == 100 && readMotion(applied).correctives == s.motion.correctives);
    execute(s, preset);
    CHECK(motionData(s.motion) == applied);
    const auto after = motionQuality(s, true);
    CHECK(motionData(s.motion) == applied);
    CHECK(after["travel"] == "track" && after["distanceM"].toDouble() > 1);
    CHECK(after["sampleHz"] == 120 && after["sampleCount"] == 240 &&
          after["frames"].toArray().size() == 60);
    CHECK(after["rmsSlipMm"].isDouble() &&
          after["rmsSlipMm"].toDouble() < before["rmsSlipMm"].toDouble() * .35);
    CHECK(peak(after, "boneErrorMm") >= 0 && peak(after, "boneErrorMm") < .01);
    CHECK(peak(after, "penetrationMm") >= 0 && peak(after, "penetrationMm") < .01);
    CHECK(peak(after, "slipMm") >= 0 && peak(after, "slipMm") < 2);
    // Measure at the subframe cadence exported by the ground solver. An
    // apparently smooth set of integer keys can conceal a bounce at 30 Hz.
    CHECK(before["sampleHz"] == after["sampleHz"]);
    CHECK(peak(after, "accelerationMps2") > 0 && peak(after, "accelerationMps2") < 25);
    CHECK(peak(after, "accelerationMps2") < peak(before, "accelerationMps2") * .35);
    CHECK(peak(after, "turnDegS") < 950);
    CHECK(peak(after, "excursionMm") < 2);
    const auto frames = after["frames"].toArray();
    CHECK(frames[0].toObject()["support"] == "left" && frames[10].toObject()["support"] == "right");
    CHECK(frames[7].toObject()["support"] == "flight" && frames[7].toObject()["slipMm"].isNull());
    CHECK(frames.first().toObject().value("frameAccelerationMps2").isDouble());
    double sum = 0;
    int points = 0;
    for (auto entry : frames) {
        auto f = entry.toObject();
        int n = f["points"].toInt();
        CHECK(f["slipMm"].isDouble() == bool(n));
        points += n;
        sum += n * std::pow(f["slipMm"].toDouble(), 2);
    }
    CHECK(points > 0 && points == after["points"].toInt());
    CHECK(std::abs(after["rmsSlipMm"].toDouble() - std::sqrt(sum / points)) < 1.e-6);
    for (auto key : strainRegions) {
        auto stats = after["regions"].toObject()[key].toObject();
        CHECK(stats["samples"].toInt() > 0);
        CHECK(stats["compressed"].toInt() >= stats["collapsed"].toInt());
        CHECK(stats["percent"].toDouble() >= 0 && stats["percent"].toDouble() <= 100);
    }
    // The complete scan uses the same skinning and measures more triangles.
    auto fast = execute(s, scan);
    CHECK(fast["rmsSlipMm"] == after["rmsSlipMm"]);
    CHECK(fast["regions"].toObject()["hips"].toObject()["samples"].toInt() <
          after["regions"].toObject()["hips"].toObject()["samples"].toInt());
    execute(s, {{"command", "motion.set"}, {"values", J{{"hipShape", 0}, {"rootMotion", true}}}});
    const auto hipsOff = motionQuality(s, true);
    CHECK(after["regions"].toObject()["hips"].toObject()["percent"].toDouble() <
          hipsOff["regions"].toObject()["hips"].toObject()["percent"].toDouble());
    CHECK(hipsOff["rmsSlipMm"] == after["rmsSlipMm"]);
    execute(s, preset);
    CHECK(s.motion.rootMotion);
}
} // namespace
int main() {
    try {
        Scene empty;
        reject(empty, scan);
        for (const auto profile : {"male", "female"}) {
            Scene s;
            execute(s, {{"command", "anatomy.create"}, {"profile", profile}});
            checkHip(s);
            checkVolume(s);
            checkThighLine(s);
            checkCalfLine(s);
            checkKneePivot(s);
            checkElbowVolume(s);
            checkFolds(s);
            checkRaisedArm(s);
            run(s);
            stableRun(s);
            if (QString(profile) == "male")
                loopSeam(s);
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
