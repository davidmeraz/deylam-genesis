#include "references/intelligence.h"
#include "references/cranium.h"
#include "appearance/identity.h"
#include "animation/motion.h"
#include "appearance/strands.h"

namespace deylam {
J loadHeadSheet(Scene &s, QString path) {
    auto image = readPlate(path);
    auto refs = s.refs;
    // Keep a second set of views. Ordinary comparisons still use the styled figure.
    int w = image.width() / 2, h = image.height() / 2;
    const QStringList order{"front", "back", "side", "top"};
    for (int i = 0; i < 4; i++) {
        Reference ref;
        ref.image = image.copy((i % 2) * w, (i / 2) * h, w, h);
        if (i == 3)
            overheadMask(ref.image);
        else
            silhouette(ref.image);
        refs["head_" + order[i]] = ref;
    }
    s.refs = std::move(refs);
    return {{"views", 4}, {"order", A::fromStringList(order)}};
}
Comparison compareHead(const Scene &s, bool motion, Registration *frame, bool tpose) {
    Scene study = s;
    for (const auto &name : plateNames) {
        auto key = "head_" + name;
        require(s.refs.contains(key), "Carga la lámina sin cabello de cuatro vistas");
        study.refs[name] = s.refs.value(key);
    }
    if (s.refs.contains("head_top"))
        study.refs["top"] = s.refs.value("head_top");
    else
        study.refs.remove("top");
    for (auto &m : study.meshes)
        if (m.name.startsWith("Hair."))
            m.visible = false;
    auto result = compareViews(study, false, motion, frame, tpose);
    result.report["head"] = true;
    return result;
}
namespace {
constexpr int rows = bandEdges[1];
struct Span {
    float left = 1e5f, right = -1e5f;
    void add(float x) {
        left = std::min(left, x);
        right = std::max(right, x);
    }
};
using Contour = std::array<Span, rows>;
struct Point {
    V local;
    bool ear;
};
// Optimise the profile of the unstyled skull and both ears using only the
// edges around the portrait. The final acceptance test renders all triangles.
struct Study {
    QList<Point> points;
    QList<Edge> edges;
    std::array<Contour, 3> target;
    QMatrix4x4 pose;
    V chin, center;
    float unit, scale, top;
    Study(Scene s, const Registration &frame, bool posed) {
        scale = bandEdges.back() / (frame.high.y() - frame.low.y());
        top = frame.high.y();
        center = (frame.low + frame.high) * .5f;
        unit = headUnit(s.anatomy);
        chin = V(0, s.anatomy.params["height"].toDouble() * .01 - 225 * unit, 0);
        if (posed)
            pose = sampleClip(skeleton(s), s.motion).at(s.motion.frame).skin[Head];
        for (int side = 0; side < 3; side++) {
            const auto &im = frame.targets[side];
            for (int y = 0; y < rows; y++)
                for (int x = 0; x < im.width(); x++)
                    if (qRed(im.pixel(x, y))) {
                        target[side][y].add(x - im.width() * .5f);
                        target[side][y].add(x + 1 - im.width() * .5f);
                    }
        }
        // Evaluate once with the new controls at zero. This avoids accumulating
        // deformations when the artist fits the same portrait a second time.
        for (auto t : traits)
            if (cranialTrait(QString::fromLatin1(t.key)))
                s.anatomy.identity[t.key] = 0;
        evaluateBody(s, s.anatomy.params);
        for (const auto &m : std::as_const(s.meshes)) {
            bool ear = m.name == "Face.Ears";
            if (!m.visible || (!ear && m.name != "Body"))
                continue;
            QList<int> index(m.points.size(), -1);
            for (int i = 0; i < m.points.size(); i++) {
                V v = (m.points[i] - chin) / unit;
                if (!ear && (v.y() < -66 || std::abs(v.x()) > 140))
                    continue;
                index[i] = points.size();
                points << Point{v, ear};
            }
            for (auto &face : m.faces)
                for (int i = 0; i < face.size(); i++) {
                    int u = index[face[i]], v = index[face[(i + 1) % face.size()]];
                    if (u >= 0 && v > u)
                        edges.append({u, v});
                }
        }
    }
    double loss(const J &values) const {
        Cranium skull(values);
        QList<V> projected;
        projected.reserve(points.size());
        for (auto &p : points) {
            V v = pose.map(chin + unit * skull.project(p.local, p.ear));
            projected << V(v.x() - center.x(), top - v.y(), center.z() - v.z()) * scale;
        }
        std::array<Contour, 3> model{};
        for (auto [u, v] : edges) {
            V a = projected[u], b = projected[v];
            if (a.y() > b.y())
                std::swap(a, b);
            if (b.y() <= a.y())
                continue;
            for (int y = std::max(0, int(std::ceil(a.y() - .5f))); y < rows && y + .5f <= b.y(); y++) {
                V q = a + (b - a) * ((y + .5f - a.y()) / (b.y() - a.y()));
                model[0][y].add(q.x());
                model[1][y].add(q.z());
                model[2][y].add(-q.x());
            }
        }
        double sum = 0;
        for (int side = 0; side < 3; side++)
            for (int y = 1; y < rows; y++) {
                auto a = model[side][y], b = target[side][y];
                if (b.left > b.right)
                    continue;
                sum += std::min(25.f, std::abs(a.left - b.left) + std::abs(a.right - b.right));
            }
        return sum;
    }
};
bool improved(const J &before, const J &after) {
    bool better = false;
    for (auto &key : plateNames) {
        auto score = [&](const J &r) {
            return r["views"].toObject()[key].toObject()["headIoU"].toDouble();
        };
        if (score(after) < score(before))
            return false;
        better |= score(after) > score(before);
    }
    return better;
}
} // namespace
J fitHead(Scene &s, bool motion, bool preview, int iterations, int strength, bool tpose) {
    require(!s.anatomy.identity.empty(), "Crea una identidad facial primero");
    require(!s.anatomy.identity.value("useSculptedHead").toBool(),
            "Desactiva el vínculo con Cabeza y cuello para ajustar el cráneo paramétrico");
    Registration frame;
    auto before = compareHead(s, motion, &frame, tpose).report;
    Study study(s, frame, before["posed"].toBool());
    auto p = s.anatomy.identity;
    double best = study.loss(p);
    for (int n = 0; n < iterations; n++) {
        int step = std::max(2, 40 >> n);
        for (auto t : traits) {
            if (!cranialTrait(QString::fromLatin1(t.key)))
                continue;
            int current = p[t.key].toInt();
            for (int k : {-2, -1, 1, 2}) {
                int value = std::clamp(current + k * step, t.min, t.max);
                J candidate = p;
                candidate[t.key] = value;
                auto loss = study.loss(candidate);
                if (loss + .05 < best) {
                    best = loss;
                    p = candidate;
                }
            }
        }
    }
    A steps;
    J after = before, edits;
    for (int attempt = 0; attempt < 3; attempt++) {
        J values;
        for (auto t : traits)
            if (cranialTrait(QString::fromLatin1(t.key))) {
                int a = s.anatomy.identity[t.key].toInt(), b = p[t.key].toInt();
                int v = qRound(std::lerp(double(a), double(b), strength * .01 / (1 << attempt)));
                if (v != a)
                    values[t.key] = v;
            }
        if (values.isEmpty())
            break;
        Scene next = s;
        execute(next, {{"command", "identity.set"}, {"values", values}});
        auto scores = compareHead(next, motion, nullptr, tpose).report;
        if (!improved(before, scores))
            continue;
        require(currentMaster(next) && s.meshes.first().faces == next.meshes.first().faces,
                "Se perdió la base");
        after = scores;
        steps << after["views"];
        edits = values;
        if (!preview)
            s = std::move(next);
        break;
    }
    return {{"before", before},   {"after", after},
            {"steps", steps},     {"values", edits},
            {"region", "head"},   {"top", false},
            {"preview", preview}, {"applied", !preview && !steps.empty()}};
}
} // namespace deylam
