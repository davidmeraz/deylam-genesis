#include "anatomy/volume.h"
#include "anatomy/anatomy.h"
namespace deylam {
QList<float> curvature(const Mesh &m) {
    require(m.normals.size() == m.points.size(), "La malla necesita normales");
    QList<float> bend(m.points.size()), length(m.points.size());
    for (const auto &face : m.faces)
        for (int k = 0; k < face.size(); ++k) {
            int i = face[k], j = face[(k + 1) % face.size()];
            V d = m.points[i] - m.points[j];
            float l = d.length();
            if (l > 1.e-8f) {
                bend[i] += 2 * V::dotProduct(m.normals[i], d) / l;
                length[i] += l;
            }
        }
    for (int i = 0; i < bend.size(); ++i)
        if (length[i] > 0)
            bend[i] /= length[i];
    return bend;
}

static QList<QLineF> section(const Mesh &m, int axis, float position) {
    QList<QLineF> lines;
    for (const auto &face : m.faces) {
        for (int k = 2; k < face.size(); ++k) {
            V p[]{m.points[face[0]], m.points[face[k - 1]], m.points[face[k]]};
            QPointF hits[2];
            int n = 0;
            for (int j = 0; j < 3; ++j) {
                V a = p[j], b = p[(j + 1) % 3];
                // Half-open edges count a shared vertex once.
                if ((a[axis] < position) == (b[axis] < position))
                    continue;
                auto q = a + (b - a) * ((position - a[axis]) / (b[axis] - a[axis]));
                hits[n++] = axis == 1 ? QPointF(q.x(), q.z()) : QPointF(q.z(), q.y());
            }
            if (n == 2 && hits[0] != hits[1])
                lines.append(QLineF(hits[0], hits[1]));
        }
    }
    return lines;
}

QList<QLineF> sectionXZ(const Mesh &m, float y) { return section(m, 1, y); }

// The widest point on the slice can be the neck or the back of the head.
// Measure the chord at a fixed depth in the same frame as the guide instead.
FaceSection faceSection(const Mesh &mesh, const Anatomy &a, bool cheeks) {
    const float unit = a.params["height"].toDouble() * .01 / a.params["heads"].toDouble() / 225;
    V origin = bodyLandmark(a, {0, 1800, 0}) - V(0, 225 * unit, 0);
    FaceSection cut;
    cut.heightMm = qRound((origin.y() - a.origin.y() + (cheeks ? 63 : 24) * unit) * 1000);
    const double z = origin.z() + (cheeks ? 86 : 42) * unit;
    cut.lines = sectionXZ(mesh, a.origin.y() + cut.heightMm * .001f);
    double left = origin.x(), right = origin.x();
    for (auto line : cut.lines) {
        if ((line.y1() < z) == (line.y2() < z))
            continue;
        double x = line.pointAt((z - line.y1()) / line.dy()).x();
        left = std::min(left, x);
        right = std::max(right, x);
    }
    if (left < origin.x() && right > origin.x())
        cut.chord = QLineF(left, z, right, z);
    return cut;
}

// Sagittal coordinates are (forward, up) in the same space as the mesh.
// Limit the section to the lower face and upper neck, excluding chest and arms.
JawSection jawSection(const Mesh &m, const Anatomy &a, double offsetMm) {
    const float unit = a.params["height"].toDouble() * .01 / a.params["heads"].toDouble() / 225;
    const V chin = bodyLandmark(a, {0, 1800, 0}) - V(0, 225 * unit, 0);
    const float x = chin.x() + offsetMm * .001;
    JawSection cut;
    // Sample slightly above the nominal lower pole. At the pole a small
    // elevation of the chin can make the ray hit the neck instead.
    cut.chinY = chin.y() + 8 * unit;
    cut.throatY = chin.y() - 18 * unit;
    auto lines = section(m, 0, x);
    for (auto l : lines) {
        if (std::min(l.y1(), l.y2()) < chin.y() - 70 * unit ||
            std::max(l.y1(), l.y2()) > chin.y() + 75 * unit)
            continue;
        cut.lines << l;
        for (auto sample : {std::pair{cut.chinY, &cut.chinZ}, std::pair{cut.throatY, &cut.throatZ}}) {
            auto [y, z] = sample;
            if ((l.y1() < y) == (l.y2() < y))
                continue;
            double hit = l.pointAt((y - l.y1()) / l.dy()).x();
            if (!*z || hit > **z)
                *z = hit;
        }
    }
    return cut;
}

J sectionReport(const Scene &s, const J &j) {
    auto st = bodyStudy(s);
    if (j.contains("offsetMm")) {
        double offset = j["offsetMm"].toDouble(100);
        require(!j.contains("heightMm") && std::abs(offset) <= 35,
                "Usa solo un desplazamiento sagital de −35 a 35 mm");
        auto cut = jawSection(st.active(), st.anatomy, offset);
        require(!cut.lines.empty(), "El plano no cruza la mandíbula");
        A segments;
        for (auto line : cut.lines)
            segments.append(A{line.x1() * 1000, line.y1() * 1000, line.x2() * 1000, line.y2() * 1000});
        return {{"plane", "sagittal"},
                {"offsetMm", offset},
                {"segmentsMm", segments},
                {"chinHeightMm", cut.chinY * 1000},
                {"throatHeightMm", cut.throatY * 1000},
                {"submentalDepthMm", cut.depthMm()}};
    }
    double height = j["heightMm"].toDouble(-1);
    require(height > 0 && height < s.anatomy.params["height"].toDouble() * 10,
            "Altura de corte inválida");
    auto lines = sectionXZ(st.active(), s.anatomy.origin.y() + height * .001);
    require(!lines.empty(), "El plano no cruza el cuerpo");
    A segments;
    double x0 = 1e9, z0 = x0, x1 = -x0, z1 = -z0;
    for (auto line : lines) {
        for (auto p : {line.p1(), line.p2()}) {
            x0 = std::min(x0, p.x());
            x1 = std::max(x1, p.x());
            z0 = std::min(z0, p.y());
            z1 = std::max(z1, p.y());
        }
        segments.append(A{line.x1() * 1000, line.y1() * 1000, line.x2() * 1000, line.y2() * 1000});
    }
    return {{"heightMm", height},
            {"widthMm", (x1 - x0) * 1000},
            {"depthMm", (z1 - z0) * 1000},
            {"segmentsMm", segments}};
}
} // namespace deylam
