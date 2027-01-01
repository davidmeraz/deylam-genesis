#include "rig/footrig.h"
#include "rig/footprobe.h"
#include "anatomy/osteology.h"
#include <iostream>
#include <numeric>
using namespace deylam;
#define CHECK(x) require((x), QString("Foot rig line %1: ").arg(__LINE__) + #x)

namespace {
// Five lobes joined at the ball. The short outside toe leans towards
// the fourth, so their X ranges overlap. Index order differs by side.
void addFoot(Mesh &body, bool left, bool separated = true) {
    const float sign = left ? 1.f : -1.f;
    const float edges[] = {.073f, .106f, .109f, .129f, .132f, .147f, .150f, .161f, .164f, .176f};
    const float ends[] = {.192f, .185f, .174f, .164f, .146f};
    auto edge = [&](float x, float z, float h) {
        int a = body.points.size();
        body.points << V(sign * x, .001f, z) << V(sign * x, h, z);
        return a;
    };
    auto span = [&](int l, int r, int a, int b) {
        body.faces << Face{l, r, b, a} << Face{l + 1, a + 1, b + 1, r + 1};
    };
    auto wall = [&](int a, int b) { body.faces << Face{a, a + 1, b + 1, b}; };
    int start = body.points.size();
    for (float x : edges) {
        edge(x, .06f, .036f);
        edge(x, .120f, .031f);
    }
    for (int j = 0; j < 9; ++j) {
        int i = start + 4 * j;
        span(i, i + 4, i + 2, i + 6);
        wall(i, i + 4);
        if (j % 2 || !separated)
            wall(i + 2, i + 6);
    }
    wall(start, start + 2);
    wall(start + 36, start + 38);
    if (!separated)
        return;
    for (int i = 0; i < 5; ++i) {
        int l = start + 8 * i + 2, r = l + 4;
        float x = edges[2 * i], y = edges[2 * i + 1];
        for (int k = 1; k <= 6; ++k) {
            float t = k / 6.f, z = std::lerp(.120f, ends[i], t);
            float c = (x + y) * .5f - (i == 4 ? .006f : 0) * t;
            float w = .5f * (y - x) * (1 - .8f * t * t);
            int a = edge(c - w, z, .031f - t * .012f), b = edge(c + w, z, .031f - t * .012f);
            span(l, r, a, b);
            wall(l, a);
            wall(r, b);
            l = a;
            r = b;
        }
        wall(l, r);
    }
}
void checkSplit(bool splitRight) {
    Scene s;
    execute(s, {{"command", "anatomy.create"}, {"profile", "male"}});
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    auto r = skeleton(s);
    CHECK(!r.toeFit);
    auto original = r;
    Mesh body;
    body.name = "Body";
    addFoot(body, false, splitRight);
    addFoot(body, true);
    fitToes(r, body);
    CHECK(r.toeFit && r.toeFit->fitted[0] && r.toeFit->fitted[1] == splitRight);
    CHECK(r[FootL] == original[FootL] && r[HeelR] == original[HeelR]);
    if (!splitRight) {
        CHECK(r.tips[19] == original.tips[19]);
        for (int j = toeJoint(5); j < HeelL; ++j)
            CHECK(r[j] == original[j]);
    }
    // At the centre of the ankle blend, the half-angle bone should
    // carry more of the fitted side without moving the original pivot.
    Mesh band;
    band.name = "Body";
    for (int foot : {FootL, FootR}) {
        V point = r[foot];
        point.setY(1.55f * point.y());
        band.points << point;
    }
    const auto ankles = bindSkin(r, band);
    for (int side : {0, 1}) {
        const auto &w = ankles[side];
        CHECK(w.joints[2] == supportIndex(side ? FootR : FootL));
        CHECK(std::accumulate(w.weights.begin(), w.weights.end(), 0) == 255);
        CHECK(w.weights[2] == (side && !splitRight ? 128 : 178));
    }
    const auto shapes = anatomyBones(r);
    auto tip = [&](int digit) {
        const auto name = boneNames[tipParent(10 + digit)] + ".Tip";
        auto it = std::ranges::find(shapes, name, &BoneShape::name);
        CHECK(it != shapes.end());
        return *it;
    };
    const float nominal = 3.f * r[Head].y() / 1574.f;
    CHECK(tip(4).radius > 0 && tip(4).radius < nominal);
    CHECK(tip(4).radius == r.toeFit->tipRadius[4]);
    CHECK(tip(4).end == r.tips[14] && tip(4).start == r[toeJoint(4, 2)]);
    CHECK(std::abs(tip(9).radius - (splitRight ? tip(4).radius : nominal)) < 1.e-6f);
    auto weights = bindSkin(r, body);
    FootProbe probe;
    probe.bind(r, body, weights);
    const auto cut = probe.read(r, Pose{}, 0, 16);
    CHECK(!cut.section.empty());
    CHECK(cut.joints[16].inside && cut.joints[16].lateralMm.value_or(0) > 1);
    auto shifted = r;
    shifted[toeJoint(4, 2)] += V(.03f, 0, 0);
    CHECK(!probe.read(shifted, Pose{}, 0).joints[16].inside);
    if (splitRight)
        CHECK(probe.read(r, Pose{}, 1).joints[16].inside);
    for (int d = 0; d < (splitRight ? 10 : 5); ++d) {
        int root = toeJoint(d);
        CHECK(r.toeFit->owner.count(d) > 4);
        CHECK(std::abs(r.toeFit->web[d] - .12f) < 1e-5f);
        if (d % 5 == 4)
            CHECK(std::abs(r.tips[10 + d].z() - .146f) < 1e-5f);
        for (int k = 1; k < toeSegments(d); ++k) {
            CHECK(r[root + k].z() > r[root + k - 1].z());
            CHECK(r.toeFit->radius[root + k - FirstToe] > 0);
            if (splitRight && d < 5) {
                V a = r[root + k];
                a.setX(-a.x());
                CHECK(a.distanceToPoint(r[toeJoint(d + 5, k)]) < 1.e-5f);
            }
        }
        int count = 0;
        for (int i = 0; i < body.points.size(); ++i) {
            if (r.toeFit->owner[i] != d || body.points[i].z() < std::lerp(.12f, r.tips[10 + d].z(), .5f))
                continue;
            const auto &w = weights[i];
            CHECK(std::accumulate(w.weights.begin(), w.weights.end(), 0) == 255);
            for (int k = 0; k < 4; ++k)
                if (w.weights[k])
                    CHECK(w.joints[k] >= root && w.joints[k] < root + toeSegments(d));
            ++count;
        }
        CHECK(count >= 4);
    }
}
void checkToeOff() {
    Scene s;
    execute(s, {{"command", "anatomy.create"}, {"profile", "male"}});
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    auto r = skeleton(s);
    const auto &body = s.meshes.first();
    const auto off = bindSkin(r, body);
    r.correctives[4] = 100;
    const auto on = bindSkin(r, body);
    Pose push;
    push.rotations[FootL] = QQuaternion::fromAxisAndAngle(1, 0, 0, -35);
    push.rotations[ForefootL] = QQuaternion::fromAxisAndAngle(1, 0, 0, -8);
    driveCorrectives(r, push);
    CHECK(!push.shapeWeights[8] && !push.shapeWeights[9]);
    for (int d = 0; d < 5; ++d) {
        push.rotations[toeJoint(d)] = QQuaternion::fromAxisAndAngle(1, 0, 0, -18);
        push.rotations[toeJoint(d, 1)] = QQuaternion::fromAxisAndAngle(1, 0, 0, -8);
        push.rotations[toeJoint(5 + d)] = QQuaternion::fromAxisAndAngle(1, 0, 0, 20);
    }
    bakePose(push, r, s.motion);
    CHECK(push.shapeWeights[8] == 1 && push.shapeWeights[9] == 0);
    auto loss = [&](const QList<Skin> &skin) {
        auto pos = [&](int i) { return SkinPoint{body.points[i], skin[i]}.position(push); };
        auto area = [](V a, V b, V c) { return V::crossProduct(b - a, c - a).length(); };
        double sum = 0;
        for (const auto &face : std::as_const(body.faces))
            for (int k = 2; k < face.size(); ++k) {
                int a = face[0], b = face[k - 1], c = face[k];
                if (body.points[a].x() < 0 || body.points[a].y() > r[FootL].y())
                    continue;
                float rest = area(body.points[a], body.points[b], body.points[c]);
                if (rest < 1.e-10f)
                    continue;
                float error = area(pos(a), pos(b), pos(c)) / rest - 1;
                sum += error * error;
            }
        return sum;
    };
    CHECK(loss(on) < .95 * loss(off));
    for (int i = 0; i < on.size(); ++i) {
        CHECK(on[i].shape.toVector3D().length() <= .000801f * r[Head].y() / 1.574f);
        if (body.points[i].x() < 0)
            CHECK((SkinPoint{body.points[i], on[i]}.position(push) ==
                   SkinPoint{body.points[i], off[i]}.position(push)));
    }
}
void compatibility() {
    Scene s;
    execute(s, {{"command", "anatomy.create"}, {"profile", "female"}});
    execute(s, {{"command", "motion.create"}, {"clip", "run"}});
    auto data = motionData(s.motion), rig = data["rig"].toObject();
    data.remove("toeShape");
    CHECK(!readMotion(data).correctives[4]);
    rig.remove("adaptiveFeet");
    data["rig"] = rig;
    CHECK(!readMotion(data).rig.adaptiveFeet);
    auto before = motionData(s.motion);
    const auto report = execute(s, {{"command", "motion.footRig"}, {"frame", 0}, {"fraction", .25}});
    CHECK(report["frame"].toDouble() == .25 && report["outside"].isArray());
    CHECK(report["right"].toObject()["joints"].toObject().size() == footPivots);
    CHECK(motionData(s.motion) == before);
    auto old = skeleton(s);
    const auto keys = s.motion.keys;
    execute(s, {{"command", "motion.rig"}, {"values", J{{"adaptiveFeet", true}}}});
    CHECK(readMotion(motionData(s.motion)).rig.adaptiveFeet);
    CHECK(s.motion.keys == keys);
    auto base = skeleton(s);
    CHECK(!base.toeFit->fitted[0] && !base.toeFit->fitted[1]);
    for (int j = 0; j < JointCount; ++j)
        CHECK(base[j] == old[j]);
    execute(
        s,
        {{"command", "motion.pivot"}, {"bone", "Toe5.3.L"}, {"offset", A{1, 0, 0}}, {"mirror", true}});
    CHECK(std::abs(skeleton(s)[toeJoint(9, 2)].x() - old[toeJoint(9, 2)].x() + .001f) < 1.e-6f);
    bool rejected = false;
    try {
        execute(s, {{"command", "motion.rig"}, {"values", J{{"adaptiveFeet", 1}}}});
    } catch (const std::runtime_error &) {
        rejected = true;
    }
    CHECK(rejected);
}
} // namespace
int main() {
    try {
        checkSplit(true);
        checkSplit(false);
        checkToeOff();
        compatibility();
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
