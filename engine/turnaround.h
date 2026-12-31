#pragma once
#include "scene.h"
#include <optional>
namespace deylam {
// Drawings of a character: its head with hair, its dressed body, the head without hair, its expressions and each garment alone.
inline const QStringList turnaroundRows{"head", "body", "face", "expression", "clothes", "belt", "cape", "boots"};
inline bool isGarment(const QString &row) { return turnaroundRows.indexOf(row) >= 4; }
QStringList turnaroundViews(const QString &row); // The front, or the first expression, comes first
// Square window over the model. A drawing made on a capture of it lands in the same place.
struct ViewFrame {
    V anchor;
    float height = 0;
};
struct HeightLine {
    QString label;
    float y; // Scene units
};
ViewFrame turnaroundFrame(const Scene &, const QString &row);
QList<HeightLine> turnaroundLines(const Scene &, const QString &row);
// The model seen in that window, over a plain background. The rows without hair leave it out.
QImage turnaroundImage(const Scene &, const QString &row, const QString &view, int size = 1024);
// Part of the image that the figure covers, from 0 to 1. Needs a plain background.
std::optional<QRectF> figureArea(const QImage &);
// Frame of a drawing. The soles and the crown of a body match the ones of the model.
ViewFrame drawingFrame(const Scene &, const QString &row, const QImage &);
// Scene references that a drawing fills. A head with hair also serves the face until there is one without it. The plates of the bare body are never among them.
QStringList drawingKeys(const QString &row, const QString &view);
void placeDrawing(Scene &, const QString &row, const QString &view, const QImage &);
QList<QColor> mainColors(const QImage &, int count);
} // namespace deylam
