#pragma once
#include "view.h"
#include <QWidget>
#include <QTimer>
class QSlider;
class QCheckBox;
class QPushButton;
class QSpinBox;
class QComboBox;
class QLabel;
namespace deylam {
class MotionPanel : public QWidget {
    View &view;
    std::function<bool(J)> dispatch;
    QTimer timer;
    QElapsedTimer elapsed;
    int start = 0;
    QWidget *controls;
    QPushButton *create, *playback, *remove, *savePose, *saveFoot;
    QComboBox *bone, *clips;
    QSlider *track;
    QCheckBox *physics, *bones;
    QSpinBox *frame, *wind, *damping, *angle[3];
    QLabel *status, *keys;

  public:
    MotionPanel(View &, std::function<bool(J)>);
    void sync();
    void play(bool);
    void timeline();
};
} // namespace deylam
