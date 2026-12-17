#pragma once
#include "view.h"
#include <QWidget>
class QCheckBox;
namespace deylam {
class RigPanel : public QWidget {
    View &view;
    QCheckBox *toggle;
    QWidget *options;

  public:
    RigPanel(View &, std::function<bool(J)>);
    void sync();
};
} // namespace deylam
