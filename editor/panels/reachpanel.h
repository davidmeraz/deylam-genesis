#pragma once
#include "viewport/view.h"
#include <QTimer>
#include <QWidget>
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;

namespace deylam {
class ReferencePlate;
class Section;
// Tools of a whole arm or both legs, and the drawing of the zone beside the viewport.
class ReachPanel : public QWidget {
    View &view;
    View::LimbStudy &study;
    std::function<bool(J)> dispatch;
    Section *poses, *sculpting, *polishing, *drawing, *details;
    QComboBox *pose, *level, *region;
    QCheckBox *heat, *curvature, *overlay, *useDetail;
    QSpinBox *definition;
    QSlider *opacity;
    QLabel *review, *summary, *legend, *source;
    QPushButton *original, *compareButton, *remove;
    QList<QPushButton *> sides, angles, perView;
    ReferencePlate *plate;
    QTimer delay;
    Comparison comparison;
    QString folder;
    const QString name; // arms or legs, as in its commands
    void addPoses();
    void addSculpting();
    void addPolish();
    void addDrawing();
    void addDetails();
    void schedule();
    void displayPlate();
    QString key(int view) const { return name + '_' + study.zone().views()[view]; }

  public:
    QWidget *reference;
    ReachPanel(View &, std::function<bool(J)>, bool legs);
    void project(const QString &file);
    void sync();
    Comparison compare(bool show);
    void report(const J &);
};
} // namespace deylam
