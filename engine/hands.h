#pragma once
#include "motion.h"

namespace deylam {
inline const QStringList handViews{"dorsal", "palm", "thumb", "little"};
inline const QStringList handTests{"normal",      "spread",     "grip", "wristFlex",
                                   "wristExtend", "opposition", "pinch"};
struct HandFrame {
    V center;
    QQuaternion orientation;
    float span;
};
HandFrame handFrame(const Rig &, bool left, int view);
QList<QImage> handPlates(const QImage &);
QList<float> handMask(const Mesh &, int level, QString zone, bool left, bool mirror);
QPointF alignHand(const Mesh &, bool left, const HandFrame &, const QImage &);
J limbCommand(Scene &, const J &);
} // namespace deylam
