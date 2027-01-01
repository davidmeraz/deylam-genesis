#pragma once
#include "scene.h"

namespace deylam {
// Orthographic sheets are read left to right, then top to bottom.
inline const QStringList sheetViews{"front", "side", "back", "top"};
QStringList referenceViews(const QString &target);
QRect referenceCell(QSize size, const QString &view, int splitY = 50, int splitX = 50);
void applyReference(Scene &, const QString &target, const QString &view, const QImage &image,
                    int splitY = 50, int splitX = 50);
} // namespace deylam
