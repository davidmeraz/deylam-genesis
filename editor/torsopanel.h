#pragma once
#include "view.h"
#include <QTimer>
#include <QWidget>
class QLabel;
class QCheckBox;
class QComboBox;
class QPushButton;
class QSlider;

namespace deylam {
class TorsoPlate;
class TorsoPanel : public QWidget {
    View &view;
    View::LimbStudy &study;
    std::function<bool(J)> dispatch;
    QComboBox *pose, *level, *zone;
    QCheckBox *heat, *overlay;
    QLabel *source, *review, *legend, *summary;
    QPushButton *compareButton, *reset;
    QList<QPushButton *> angles;
    QList<QSlider *> sliders;
    TorsoPlate *plate;
    std::array<Reference, 4> defaults;
    QTimer delay;
    Comparison comparison;
    std::array<QString, 2> paths;
    void loadSheet(QString, bool profiles);
    void schedule();
    void displayPlate();

  public:
    QWidget *reference;
    TorsoPanel(View &, std::function<bool(J)>);
    void project(QString);
    void sync();
    Comparison compare(bool show);
    void report(const J &);
};
} // namespace deylam
