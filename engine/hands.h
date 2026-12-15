#pragma once
#include "motion.h"

namespace deylam {
inline const QStringList handViews{"dorsal", "palm", "thumb", "little"};
inline const QStringList handTests{"normal", "spread", "grip", "wristFlex", "wristExtend"};
struct HandFrame {
    V center;
    QQuaternion orientation;
    float span;
};
HandFrame handFrame(const Rig &, bool left, int view);
QList<QImage> handPlates(const QImage &);
J handCommand(Scene &, const J &);
} // namespace deylam
