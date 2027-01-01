#pragma once
#include "viewport/view.h"
#include <QWidget>
class QCheckBox;
class QSpinBox;
class QLabel;
namespace deylam {
class RigPanel : public QWidget {
    View &view;
    QCheckBox *toggle;
    QMap<QString, QCheckBox *> switches;
    QSpinBox *muscle, *balance, *pelvis[3];
    QSpinBox *offset[3];
    QLabel *selected;
    QWidget *options;

  public:
    RigPanel(View &, std::function<bool(J)>);
    void sync();
};
} // namespace deylam
