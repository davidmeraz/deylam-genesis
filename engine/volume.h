#pragma once
#include "scene.h"
#include <QLineF>
#include <optional>
namespace deylam {
// Signed curvature estimate in inverse metres on a closed oriented mesh.
QList<float> curvature(const Mesh &);
QList<QLineF> sectionXZ(const Mesh &, float y);
struct FaceSection {
    int heightMm;
    QList<QLineF> lines;
    QLineF chord;
    QJsonValue widthMm() const {
        if (chord.isNull())
            return QJsonValue::Null;
        return chord.length() * 1000;
    }
};
FaceSection faceSection(const Mesh &, const Anatomy &, bool cheeks);
struct FacialPlanes {
    static constexpr int blend = 46, underside = 35, projection = 48, plane = 12;
};
struct ChinProfile {
    static constexpr int projection = -3, height = 12, roundness = 35, definition = 100;
};
using JawLayers = std::array<float, 5>;
inline const QStringList jawControls{"masseter", "jawThickness", "mandibleAngle", "submandibular",
                                     "neckClearance"};
inline constexpr std::array<int, 5> jawDefaults{55, 74, 58, 65, 60};
QList<JawLayers> jawLayerMap(const Mesh &, const Anatomy &);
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
