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
// Bounds in mask pixels, without full-body landmark detection.
QRect regionMask(const QImage &, QImage &mask);
QImage overheadMask(const QImage &, QImage *plate = nullptr, QRectF *normalizedBounds = nullptr);
inline const QStringList bandNames{"head", "arms", "torso", "thighs", "calves", "feet"};
inline constexpr std::array<int, 7> bandEdges{0, 77, 125, 258, 383, 480, 512};
// Registered masks and true extents for solving residuals in the same frame as the score.
struct Registration {
    V low, high;
    std::array<QImage, 3> targets;
};
Comparison compareViews(const Scene &, bool outfit, bool motion, Registration * = nullptr);
J loadHeadSheet(Scene &, QString path);
QString bodyReferencePrefix(const Scene &);
Comparison compareBody(const Scene &, bool motion, Registration * = nullptr);
Comparison compareSelection(const Scene &, const J &);
Comparison compareHead(const Scene &, bool motion, Registration * = nullptr);
J fitHead(Scene &, bool motion, bool preview, int iterations, int strength);
QImage readPlate(QString path);
// Neck and crotch positions, four transverse widths and three sagittal widths,
// in fractions of total figure height.
using Measurements = std::array<double, 9>;
Measurements projections(bool female, const J &params);
J estimateBody(bool female, const Measurements &);
J refineSilhouette(Scene &, const J &);
J intelligenceCommand(Scene &, const J &);
} // namespace deylam
