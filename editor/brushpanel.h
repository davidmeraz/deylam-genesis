#pragma once
#include "view.h"
#include <QWidget>
class QCheckBox;
class QSlider;
namespace deylam {
class BrushPanel : public QWidget {
    View &view;
    QCheckBox *symmetry, *clay;
    QSlider *radius;

  public:
    explicit BrushPanel(View &);
    void sync();
};
} // namespace deylam
