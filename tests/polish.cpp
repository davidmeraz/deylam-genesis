#include "identity.h"
#include "motion.h"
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
int main() {
    try {
        Scene s;
        execute(s, {{"command", "identity.create"}, {"profile", "male"}});
        execute(s, {{"command", "motion.create"}, {"clip", "rest"}});
        detail(s);
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
