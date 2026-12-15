#pragma once
#include "scene.h"
#include <array>
namespace deylam {
inline const QStringList plateNames{"front", "side", "back"};
struct Silhouette {
    QRect bounds;
    QList<QPair<int, int>> spans;
    double neck = 0, gap = 0, center = 0;
    double width(double fraction) const;
};
Silhouette silhouette(const QImage &, QImage *mask = nullptr);
struct Comparison {
    J report;
    QMap<QString, QImage> images;
};
Comparison compareViews(const Scene &, bool outfit, bool motion);
QImage readPlate(QString path);
// Neck and crotch positions, four transverse widths and three sagittal widths,
// in fractions of total figure height.
using Measurements = std::array<double, 9>;
Measurements projections(bool female, const J &params);
J estimateBody(bool female, const Measurements &);
J intelligenceCommand(Scene &, const J &);
} // namespace deylam
