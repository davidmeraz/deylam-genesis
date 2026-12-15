#pragma once
#include "view.h"
#include <QWidget>
class QSlider;
class QComboBox;
class QCheckBox;
class QLabel;
class QDoubleSpinBox;
class QPushButton;
namespace deylam {
class AnatomyPanel : public QWidget {
    View &view;
    std::function<bool(J)> dispatch;
    QLabel *status, *review;
    QComboBox *level, *region, *armTest, *legTest;
    QCheckBox *heat;
    QPushButton *clearLayer;
    QWidget *workspace;
    QCheckBox *pose, *overlay;
    QPushButton *bind, *reset, *refine;
    QWidget *form;
    struct Row {
        QSlider *slider;
        QDoubleSpinBox *field;
    };
    QList<Row> rows;
    Scene before;
    void captureBase();

  public:
    AnatomyPanel(View &, std::function<bool(J)>);
    void sync();
    void report(const J &);
};
} // namespace deylam
