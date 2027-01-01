#pragma once
#include "viewport/view.h"
#include <QWidget>
class QCheckBox;
class QSlider;
class QLabel;
namespace deylam {
class BrushPanel : public QWidget {
    View &view;
    QCheckBox *symmetry, *clay;
    QSlider *radius;
    QLabel *mask;

  public:
    explicit BrushPanel(View &);
    void sync();
};
} // namespace deylam
