#pragma once
#include "view.h"
#include <QWidget>
#include <QTimer>

class QCheckBox;
class QPushButton;
class QSpinBox;
class QComboBox;
class QLabel;
namespace deylam {
class MotionTrack;
class MotionPanel : public QWidget {
    View &view;
    std::function<bool(J)> dispatch;
    QTimer timer;
    QElapsedTimer elapsed;
    double start = 0;
    QWidget *controls;
    QPushButton *create, *playback, *remove, *savePose, *saveFoot;
    QComboBox *bone, *clips, *speed, *curve;
    MotionTrack *track;
    QCheckBox *physics, *bones, *loop, *allKeys;
    QSpinBox *frame, *length, *target, *wind, *damping, *angle[3];
    QLabel *status, *keys;
    QPushButton *previous, *next, *moveKey, *copyKey;
    void updateActions();

  public:
    QWidget *sheet;
    MotionPanel(View &, std::function<bool(J)>);
    void sync();
    void play(bool);
    void timeline();
};
} // namespace deylam
