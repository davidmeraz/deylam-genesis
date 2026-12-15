#pragma once
#include "view.h"
#include <QWidget>
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
namespace deylam {
class HandPanel : public QWidget {
    View &view;
    std::function<bool(J)> dispatch;
    QComboBox *pose, *level, *zone;
    QCheckBox *heat, *overlay;
    QPushButton *repair;
    QLabel *result, *source;
    QWidget *picture;
    QList<QPushButton *> sides, angles;
    QList<QSlider *> adjustments;
    QList<QImage> plates;
    bool mirrored = false;
    bool aligned = false;
    void align(int);
    void loadSheet(QString);
    void updatePlate();

  public:
    QWidget *reference;
    HandPanel(View &, std::function<bool(J)>);
    void project(QString);
    void sync();
    void report(const J &, bool);
};
} // namespace deylam
