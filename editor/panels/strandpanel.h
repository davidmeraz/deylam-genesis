#pragma once
#include "viewport/view.h"
#include <QWidget>
class QComboBox;
class QSlider;
class QCheckBox;
class QLabel;
class QPushButton;
namespace deylam {
class StrandPanel : public QWidget {
    View &view;
    std::function<bool(J)> dispatch;
    QComboBox *profile, *lock, *xray;
    QSlider *opacity;
    QLabel *opacityValue;
    QCheckBox *show, *solo, *protect;
    QPushButton *create, *preview, *color;
    QLabel *status;
    QWidget *tools, *part;
    Scene before;
    struct Row {
        QSlider *slider;
        QLabel *label;
    };
    QMap<QString, Row> controls;

  public:
    StrandPanel(View &, std::function<bool(J)>);
    void sync();
};
} // namespace deylam
