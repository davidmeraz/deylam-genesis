#pragma once
#include "viewport/view.h"
#include <QWidget>
#include <QTimer>

class QSlider;
class QCheckBox;
class QPushButton;
class QSpinBox;
class QComboBox;
class QLineEdit;
class QLabel;
class QFormLayout;
class QVBoxLayout;
namespace deylam {
class MotionTrack;
class ClipPictures;
class ClipShelf;
class CurveEditor;
class LayerPanel;
class RigPanel;
class MotionPanel : public QWidget {
    RigPanel *anatomyRig;
    View &view;
    std::function<bool(J)> dispatch;
    QTimer timer;
    QElapsedTimer elapsed;
    double start = 0;
    QWidget *controls;
    QPushButton *importTake;
    QCheckBox *inPlace;
    bool lastOpen = false;
    QPushButton *create, *store, *forget, *playback, *remove, *savePose, *saveFoot;
    QComboBox *bone, *speed, *curve;
    ClipPictures *pictures;
    ClipShelf *shelf;
    QLineEdit *search;
    QComboBox *category;
    void filterLibrary();
    void recall(const QString &name);
    bool keepWork(); // Asks before a clip without a name leaves the screen. False cancels
    bool storeClip();
    MotionTrack *track;
    CurveEditor *graph;
    LayerPanel *layers;
    QPushButton *curves;
    QWidget *gait;
    QCheckBox *footLock, *rootMotion, *contacts;
    QCheckBox *dynamics, *physics, *bones, *loop, *allKeys, *volume, *strain;
    QMap<QString, QSpinBox *> amounts;
    QFormLayout *options(QVBoxLayout *, const QString &, const QString &);
    QSpinBox *amount(QFormLayout *, const QString &, const QString &, const QString &);
    QSpinBox *dual;
    QSpinBox *frame, *length, *target, *wind, *damping, *angle[3];
    QSlider *rotation[3];
    QPushButton *cancelPreview;
    QLabel *status, *keys, *clock;
    QPushButton *zoomOut, *zoomFit, *zoomIn;
    QComboBox *limb;
    QSpinBox *weight;
    QLabel *ikState;
    QPushButton *removeIK;
    void preview();
    void saveIK(bool match);
    void refreshTrack();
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
