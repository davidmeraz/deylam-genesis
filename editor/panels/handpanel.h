#pragma once
#include "viewport/view.h"
#include "anatomy/handcomparison.h"
#include <QTimer>
#include <QWidget>
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
namespace deylam {
class HandPlate;
class LimbPanel : public QWidget {
    View &view;
    View::LimbStudy &study;
    std::function<bool(J)> dispatch;
    QComboBox *pose, *level, *zone;
    QCheckBox *heat, *overlay;
    QPushButton *repair;
    QLabel *result, *source;
    HandPlate *picture;
    QPushButton *original, *compareButton, *volumeButton, *open;
    QWidget *volumeTools, *alignment;
    QSlider *slicePosition;
    QComboBox *baseline;
    QLabel *position;
    void updateSection();
    QLabel *legend, *summary;
    Comparison comparison;
    QTimer delay;
    void schedule();
    void displayComparison();
    QList<QPushButton *> sides, angles;
    QList<QSlider *> adjustments;
    QList<QImage> plates;
    bool mirrored = false;
    bool aligned = false;
    void align(int);
    void alignFront(bool left);
    void loadSheet(QString);
    void updatePlate();

  public:
    QWidget *reference;
    LimbPanel(View &, std::function<bool(J)>, bool feet = false);
    void project(QString);
    void sync();
    Comparison compare(bool show);
    void report(const J &, bool);
};
} // namespace deylam
