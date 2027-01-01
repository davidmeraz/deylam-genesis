#pragma once
#include "animation/motion.h"

namespace deylam {
inline const QStringList handViews{"dorsal", "palm", "thumb", "little"};
inline const QStringList handLabels{"Dorso", "Palma", "Perfil del pulgar", "Perfil del meñique"};
inline const QStringList handTests{"normal",      "spread",     "grip", "wristFlex",
                                   "wristExtend", "opposition", "pinch"};
struct HandFrame {
    V center;
    QQuaternion orientation;
    float span;
};
HandFrame handFrame(const Rig &, bool left, int view);
QImage limbForeground(const QImage &);
QList<QImage> limbColumns(const QImage &foreground, int count = 4);
QList<QImage> handPlates(const QImage &);
QList<float> handMask(const Mesh &, int level, QString zone, bool left, bool mirror);
QPointF alignHand(const Mesh &, bool left, const HandFrame &, const QImage &);
J limbCommand(Scene &, const J &);
} // namespace deylam
