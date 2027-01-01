#pragma once
#include "viewport/view.h"
#include <QWidget>
class QLabel;
class QPushButton;
class QSpinBox;
namespace deylam {
class TopologyPanel : public QWidget {
    View &view;
    QLabel *summary, *forecast, *hint;
    QPushButton *project, *draw, *subdivide, *select;
    QSpinBox *levels;
    int next = 0;
    void predict();

  public:
    TopologyPanel(View &, std::function<bool(J)>);
    void sync();
};
} // namespace deylam
