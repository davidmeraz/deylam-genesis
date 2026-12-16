#include "volume.h"
#include "anatomy.h"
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

QList<QLineF> sectionXZ(const Mesh &m, float y) {
    QList<QLineF> lines;
    for (const auto &face : m.faces) {
        for (int k = 2; k < face.size(); ++k) {
            V p[]{m.points[face[0]], m.points[face[k - 1]], m.points[face[k]]};
            QPointF hits[2];
            int n = 0;
            for (int j = 0; j < 3; ++j) {
                V a = p[j], b = p[(j + 1) % 3];
                // Half-open edges count a shared vertex once.
                if ((a.y() < y) == (b.y() < y))
                    continue;
                auto q = a + (b - a) * ((y - a.y()) / (b.y() - a.y()));
                hits[n++] = {q.x(), q.z()};
            }
            if (n == 2 && hits[0] != hits[1])
                lines.append(QLineF(hits[0], hits[1]));
        }
    }
    return lines;
}

J sectionReport(const Scene &s, const J &j) {
    auto st = bodyStudy(s);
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
