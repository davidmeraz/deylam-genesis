#pragma once
#include "view.h"
#include <QWidget>
class QCheckBox;
class QSlider;
namespace deylam {
class BrushPanel : public QWidget {
    View &view;
    QCheckBox *symmetry;
    QSlider *radius;

  public:
    explicit BrushPanel(View &);
    void sync();
};
} // namespace deylam
