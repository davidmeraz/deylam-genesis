#pragma once
#include <QImage>
namespace deylam {
// The figure of a drawing, without its plain paper. An image without plain paper comes back as it is.
QImage cutout(const QImage &);
// The same, kept while the image is in use. The original stays untouched for the measures that need its paper.
QImage withoutPaper(const QImage &);
// Only the part of the image that the figure fills, for a small panel.
QImage figureOnly(const QImage &);
// Over plain gray, for whatever does not understand transparency.
QImage onPaper(const QImage &);
} // namespace deylam
