#include "wardrobe/drapery.h"
#include "wardrobe/cape.h"
#include "wardrobe/atelier.h"
#include "appearance/celestial.h"
#include "wardrobe/train.h"

namespace deylam {
namespace {
using Path = QList<V>;
// Sizes of the strips in Tailor::crossover and Tailor::train.
constexpr int lapelEdges = 2 * 2 * 97, dartRows = 145;
constexpr float reach = 30; // Farther than this the side of the braid does not matter.

const Mesh *part(const Scene &s, const QString &name) {
    const auto it = std::ranges::find(s.meshes, "Wear." + name, &Mesh::name);
    return it != s.meshes.end() && it->visible ? &*it : nullptr;
}
bool aurora(const Scene &s) { return auroraCut(s.anatomy.outfit); }
bool hooded(const Scene &s) { return s.anatomy.outfit["style"] == "hooded"; }
constexpr int seamPoints = 2 * (tunicSteps + 1), tunicSeams = 4;
bool trainGrid(const Mesh &m, PatchGrid &grid) {
    grid = coatPattern(true, false).first();
    return m.points.size() == 2 * (grid.nx + 1) * (grid.ny + 1);
}
// Every strip stores its two edges side by side, and then its lining.
Path middle(const Mesh &m, int first, int rows) {
    Path path;
    for (int i = 0; i < rows; ++i)
        path << .5f * (m.points.at(first + 2 * i) + m.points.at(first + 2 * i + 1));
    return path;
}
QList<Path> halves(const Mesh &m) {
    const int rows = m.points.size() / 8;
    return {middle(m, 0, rows), middle(m, 2 * rows, rows)};
}
// A stretch of a braid and the box around it. Most of a garment is far from every braid.
struct Stretch {
    const Path *path;
    int from, to;
    V lo, hi;
};
QList<Stretch> stretches(const QList<Path> &paths, float margin) {
    constexpr int step = 8;
    QList<Stretch> parts;
    for (const auto &path : paths)
        for (int from = 0; from + 1 < path.size(); from += step) {
            Stretch part{&path, from, std::min(from + step, int(path.size()) - 1), path.at(from), path.at(from)};
            for (int k = from; k <= part.to; ++k)
                for (int axis = 0; axis < 3; ++axis) {
                    part.lo[axis] = std::min(part.lo[axis], path.at(k)[axis]);
                    part.hi[axis] = std::max(part.hi[axis], path.at(k)[axis]);
                }
            part.lo -= V(margin, margin, margin);
            part.hi += V(margin, margin, margin);
            parts << part;
        }
    return parts;
}
QList<float> distances(const Mesh &m, const QList<Path> &paths, float scale) {
    // The lift over the cloth and the distance along it are at right angles.
    const auto parts = stretches(paths, std::hypot(reach, 24.f) / scale);
    QList<float> field;
    field.reserve(m.points.size());
    for (int i = 0; i < m.points.size(); ++i) {
        const V p = m.points.at(i), n = m.normals.at(i);
        float best = noBraid * noBraid, sign = 1;
        for (const auto &part : parts) {
            if (p.x() < part.lo.x() || p.x() > part.hi.x() || p.y() < part.lo.y() || p.y() > part.hi.y() ||
                p.z() < part.lo.z() || p.z() > part.hi.z())
                continue;
            const auto &path = *part.path;
            for (int k = part.from + 1; k <= part.to; ++k) {
                const V a = path.at(k - 1), d = path.at(k) - a;
                const float t = V::dotProduct(p - a, d) / std::max(1.e-12f, d.lengthSquared());
                V away = p - a - d * std::clamp(t, 0.f, 1.f);
                // Braids lie slightly above the cloth. Measure along the surface, but never
                // through it: the opposite side of a sleeve is not next to the braid.
                const float lift = V::dotProduct(away, n);
                if (std::abs(lift) * scale > 24)
                    continue;
                away -= n * lift;
                const float gap = away.lengthSquared() * scale * scale;
                if (gap >= best)
                    continue;
                best = gap;
                sign = V::dotProduct(V::crossProduct(d, n), away) < 0 ? -1 : 1;
            }
        }
        field << (best > reach * reach ? sign * noBraid : sign * std::sqrt(best));
    }
    return field;
}
} // namespace

int paintedBraid(const Scene &s, const Mesh &m) {
    if (!aurora(s) || !m.visible)
        return -1;
    PatchGrid grid;
    if (m.name == "Wear.SleeveTrim")
        return part(s, "Doublet") && m.points.size() % 8 == 0 ? 0 : -1;
    if (m.name == "Wear.ShinTrim")
        return part(s, "Boots") && m.points.size() % 8 == 0 ? 0 : -1;
    if (m.name == "Wear.Braid" && part(s, "Doublet") && hooded(s))
        return m.points.size() == 2 * (lapelEdges + tunicSeams * seamPoints) ? lapelEdges : -1;
    if (m.name == "Wear.Braid" && part(s, "Doublet"))
        return m.points.size() == 2 * (lapelEdges + 4 * dartRows) ? lapelEdges : -1;
    if (m.name == "Wear.Piping" && panelTrain(s.anatomy.outfit)) {
        const auto *coat = part(s, "Coat");
        const int outer = m.points.size() / 2;
        return coat && coat->points.size() == 2 * trainClothPoints() && outer > trainSeamPoints()
                   ? outer - trainSeamPoints()
                   : -1;
    }
    if (m.name == "Wear.Piping")
        if (const auto *coat = part(s, "Coat"); coat && trainGrid(*coat, grid)) {
            // The last two strips are the seams. The others finish the edge of the cloth.
            const int seams = 2 * 2 * (grid.ny + 1);
            return m.points.size() / 2 > seams ? m.points.size() / 2 - seams : -1;
        }
    return -1;
}
bool drawnByShader(const Mesh &trim, const Face &face, int first) {
    const int outer = trim.points.size() / 2;
    return first >= 0 && std::ranges::all_of(face, [&](int i) { return i % outer >= first; });
}
Drapery drapery(const Scene &s, const Mesh &m) {
    if (!m.name.startsWith("Wear.") || s.anatomy.outfit.empty() || surface(s, m).role != 0) {
        const bool boots = m.name == "Wear.Boots" && aurora(s);
        if (!boots)
            return {};
    }
    const float scale = 180000.f / s.anatomy.params["height"].toDouble(180);
    const QString piece = m.name.mid(5);
    Drapery result{Drape::Plain, {}};
    QList<Path> paths;
    PatchGrid grid{};
    auto add = [&](const QString &name) {
        const auto *trim = part(s, name);
        const int first = trim ? paintedBraid(s, *trim) : -1;
        if (first == 0)
            paths << halves(*trim);
        else if (first > 0 && hooded(s))
            for (int k = 0; k < tunicSeams; ++k)
                paths << middle(*trim, first + k * seamPoints, tunicSteps + 1);
        else if (first > 0 && name == "Braid")
            paths << middle(*trim, first, dartRows) << middle(*trim, first + 2 * dartRows, dartRows);
    };
    if (piece == "Doublet") {
        result.kind = hooded(s) ? Drape::Tunic : Drape::Doublet;
        add("SleeveTrim");
        add("Braid");
    } else if (piece == "Boots" || piece == "Vamps") {
        result.kind = piece == "Vamps" && hooded(s) ? Drape::Shoes : Drape::Boots;
        if (piece == "Boots")
            add("ShinTrim");
    } else if (piece == "Cape") {
        constexpr int outer = (capeSpans + 1) * (capeSteps + 1);
        if (m.points.size() == 2 * outer) {
            result.kind = Drape::Cape;
            for (int i = 0; i < 2 * outer; ++i) {
                result.field << float(i % outer % (capeSpans + 1)) / capeSpans;
                result.down << 1 - float(i % outer / (capeSpans + 1)) / capeSteps;
            }
            return result;
        }
    } else if (piece == "Coat" && panelTrain(s.anatomy.outfit) &&
               m.points.size() == 2 * trainClothPoints()) {
        result.kind = Drape::Panels;
        for (int side = 0; side < 2; ++side)
            for (int k = 0; k < trainSheets; ++k) {
                const int spans = trainPanels[k].spans;
                for (int i = 0; i < (spans + 1) * (trainSpans + 1); ++i) {
                    result.field << 2 * k + float(i % (spans + 1)) / spans;
                    result.down << 1 - float(i / (spans + 1)) / trainSpans;
                }
            }
        return result;
    } else if (piece == "Coat") {
        result.kind = hooded(s) ? Drape::Layers : Drape::Skirt;
        const auto *trim = part(s, "Piping");
        if (trainGrid(m, grid) && trim && paintedBraid(s, *trim) > 0) {
            // The pattern of the train is a flat sheet, so its seams are exact there.
            const int outer = m.points.size() / 2, stride = grid.nx + 1;
            for (int i = 0; i < m.points.size(); ++i) {
                result.field << float(i % outer % stride) / grid.nx;
                result.down << 1 - float(i % outer / stride) / grid.ny;
            }
            return result;
        }
    } else if (piece == "Sash" && hooded(s)) {
        result.kind = Drape::Sash;
    } else if (piece == "Hood") {
        constexpr int nx = 72, ny = 56, outer = (nx + 1) * (ny + 1);
        if (m.points.size() == 2 * outer) {
            result.kind = hoodUp(s.anatomy.outfit) ? Drape::Hood : Drape::HoodDown;
            for (int i = 0; i < 2 * outer; ++i) {
                result.field << float(i % outer % (nx + 1)) / nx;
                result.down << float(i % outer / (nx + 1)) / ny;
            }
            return result;
        }
    } else if (piece == "ShoulderMantle") {
        // A cover over the shoulder and three pleats, one after another.
        constexpr int around = 37, cover = around * 9, pleat = around * 7;
        const int outer = m.points.size() / 2;
        if (outer == cover + 3 * pleat) {
            result.kind = Drape::Mantle;
            for (int side = 0; side < 2; ++side)
                for (int i = 0; i < outer; ++i)
                    result.field << (i < cover ? float(i / around) / 8 - 1
                                               : (i - cover) / pleat + float((i - cover) % pleat / around) / 6);
            return result;
        }
    }
    result.field = paths.empty() ? QList<float>(m.points.size(), noBraid) : distances(m, paths, scale);
    return result;
}
} // namespace deylam
