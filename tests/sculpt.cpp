#include "sculpt.h"
#include <iostream>
using namespace deylam;
#define CHECK(x) require((x), QString("Sculpt line %1").arg(__LINE__))
int main() {
    try {
        Scene s;
        s.append(primitive("sculpt_sphere"));
        auto original = s.active();
        constexpr int front = 39 * 160 + 40;
        CHECK((original.points[front] - V(0, 0, .5)).length() < 1e-5);
        Sculpt tool(original);
        Dab d;
        d.center = original.points[front];
        d.radius = .12;
        d.strength = .6;
        for (auto kind :
             {Brush::Draw, Brush::Inflate, Brush::Flatten, Brush::Pinch, Brush::Grab, Brush::Smooth}) {
            Mesh m = original;
            d.brush = kind;
            d.offset = {.02, 0, 0};
            CHECK(tool.apply(m, d) > 0);
            CHECK(m.points != original.points && m.faces == original.faces);
            CHECK(m.points[front + 80] == original.points[front + 80]);
            CHECK(m.normals != original.normals);
            if (kind == Brush::Draw || kind == Brush::Inflate)
                CHECK(m.points[front].z() > .5);
            if (kind == Brush::Grab)
                CHECK(m.points[front].x() > .01);
            if (kind == Brush::Flatten || kind == Brush::Smooth)
                CHECK(m.points[front].z() < .5);
        }
        d.brush = Brush::Inflate;
        d.invert = true;
        d.mirror = true;
        auto m = original;
        CHECK(tool.apply(m, d) > 0);
        CHECK(std::abs(m.points[front].z() - (.5f - .12f * d.strength * d.radius)) < 1e-5);
        d.center = original.points[front + 16];
        m = original;
        tool.apply(m, d);
        CHECK(m.points[front - 16].z() < original.points[front - 16].z());
        CHECK(std::abs(m.points[front + 16].x() + m.points[front - 16].x()) < 1e-5);
        d.center = V(0, 2, 0);
        CHECK(tool.apply(m, d) == 0);
        m = original;
        m.points[front].setZ(.55);
        d.center = m.points[front];
        d.brush = Brush::Smooth;
        tool.apply(m, d);
        CHECK(m.points[front].z() < .53);
        // A grab centered on the symmetry plane must not drag both sides in the same direction.
        m = original;
        d.brush = Brush::Grab;
        d.center = V(0, 0, .5);
        d.offset = V(.02, .02, 0);
        tool.apply(m, d);
        CHECK(m.points[front + 2].y() > 0);
        CHECK(std::abs(m.points[front - 2].x() + m.points[front + 2].x()) < 1e-5);
        auto old = s;
        auto result = execute(
            s, {{"command", "sculpt.dab"}, {"brush", "draw"}, {"center", A{0, 0, .5}}, {"radius", .1}});
        CHECK(result["modified"].toInt() > 0);
        History h;
        h.record(old, s, "draw");
        auto after = s.active().points;
        h.step(s, -1);
        CHECK(s.active().points == original.points);
        h.step(s, 1);
        CHECK(s.active().points == after);
        bool rejected = false;
        try {
            execute(s, {{"command", "sculpt.dab"},
                        {"brush", "smooth"},
                        {"center", A{0, 0, 0}},
                        {"radius", -1}});
        } catch (...) {
            rejected = true;
        }
        CHECK(rejected && s.active().points == after);
    } catch (std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
