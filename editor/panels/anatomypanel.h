#pragma once
#include "ui/section.h"
#include "viewport/view.h"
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
    Section *proportions, *sculpting, *references, *poses, *frames, *creation;
    QComboBox *level, *region, *armTest, *legTest;
    QCheckBox *heat;
    QPushButton *clearLayer;
    QCheckBox *pose, *overlay;
    QPushButton *bind, *refine;
    struct Row {
        QSlider *slider;
        QDoubleSpinBox *field;
    };
    QList<Row> rows;
    Scene before;
    bool linked = true;
    void captureBase();
    void addProportions();
    void addSculpting();
    QWidget *polishTools();
    void addReferences();
    void addPoses();
    void addFrames();
    void addCreation();

  public:
    AnatomyPanel(View &, std::function<bool(J)>);
    void sync();
    void report(const J &);
};
} // namespace deylam
