#pragma once
#include "scene.h"
#include <array>
namespace deylam {
inline const QStringList plateNames{"front", "side", "back"};
// Every view of a turnaround. The first three are required to compare.
inline const QStringList bodyViews{"front",     "side",   "back",         "top",
                                   "sideRight", "bottom", "quarterFront", "quarterBack"};
// Numbered file of each view, without its extension.
inline const QStringList bodyViewFiles{"01_Frente",
                                       "03_Perfil_izquierdo",
                                       "02_Espalda",
                                       "05_Superior",
                                       "04_Perfil_derecho",
                                       "06_Inferior",
                                       "07_Tres_cuartos_frontal",
                                       "08_Tres_cuartos_posterior"};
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
    // Posed meshes and drawings behind the scores, kept to redraw a view in detail.
    QList<Mesh> figure;
    QMap<QString, QImage> drawings;
};
// A compared view with a shaded model. Both images keep the registration of
// the score and are transparent outside their figure.
struct Closeup {
    QImage model, drawing;
};
// The size is the height of the figure in pixels, or the arm span seen from
// above. Zero follows the resolution of the drawing.
Closeup closeup(const Comparison &, const QString &view, int size = 0);
// The drawing where both figures agree, turquoise where only the model is
// filled and coral where only the drawing is.
QImage differencePicture(const Closeup &);
// From the drawing (0) to the model (1). Both outlines stay on top, and turn
// white where they meet.
QImage blendPicture(const Closeup &, double model);
// Bounds in mask pixels, without full-body landmark detection.
QRect regionMask(const QImage &, QImage &mask);
// The same in any direction. A limb may be cut by the edges of its picture.
QRect figureMask(const QImage &, QImage &mask, bool limb = false);
QImage overheadMask(const QImage &, QImage *plate = nullptr, QRectF *normalizedBounds = nullptr);
inline const QStringList bandNames{"head", "arms", "torso", "thighs", "calves", "feet"};
inline constexpr std::array<int, 7> bandEdges{0, 77, 125, 258, 383, 480, 512};
// Registered masks and true extents for solving residuals in the same frame as the score.
struct Registration {
    V low, high;
    std::array<QImage, 3> targets;
};
// tpose levels the arms of a native body, without a clip, to match drawings in T.
Comparison compareViews(const Scene &, bool outfit, bool motion, Registration * = nullptr,
                        bool tpose = false);
J loadHeadSheet(Scene &, QString path);
QString bodyReferencePrefix(const Scene &);
Comparison compareBody(const Scene &, bool motion, Registration * = nullptr, bool tpose = false);
Comparison compareSelection(const Scene &, const J &);
Comparison compareHead(const Scene &, bool motion, Registration * = nullptr, bool tpose = false);
J fitHead(Scene &, bool motion, bool preview, int iterations, int strength, bool tpose = false);
QImage readPlate(QString path);
// Files of a folder by view. Fails when a required view is missing.
QMap<QString, QString> folderViews(const QString &path);
// Place a drawing on a figure of the given height that stands on the floor.
void standPlate(Reference &, const Silhouette &, float height);
// Place a view from above or below by its arm span.
void layPlate(Reference &, double span, float height);
// Neck and crotch positions, four transverse widths and three sagittal widths,
// in fractions of total figure height.
using Measurements = std::array<double, 9>;
Measurements projections(bool female, const J &params);
J estimateBody(bool female, const Measurements &);
J refineSilhouette(Scene &, const J &);
J intelligenceCommand(Scene &, const J &);
} // namespace deylam
