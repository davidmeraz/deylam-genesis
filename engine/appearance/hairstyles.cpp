#include "appearance/strands.h"
#include <numbers>
namespace deylam {
namespace {
void shapeLayers(Hair &h, int baseCount) {
    // Arc the crown over the ear, then release each layer at a different
    // height. Keep the inner lining wide enough to cover the back of the skull.
    for (int i = 0; i < h.locks.size(); ++i) {
        auto &g = h.locks[i];
        const float phase = std::sin(i * 2.4f);
        if (i < 16 || i >= baseCount) {
            g.thickness = i < 6 ? 64 : 54;
            g.taper = 28;
            if (i >= 6) {
                g.width = qRound(g.width * .78f);
                for (auto &p : g.points) {
                    float t = std::clamp((140.f - p.y()) / 225.f, 0.f, 1.f);
                    p.setX(p.x() * (1 - .12f * t) + phase * 9 * t * t);
                    p.setY(p.y() + t * (16 + phase * 24));
                }
            }
            continue;
        }
        const int layer = g.layer;
        g.taper = layer == 4 ? 0 : 15;
        g.thickness = layer == 4 ? 75 : 66;
        const float sweep = std::clamp((g.points.last().z() + 166) / 65, 0.f, 1.f);
        for (auto &p : g.points) {
            float t = std::clamp((175 - p.y()) / 108.f, 0.f, 1.f);
            float end = std::clamp((38 - p.y()) / 160.f, 0.f, 1.f);
            float side = std::copysign(1.f, p.x());
            if (layer != 4) {
                const float tuck = std::clamp((std::abs(p.x()) - 53) / 40.f, 0.f, 1.f);
                p.setZ(p.z() - t * tuck * std::max(0.f, p.z() + 79) * .96f);
                p.setX(p.x() - side * t * tuck * (1 - end) * 10);
            }
            const float lift = layer == 4 ? 15 : layer * 24;
            p.setY(p.y() + end * (lift + 12 * phase - 13 + 8 * sweep));
            p.setX(p.x() + end * end * phase * 9);
        }
        // Ease the S-curve along the ends and avoid sharp elbows.
        const auto line = g.points;
        for (int k = 1; k + 1 < line.size(); ++k) {
            if (line[k].y() > 60)
                continue;
            const V middle = (line[k - 1] + line[k + 1]) * .5f;
            g.points[k] += (middle - line[k]) * .45f;
        }
    }
}
void sweepCrown(Hair &h) {
    // Fine swept locks break up the part without an exposed patch of cap.
    for (int sign : {-1, 1}) {
        const float s = sign;
        for (int i = 0; i < 5; ++i) {
            const float t = i / 4.f;
            Guide g;
            g.points = {{-16, 234, 42 - 73 * t},
                        {-16 + 30 * s, 239 - 2 * t, 49 - 75 * t},
                        {48 * s, 224, 61 - 107 * t},
                        {(86 - 15 * t) * s, 199, 62 - 137 * t},
                        {(102 - 27 * t) * s, 166 - 22 * t, 34 - 134 * t},
                        {(103 - 25 * t) * s, 140 - 58 * t, -24 - 83 * t},
                        {(94 - 14 * t) * s, 114 - 110 * t, -70 - 51 * t},
                        {(93 - 12 * t) * s, 78 - 142 * t, -104 - 39 * t}};
            g.axis = {0, 0, 1};
            g.layer = 2;
            g.width = i % 2 ? 18 : 25;
            g.thickness = 53;
            g.follow = 85;
            g.taper = 30;
            g.shade = 105 + (i % 3) * 5;
            h.locks << g;
        }
    }
}
// Reuse the long cut's guide layout (16 face locks, three crown layers,
// then the nape). Shorten the fall and add loose face-framing strands.
void shoulderCut(Hair &h) {
    h.color = QColor("#cc925b");
    h.wave = 9;
    const int baseCount = h.locks.size();
    for (int i = 0; i < h.locks.size(); i++) {
        auto &g = h.locks[i];
        g.follow = 60;
        if (i == 8 || i == 13)
            g.points.last().setY(-104);
        if (i == 9 || i == 14)
            g.points.last().setY(-89);
        if (i >= 16) {
            g.layer = i < 35 ? 0 : i < 51 ? 1 : i < 63 ? 2 : 4;
            for (auto &p : g.points)
                if (p.y() < 25) {
                    float t = (25 - p.y()) / 265;
                    p.setY(25 - (25 - p.y()) * .59f);
                    p.setZ(p.z() + t * 21);
                    p.setX(p.x() * (1 + .07 * t) + std::sin(i * 3.5f) * t * 14);
                }
            if (i < 63) {
                // Lift the outer layers above the crown and sweep behind the ear.
                auto root = g.points.first();
                auto crest = root * .53f + g.points[1] * .47f;
                crest.setY(239 + (i % 4) * 1.4f - std::abs(crest.z()) * .19f);
                g.points[1].setY(g.points[1].y() + 10);
                float sweep = std::max(0.f, (g.points[3].z() + 77) / 100);
                for (int j = 3; j < 9; ++j) {
                    float t = float(j - 3) / 6;
                    auto &p = g.points[j];
                    p.setZ(std::lerp(
                        p.z(), std::lerp(g.points[3].z(), g.points.last().z(), t * t * (3 - 2 * t)),
                        sweep));
                    if (j <= 5)
                        p.setX(p.x() * (1 + .12f * sweep));
                }
                g.points.insert(1, crest);
            }
        }
    }
    for (int side : {-1, 1}) {
        float x = side;
        auto lock = [&](int w, int shade, int twist, QList<V> pts) {
            for (auto &p : pts)
                p.setX(x * p.x());
            Guide g{pts, {x, 0, -.3f}, w, twist * side, shade};
            g.layer = 3;
            g.follow = 50;
            h.locks << g;
        };
        lock(13, 118, 19,
             {{21, 235, 22},
              {55, 222, 72},
              {79, 181, 90},
              {84, 122, 87},
              {70, 76, 89},
              {67, 30, 97},
              {75, -8, 101}});
        lock(12, 107, -33,
             {{60, 209, 38},
              {87, 171, 62},
              {98, 119, 52},
              {98, 66, 45},
              {96, 12, 61},
              {109, -44, 91},
              {116, -90, 100}});
        lock(16, 112, 26,
             {{40, 219, -46},
              {89, 190, -62},
              {111, 115, -72},
              {119, 39, -76},
              {125, -36, -80},
              {139, -76, -94}});
        lock(9, 121, -12,
             {{37, 224, 41},
              {76, 201, 74},
              {100, 134, 62},
              {107, 83, 49},
              {103, 35, 56},
              {95, -24, 69},
              {109, -65, 84}});
        lock(8, 123, 12,
             {{51, 195, -74},
              {91, 143, -97},
              {109, 70, -99},
              {123, 22, -100},
              {124, -33, -110},
              {114, -79, -108},
              {116, -108, -100}});
    }
    h.locks[3].points = {{-21, 231, 42}, {-19, 208, 98}, {-2, 173, 122}, {4, 131, 122}, {-10, 94, 119}};
    h.locks[3].width = 18;
    shapeLayers(h, baseCount);
    sweepCrown(h);
}
} // namespace
Hair hairstyle(QString style) {
    const bool crop = style == "short", flowing = style == "long" || style == "vivo";
    require(crop || flowing || style == "bob", "Peinado desconocido");
    Hair hair;
    hair.style = style;
    hair.color = crop ? "#506080" : flowing ? "#b49acf" : "#9f5b55";
    auto add = [&](int width, int shade, QList<V> points, int twist = 0, V axis = V(1, 0, 0)) {
        hair.locks.append({points, axis, width, twist, shade});
    };
    // The fringe is composed by hand. Keep asymmetric breaks above the eyes.
    if (crop) {
        add(35, 108, {{-25, 231, 27}, {-18, 217, 79}, {4, 179, 111}, {12, 138, 118}, {3, 99, 119}}, -23);
        add(38, 100, {{-21, 226, 29}, {-32, 215, 76}, {-29, 183, 109}, {-37, 141, 115}, {-61, 105, 95}},
            29);
        add(34, 95, {{-14, 231, 34}, {16, 210, 88}, {33, 175, 106}, {41, 135, 108}, {65, 111, 85}}, -32);
        add(31, 103, {{-20, 228, 35}, {-54, 211, 61}, {-70, 178, 82}, {-72, 137, 82}, {-84, 105, 60}},
            -15);
        add(30, 110, {{-8, 234, 31}, {40, 220, 65}, {65, 184, 88}, {73, 144, 82}, {90, 111, 59}}, 22);
        add(17, 119, {{-26, 228, 45}, {-12, 204, 101}, {-9, 154, 126}, {-23, 116, 117}}, 22);
        add(16, 114, {{-15, 234, 40}, {24, 215, 94}, {45, 182, 111}, {57, 147, 102}, {84, 128, 70}},
            -30);
        add(14, 112, {{-3, 231, 12}, {17, 254, 36}, {51, 260, 27}, {74, 247, 9}}, 4, V(0, 0, 1));
    } else if (flowing) {
        add(34, 104, {{-18, 233, 32}, {-14, 222, 75}, {15, 186, 111}, {37, 153, 113}, {69, 123, 86}},
            -18);
        add(34, 99, {{-18, 233, 32}, {-45, 211, 78}, {-54, 175, 99}, {-63, 136, 92}, {-83, 112, 67}},
            25);
        add(40, 97, {{-12, 233, 25}, {30, 222, 67}, {60, 185, 92}, {75, 145, 81}, {92, 108, 48}}, -28);
        add(14, 115, {{-21, 231, 42}, {-19, 208, 98}, {-2, 173, 122}, {5, 137, 120}, {-4, 112, 121}},
            16);
        add(13, 108, {{-17, 228, 60}, {-37, 205, 97}, {-42, 164, 114}, {-57, 124, 96}}, 30);
        add(14, 110, {{-16, 232, 48}, {23, 212, 96}, {49, 176, 112}, {79, 145, 84}}, 22);
    } else {
        for (int i = -3; i <= 3; i++) {
            float x = i * 21.f;
            add(30, 99 + 4 * (i % 3),
                {{.19f * x, 232, 34},
                 {x * .64f, 210, 86 - std::abs(i) * 3.f},
                 {x, 162, 116 - i * i * 2.3f},
                 {x + 5, 129 + std::sin(i * 4.f) * 8, 119 - i * i * 2.4f},
                 {x - 2, 114 + std::cos(i * 2.f) * 8, 123 - i * i * 2.4f}},
                i * 7);
        }
    }
    for (int sign : {-1, 1}) {
        float s = sign;
        float bottom = crop ? 33 : flowing ? -37 : -12;
        add(29, 103,
            {{12 * s, 229, 28},
             {61 * s, 209, 63},
             {87 * s, 154, 64},
             {86 * s, 100, 62},
             {80 * s, 61, 60},
             {s * (crop ? 86 : 74), bottom, 62}},
            sign * 30, {1, 0, -s * .5f});
        add(13, 116,
            {{52 * s, 202, 68},
             {77 * s, 156, 81},
             {78 * s, 99, 81},
             {70 * s, 67, 79},
             {s * (crop ? 77 : 66), bottom + 11, 76}},
            -sign * 30);
        if (flowing) {
            add(33, 106,
                {{22 * s, 232, 40},
                 {65 * s, 215, 73},
                 {90 * s, 155, 72},
                 {93 * s, 91, 70},
                 {84 * s, 34, 82},
                 {86 * s, -24, 103},
                 {100 * s, -86, 117},
                 {84 * s, -153, 137}},
                sign * 32, {1, 0, -s * .6f});
            add(12, 114,
                {{70 * s, 179, 92},
                 {79 * s, 122, 93},
                 {75 * s, 55, 87},
                 {80 * s, 1, 104},
                 {91 * s, -55, 120},
                 {82 * s, -118, 131}},
                -sign * 25);
        }
        if (!crop) {
            add(35, 92,
                {{18 * s, 230, 32},
                 {72 * s, 207, 41},
                 {94 * s, 154, 43},
                 {98 * s, 93, 42},
                 {95 * s, 38, flowing ? 72.f : 30.f},
                 {s * (flowing ? 109 : 93), bottom - 15, flowing ? 112.f : 52.f},
                 {s * (flowing ? 94 : 72), bottom - 47, flowing ? 135.f : 72.f}},
                -sign * 35, {1, 0, -s});
        }
    }
    // Three offset layers over the crown and nape. A tangential root axis
    // keeps the broad faces of the locks aligned with the head.
    constexpr float pi = std::numbers::pi_v<float>;
    for (int layer = 0; layer < 3; layer++) {
        int count = layer == 2 ? 12 : layer ? 16 : 19;
        for (int i = 0; i < count; i++) {
            float f = float(i) / (count - 1), angle = (flowing ? 1.37f : 1.03f) +
                                                      f * (2 * pi - (flowing ? 2.74f : 2.06f)) +
                                                      .035f * std::sin(i * 3.7f);
            float swish = std::sin(i * 8.3f + layer), side = std::sin(angle);
            float rear = std::max(0.f, -std::cos(angle));
            float y = crop      ? 40 - 23 * rear + 16 * swish
                      : flowing ? -121 - 137 * rear + 31 * swish
                                : -12 - 20 * rear + 9 * swish;
            if (layer)
                y += (crop ? 49 : flowing ? 91 : 35) + swish * 13;
            auto polar = [&](float rx, float rz, float h, float shift) {
                float a = angle + shift;
                return V(rx * std::sin(a), h, rz * std::cos(a) - 6);
            };
            float lift = layer == 2 ? 13 : layer * 8;
            QList<V> line{polar(12, 13, 236 + lift * .3f, .2f) + V(-9, 0, 6),
                          polar(56, 65, 221 + lift * .55f, .11f),
                          polar(87 + lift * .65f, 103 + lift * .65f, 184 + lift * .4f, .02f),
                          polar(96 + lift, 116 + lift, 136, 0)};
            if (crop) {
                if (layer == 0)
                    y += 17 * rear;
                if (layer == 2)
                    y -= 32;
                line << polar(97 + lift, 114 + lift, (y + 136) * .5f, .1f * swish)
                     << polar(101 + lift + swish * 11, 109 + lift + swish * 13, y, .26f * swish);
            } else {
                line << polar(100 + lift, 117 + lift, 75, .04f * swish);
                if (flowing) {
                    // Fan the lower layers behind the shoulders instead of through them.
                    y = -184 - 64 * rear + swish * 37 + layer * 34;
                    auto lower = [&](float h, float shift, float back) {
                        V p = polar(119 + lift, 145 + lift, h, shift);
                        p.setZ(-back - lift - 42 * rear + swish * 7);
                        return p;
                    };
                    line << polar(106 + lift, 126 + lift, 27, .08f * swish)
                         << lower(-36, .09f * swish, 84) << lower(y * .57f, .12f * swish, 110)
                         << lower(y * .82f, -.09f * swish, 118) << lower(y, .04f * swish, 128);
                } else
                    line << polar(92 + lift + swish * 6, 99 + lift, y, .11f * swish);
            }
            add((layer == 2 ? 11
                 : layer    ? 30
                            : 48) +
                    int(swish * 4),
                (layer == 2 ? 116
                 : layer    ? 103
                            : 88) +
                    int(7 * swish),
                line, int(31 * swish), {std::cos(angle), 0, -side});
        }
    }
    // Fill the nape with a soft underlayer that ends at different heights.
    for (int i = -6; i <= 6; i++) {
        float u = i / 6.f;
        float x = u * 83;
        float z = -110 + 51 * u * u;
        float bend = std::sin(i * 7.7f);
        QList<V> p{{x * .64f, 178, z * .9f}, {x, 134, z}, {x * 1.06f, 84, z - 6}};
        if (flowing) {
            p << V(x * 1.12f, 13, z - 12) << V(x * 1.22f, -47, -112 + u * u * 21)
              << V(x * 1.2f + 10 * bend, -132, -134 + 13 * u * u)
              << V(x * 1.18f - 8 * bend, -216 + 25 * bend + 35 * u * u, -148 + u * u * 17);
        } else {
            p << V(x * 1.05f, 53, z + 1)
              << V(x * .98f + 6 * bend, (crop ? 16 : -29) + u * u * 22 + 10 * bend, z + 27);
        }
        add(flowing ? 44 : 32, 80 + int(5 * bend), p, int(bend * 24), V(1, 0, u));
    }
    if (crop) {
        for (int sign : {-1, 1}) {
            float s = sign;
            add(18, 104, {{48 * s, 214, 52}, {85 * s, 175, 76}, {100 * s, 138, 53}, {119 * s, 130, 30}},
                sign * 32);
            add(14, 97, {{69 * s, 204, -38}, {98 * s, 153, -53}, {99 * s, 116, -64}, {123 * s, 91, -78}},
                -sign * 28);
        }
    }
    if (style == "vivo")
        shoulderCut(hair);
    return hair;
}
} // namespace deylam
