#include "strands.h"
#include <numbers>
namespace deylam {
Hair hairstyle(QString style) {
    const bool crop = style == "short", flowing = style == "long";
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
                 {x - 2, 114 + std::cos(i * 2.f) * 8, 114 - i * i * 2.4f}},
                i * 7);
        }
    }
    for (int sign : {-1, 1}) {
        float s = sign;
        float bottom = crop ? 33 : flowing ? -104 : -12;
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
        if (!crop) {
            add(35, 92,
                {{18 * s, 230, 32},
                 {72 * s, 207, 41},
                 {94 * s, 154, 43},
                 {98 * s, 93, 42},
                 {95 * s, 38, 30},
                 {s * (flowing ? 109 : 93), bottom - 15, 52},
                 {s * (flowing ? 94 : 72), bottom - 47, 72}},
                -sign * 35, {1, 0, -s});
        }
    }
    // Two offset layers over the crown and nape. A tangential root axis
    // keeps the broad faces of the locks aligned with the head.
    constexpr float pi = std::numbers::pi_v<float>;
    for (int layer = 0; layer < 2; layer++) {
        int count = layer ? 16 : 19;
        for (int i = 0; i < count; i++) {
            float f = float(i) / (count - 1),
                  angle = 1.03f + f * (2 * pi - 2.06f) + .035f * std::sin(i * 3.7f);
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
            float lift = layer * 9;
            QList<V> line{polar(16, 17, 231, .2f) + V(-13, 0, 11), polar(57, 66, 222 + lift * .7f, .11f),
                          polar(87 + lift * .65f, 103 + lift * .65f, 184 + lift * .4f, .02f),
                          polar(96 + lift, 116 + lift, 136, 0)};
            if (crop) {
                line << polar(97 + lift, 114 + lift, (y + 136) * .5f, .06f * swish)
                     << polar(100 + lift + swish * 9, 106 + lift + swish * 11, y, .17f * swish);
            } else {
                line << polar(100 + lift, 117 + lift, 75, .04f * swish);
                if (flowing) {
                    line << polar(104 + lift, 129 + lift, 12, .08f * swish)
                         << polar(113 + lift, 146 + lift, y * .48f, .025f * swish)
                         << polar(107 + lift, 151 + lift, y * .78f, -.08f * swish);
                }
                line << polar((flowing ? 125 : 92) + lift + swish * 6, (flowing ? 147 : 99) + lift, y,
                              .11f * swish);
            }
            add((layer ? 25 : 41) + int(swish * 5), (layer ? 105 : 91) + int(7 * swish), line,
                int(31 * swish), {std::cos(angle), 0, -side});
        }
    }
    return hair;
}
} // namespace deylam
