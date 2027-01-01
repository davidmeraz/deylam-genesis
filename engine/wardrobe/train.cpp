#include "wardrobe/train.h"
#include "wardrobe/atelier.h"

namespace deylam {
namespace {
struct Turn {
    float left, right;
};
// Turn of both edges of the first three panels at the waist and at the hem. The others mirror them.
constexpr Turn waist[] = {{0, .150f}, {.105f, .375f}, {.335f, .665f}};
constexpr Turn hem[] = {{0, .205f}, {.150f, .384f}, {.350f, .650f}};
// Seams that the shader draws, as points across and down their panel. Shared with cloth.glsl.
struct Seam {
    int sheet;
    std::array<QPair<float, float>, 4> path;
};
constexpr int seamRows = 24;
constexpr float seamWidth = .014f;
const std::array<Seam, 4> seams{{{0, {{{.56f, .05f}, {.50f, .48f}, {.44f, .60f}, {.40f, .92f}}}},
                                 {0, {{{.50f, .48f}, {.60f, .60f}, {.70f, .74f}, {.80f, .90f}}}},
                                 {1, {{{.52f, .04f}, {.50f, .46f}, {.57f, .58f}, {.50f, .94f}}}},
                                 {2, {{{.28f, .04f}, {.22f, .46f}, {.27f, .57f}, {.23f, .92f}}}}}};
float seamAt(const Seam &seam, float down) {
    int i = 0;
    while (i + 2 < int(seam.path.size()) && down > seam.path[i + 1].second)
        ++i;
    const auto [u, from] = seam.path[i];
    const auto [end, to] = seam.path[i + 1];
    return std::lerp(u, end, (down - from) / (to - from));
}
} // namespace

bool panelTrain(const QJsonObject &outfit) {
    return auroraCut(outfit) && outfit["coat"].toBool() && outfit["tail"].toString("classic") != "classic";
}
TrainCut::TrainCut(const QJsonObject &p)
    : total(10.f * p["length"].toInt()), points(.01f * p["points"].toInt(50)),
      opening(.01f * p["opening"].toInt(25)), steps(.01f * p["steps"].toInt(50)),
      border(p["border"].toInt(28)) {
    const auto shape = p["tail"].toString();
    back = shape == "straight" ? Back::Straight : shape == "split" ? Back::Split : Back::Vee;
}
float TrainCut::share(int sheet, float u) const {
    if (sheet > 2)
        return share(trainSheets - 1 - sheet, 1 - u);
    const float corner = std::lerp(.80f, .44f, steps), side = std::lerp(.90f, .70f, steps);
    if (sheet == 0)
        return std::lerp(std::lerp(.285f, .06f, opening), corner, u);
    if (sheet == 1)
        return std::lerp(.82f + .36f * points, side - .05f, u);
    const float edge = std::abs(2 * u - 1);
    switch (back) {
    case Back::Straight:
        return side;
    case Back::Split:
        return std::lerp(.40f, side + .06f, std::pow(edge, .85f));
    default:
        return std::lerp(side - .225f, side, edge);
    }
}
float TrainCut::length(int sheet, float u) const { return total * share(sheet, u); }
float TrainCut::turn(const PatternPoint &p) const {
    if (p.sheet > 2)
        return 1 - turn({trainSheets - 1 - p.sheet, 1 - p.u, p.down});
    const auto &a = waist[p.sheet], &b = hem[p.sheet];
    return std::lerp(std::lerp(a.left, a.right, p.u), std::lerp(b.left, b.right, p.u), p.down);
}
float TrainCut::lift(const PatternPoint &p) const {
    const bool mirrored = p.sheet > 2;
    const int sheet = mirrored ? trainSheets - 1 - p.sheet : p.sheet;
    const float u = mirrored ? 1 - p.u : p.u;
    if (sheet == 1) {
        // The long points swing away from the leg below the corner of the front panel.
        const float free = share(0, 1) / share(1, 0);
        const float t = std::max(0.f, (p.down - free) / (1 - std::min(free, .9f)));
        return 74 * points * std::pow(t, 1.25f) * (1 - .6f * u);
    }
    // Under the sash the panels lie flat. One front panel closes over the other.
    const float fall = std::clamp((p.down * length(sheet, u) - 24) / 120, 0.f, 1.f);
    const float cross = mirrored ? std::clamp(2 - u / .3f, 0.f, 1.f) : 0;
    return std::lerp(4.f, sheet == 2 ? 21.f : 16.f, fall) + cross * std::lerp(3.f, 13.f, fall);
}
PatternPoint TrainCut::at(const PatchGrid &g, float u, float v) const {
    if (g.seam >= 0) {
        const bool mirrored = g.seam >= int(seams.size());
        const auto &seam = seams[g.seam % seams.size()];
        const float down = std::lerp(seam.path.back().second, seam.path.front().second, v);
        const float middle = seamAt(seam, down);
        return {g.sheet, (mirrored ? 1 - middle : middle) + (u - .5f) * seamWidth, down};
    }
    const float across = g.u + g.width * u;
    if (g.high > g.low)
        return {g.sheet, across, 1 - std::lerp(g.low, g.high, v) / length(g.sheet, across)};
    return {g.sheet, across, g.v + g.height * v};
}
QList<PatchGrid> TrainCut::pattern() const {
    using enum Panel;
    constexpr int rows = trainSpans;
    QList<PatchGrid> parts;
    for (int k = 0; k < trainSheets; ++k) {
        const int nx = trainPanels[k].spans;
        parts << PatchGrid{Coat, nx, rows, 0, 1, 1, -1, 0, k} << PatchGrid{Lining, nx, rows, 0, 1, 1, -1, -5, k};
        parts << PatchGrid{Hem, nx, 2, 0, 1, 1, 0, 3, k, 0, border};
        parts << PatchGrid{Piping, nx, 1, 0, 1, 1, 0, 4, k, border, border + 6};
    }
    // Only the edges in sight are finished: the whole slit, both sides of the panels that lie on
    // top and the lower end of the long points.
    auto edge = [&](int sheet, bool end, float from, float width, float lift, Panel panel, float high) {
        parts << PatchGrid{panel, panel == Hem ? 2 : 1, rows, end ? 1 - from - width : from, width, 1, -high, lift, sheet};
    };
    for (bool right : {false, true}) {
        const int front = right ? 4 : 0, side = right ? 3 : 1;
        // They start behind the sash.
        edge(front, right, 0, .060f, 4, Hem, .88f);
        edge(front, right, .060f, .017f, 5, Piping, .88f);
        edge(front, !right, 0, .017f, 4, Piping, .95f);
        edge(2, right, 0, .011f, 4, Piping, .955f);
        edge(side, right, 0, .017f, 4, Piping, .62f);
    }
    // The seams come last, because the shader draws them on the cloth.
    for (int i = 0; i < 2 * int(seams.size()); ++i) {
        const int sheet = seams[i % seams.size()].sheet;
        parts << PatchGrid{Piping, 1, seamRows, 0, 0, 0, 0, 2,
                           i < int(seams.size()) ? sheet : trainSheets - 1 - sheet, 0, 0, i};
    }
    return parts;
}
int trainSeamPoints() { return 2 * int(seams.size()) * 2 * (seamRows + 1); }
int trainClothPoints() {
    int count = 0;
    for (const auto &sheet : trainPanels)
        count += (sheet.spans + 1) * (trainSpans + 1);
    return count;
}
} // namespace deylam
