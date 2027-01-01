#pragma once
#include "anatomy/hands.h"
#include <QLineF>

namespace deylam {
inline const QStringList volumeViews{"palmThumb", "palmLittle", "fingertips", "palmTips"};
inline const QStringList volumeLabels{"Palma · pulgar 45°", "Palma · meñique 45°", "Desde las yemas",
                                      "Palma inclinada"};

// The plot always has the thumb on the left and the back of the hand at the top.
// Coordinates and extents are in millimetres in a wrist-relative frame.
struct HandSection {
    QList<QLineF> lines;
    QRectF bounds;
};
struct HandVolume {
    struct Surface {
        QList<V> points;
        QList<std::array<int, 3>> triangles;
        HandSection section(float distance) const;
    };
    Surface active, opposite, rest;
    QList<int> indices;
    V wrist, across, reach, dorsal;
    float length = 0;
    std::array<HandFrame, 4> cameras;
    V world(QPointF p, float distance) const;
};
HandVolume handVolume(const Scene &study, bool left, int test, bool foot = false);
} // namespace deylam
