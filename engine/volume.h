#pragma once
#include "scene.h"
#include <QLineF>
#include <optional>
namespace deylam {
// Signed curvature estimate in inverse metres on a closed oriented mesh.
QList<float> curvature(const Mesh &);
QList<QLineF> sectionXZ(const Mesh &, float y);
struct JawSection {
    QList<QLineF> lines;
    double chinY, throatY;
    std::optional<double> chinZ, throatZ;
    QJsonValue depthMm() const {
        if (!chinZ || !throatZ)
            return QJsonValue::Null;
        return (*chinZ - *throatZ) * 1000;
    }
};
JawSection jawSection(const Mesh &, const Anatomy &, double offsetMm = 0);
J sectionReport(const Scene &, const J &);
J volumeBody(Scene &, const J &, Scene *candidate = nullptr);
} // namespace deylam
