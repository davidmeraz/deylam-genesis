#include "topology.h"
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Topology line %1").arg(__LINE__))
static bool fails(Scene &s, J cmd) {
    try {
        execute(s, cmd);
        return false;
    } catch (const std::exception &) {
        return true;
    }
}
int main() {
    try {
        Scene s;
        s.append(primitive("cube"));
        s.selection.vertices = {1, 2};
        auto old = s;
        J sub = {{"command", "topology.subdivide"}};
        auto report = execute(s, sub);
        CHECK(report["quads"] == 24 && report["vertices"] == 26 && report["edges"] == 48);
        CHECK(report["boundary"] == 0 && report["orientation"] == 0 && s.selection.vertices.empty());
        CHECK((s.active().points[0] - V(-5, -5, -5) / 18).length() < 1e-6);
        History history;
        history.record(old, s, "sub");
        history.step(s, -1);
        CHECK(s.active().faces == old.active().faces && s.selection.vertices.size() == 2);
        history.step(s, 1);
        CHECK(s.active().faces.size() == 24);
        s = old;
        sub["method"] = "linear";
        sub["levels"] = 2;
        CHECK(execute(s, sub)["faces"] == 96);
        CHECK(s.active().points[0] == old.active().points[0]);
        s.append(primitive("plane"));
        sub.remove("method");
        sub["levels"] = 1;
        CHECK(execute(s, sub)["boundary"] == 8);
        CHECK(s.active().points[0] == V(-.375, 0, -.375));
        sub["levels"] = 0;
        CHECK(fails(s, sub));
        auto bad = primitive("cube");
        bad.faces.append(bad.faces[0]);
        s.append(bad);
        sub["levels"] = 1;
        CHECK(fails(s, sub));
        CHECK(s.active().faces == bad.faces);
        Mesh patch;
        patch.name = "Split";
        patch.points = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 0, 0}, {1, 1, 0}, {0, 1, 0}};
        patch.faces = {{0, 1, 2}, {3, 4, 5}};
        s.append(patch);
        J pair = {{"command", "topology.quads"}};
        CHECK(fails(s, pair));
        CHECK(execute(s, {{"command", "topology.weld"}})["vertices"] == 4);
        CHECK(execute(s, pair)["quads"] == 1);
        CHECK(s.active().normals[0].z() > .99);
        CHECK(fails(s, pair));
        patch.points[5].setZ(1);
        s.append(patch);
        execute(s, {{"command", "topology.weld"}});
        CHECK(fails(s, pair));
        pair["angle"] = 80;
        CHECK(execute(s, pair)["quads"] == 1);
        patch.points[5] = V(-.4f, -.1f, 0);
        s.append(patch);
        execute(s, {{"command", "topology.weld"}});
        CHECK(fails(s, pair));
        s.append(primitive("sculpt_sphere"));
        sub["levels"] = 3;
        CHECK(fails(s, sub));
        CHECK(s.active().faces.size() == 12800);
    } catch (std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
