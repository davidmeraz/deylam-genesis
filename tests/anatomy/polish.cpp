#include "appearance/identity.h"
#include "anatomy/polish.h"
#include "animation/motion.h"
#include <QTemporaryDir>
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Polish line %1").arg(__LINE__))
static void detail(Scene s) {
    auto cage = s.anatomy.rest;
    auto level = [&](int i, bool clear = false) {
        execute(s, {{"command", "anatomy.detail"}, {"level", i}, {"clear", clear}});
    };
    level(1);
    auto fine = bodyStudy(s);
    CHECK(fine.active().faces.size() == 4 * s.active().faces.size() && motionReady(fine));
    auto mask = bodyMask(fine.active(), 1, "fingers");
    auto thumbs = bodyMask(fine.active(), 1, "thumbs");
    CHECK(mask.count(1.f) > 500 && thumbs.count(1.f) > 100);
    auto hit = trace(fine, {0, 1.17f, 1}, {0, 0, -1});
    CHECK(hit.object == 0);
    execute(s, {{"command", "anatomy.sculpt"},
                {"brush", "draw"},
                {"center", arr(hit.point)},
                {"radius", .06},
                {"strength", .15}});
    auto after = bodyStudy(s).active().points;
    CHECK(after != fine.active().points && s.anatomy.rest == cage);
    level(2);
    CHECK(bodyStudy(s).active().faces.size() == 16 * s.active().faces.size());
    level(0);
    QTemporaryDir tmp;
    auto file = tmp.filePath("detail.dgen");
    save(s, file, {});
    s = load(file);
    CHECK(currentMaster(s) && s.anatomy.rest == cage && s.anatomy.detailLevel == 0);
    level(1);
    CHECK(bodyStudy(s).active().points == after);
    level(1, true);
    CHECK(bodyStudy(s).active().points == fine.active().points);
}
static void neckBase(Scene s) {
    // Reproduce a hollow running across the front of the collar.
    auto base = bodyStudy(s).active();
    auto mask = bodyMask(base, 0, "neckBase");
    auto dent = base;
    int center = -1;
    for (int i = 0; i < mask.size(); ++i) {
        auto p = base.points[i] * (1.8f / s.anatomy.height);
        if (p.y() > 1.57f || p.y() < 1.43f || p.z() < -.06f)
            CHECK(!mask[i]);
        float dy = (p.y() - 1.525f) / .018f;
        if (p.z() > 0) {
            dent.points[i].setZ(base.points[i].z() -
                                .007f * std::min(1.f, p.z() / .055f) * mask[i] * std::exp(-dy * dy));
            if (std::abs(p.x()) < .001f && std::abs(dy) < .15f)
                center = i;
        }
    }
    CHECK(center >= 0);
    dent.update();
    applyBodyStroke(s, base, dent);
    auto old = s.anatomy.rest;
    J args{{"command", "anatomy.polish"},
           {"region", "neckBase"},
           {"preview", true},
           {"strength", 100},
           {"iterations", 8},
           {"definition", 90}};
    Scene proposed;
    auto review = polishBody(s, args, &proposed);
    CHECK(review["accepted"].toBool() && s.anatomy.rest == old);
    CHECK(review["after"].toObject()["rmsMm"].toDouble() <
          review["before"].toObject()["rmsMm"].toDouble());
    args["preview"] = false;
    CHECK(execute(s, args)["applied"].toBool());
    auto result = bodyStudy(s).active();
    CHECK(result.points == proposed.active().points && base.faces == result.faces);
    CHECK(result.points[center].z() > dent.points[center].z() + .002f);
    for (int i = 0; i < mask.size(); ++i)
        if (!mask[i])
            CHECK(old[0][i] == s.anatomy.rest[0][i]);
}
int main() {
    try {
        Scene s;
        execute(s, {{"command", "identity.create"}, {"profile", "male"}});
        execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
        detail(s);
        for (QString profile : {"female", "male"}) {
            Scene t;
            execute(t, {{"command", "anatomy.create"}, {"profile", profile}});
            neckBase(t);
            auto base = bodyStudy(t).active();
            for (auto key : bodyRegions) {
                auto mask = bodyMask(base, 0, key);
                CHECK(*std::max_element(mask.begin(), mask.end()) > .8f);
            }
            for (QString key : {"headNeck", "cranium", "jaw", "chin", "nape"}) {
                auto mask = bodyMask(base, 0, key);
                CHECK(!supportsDefinition(key));
                for (int i = 0; i < mask.size(); ++i)
                    if (base.points[i].y() < t.anatomy.height * .78f)
                        CHECK(!mask[i]);
            }
            for (QString zone : {"neck", "neckBase", "deltoids", "axillae", "clavicles", "trapezius",
                                 "pelvis", "glutes", "thighs", "knees", "calves", "hands", "feet",
                                 "wrists", "fingers", "thumbs", "ankles", "forefeet"}) {
                auto mask = bodyMask(base, 0, zone);
                Scene patch = t;
                CHECK(execute(patch, {{"command", "anatomy.polish"},
                                      {"region", zone},
                                      {"definition", 60},
                                      {"strength", 0},
                                      {"protect", false}})["applied"]
                          .toBool());
                auto &a = patch.anatomy.rest[0];
                auto &b = t.anatomy.rest[0];
                bool left = false, right = false;
                for (int i = 0; i < a.size(); ++i) {
                    if (!mask[i])
                        CHECK(a[i] == b[i]);
                    if (a[i] != b[i]) {
                        left |= b[i].x() > 0;
                        right |= b[i].x() < 0;
                    }
                }
                CHECK(left && right);
            }
            auto glutes = bodyMask(base, 0, "glutes"), calves = bodyMask(base, 0, "calves");
            for (int i = 0; i < glutes.size(); ++i)
                if (glutes[i])
                    CHECK(!calves[i] && base.points[i].z() < 0);
            // Define a cleft while preserving the posterior outline in profile.
            Scene proposal;
            auto prior = t.anatomy.rest;
            polishBody(t, {{"region", "glutes"}, {"strength", 0}, {"definition", 60}, {"preview", true}},
                       &proposal);
            CHECK(t.anatomy.rest == prior);
            float center = 0, depth = 1, proposedDepth = 1;
            for (int i = 0; i < glutes.size(); ++i) {
                if (!glutes[i])
                    continue;
                auto p = base.points[i], q = proposal.active().points[i];
                depth = std::min(depth, p.z());
                proposedDepth = std::min(proposedDepth, q.z());
                if (std::abs(p.x()) < .01f)
                    center = std::max(center, q.z() - p.z());
            }
            CHECK(center > .003f && std::abs(proposedDepth - depth) < .002f);
            auto digits = bodyMask(base, 0, "fingers"), thumb = bodyMask(base, 0, "thumbs");
            auto wrists = bodyMask(base, 0, "wrists"), toes = bodyMask(base, 0, "forefeet");
            for (int i = 0; i < digits.size(); ++i) {
                if (digits[i])
                    CHECK(!thumb[i] && !wrists[i] && !toes[i]);
                if (thumb[i])
                    CHECK(!digits[i] && !wrists[i]);
                if (toes[i])
                    CHECK(base.points[i].y() < .1f);
            }
            auto pelvis = bodyMask(base, 0, "pelvis"), hands = bodyMask(base, 0, "hands");
            for (int i = 0; i < hands.size(); i++)
                if (hands[i] > 0)
                    CHECK(!pelvis[i]);
            auto old = t.anatomy.rest;
            for (QString key : {"glutes", "thighs", "knees", "calves"}) {
                auto preview = execute(t, {{"command", "anatomy.polish"},
                                           {"region", key},
                                           {"preview", true},
                                           {"definition", 30},
                                           {"strength", 100},
                                           {"iterations", 8}});
                CHECK(preview.contains("after") && !preview["applied"].toBool() &&
                      t.anatomy.rest == old);
            }
            J j{{"command", "anatomy.polish"}, {"region", "chest"}, {"preview", true}};
            auto dry = execute(t, j);
            CHECK(!dry["applied"].toBool() && old == t.anatomy.rest);
            auto before = dry["before"].toObject(), after = dry["after"].toObject();
            CHECK(before["angles"].toArray().size() == 8);
            CHECK(after["rmsMm"].toDouble() < before["rmsMm"].toDouble());
            CHECK(std::abs(after["volumeL"].toDouble() - before["volumeL"].toDouble()) < .001);
            j["preview"] = false;
            CHECK(execute(t, j)["applied"].toBool() && currentMaster(t));
            auto mask = bodyMask(base, 0, "chest");
            CHECK(old != t.anatomy.rest);
            for (int i = 0; i < mask.size(); ++i)
                if (!mask[i])
                    CHECK(old[0][i] == t.anatomy.rest[0][i]);
            auto no = execute(t, {{"command", "anatomy.sculpt"},
                                  {"region", "feet"},
                                  {"brush", "draw"},
                                  {"center", A{0, 1.2, .1}},
                                  {"radius", .2}});
            CHECK(no["modified"] == 0);
            j["definition"] = 30;
            j["protect"] = false;
            CHECK(execute(t, j)["applied"].toBool());
            j["region"] = "bad";
            try {
                execute(t, j);
                CHECK(false);
            } catch (const std::runtime_error &e) {
                CHECK(!QString(e.what()).startsWith("Polish line"));
            }
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
