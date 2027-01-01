#pragma once
#include "viewport/view.h"
#include <QWidget>
class QTimer;
class QTabWidget;
class QComboBox;
class QSlider;
class QSpinBox;
class QCheckBox;
class QLabel;
class QPushButton;
namespace deylam {
class AtelierPanel : public QWidget {
    View &view;
    std::function<bool(J)> dispatch;
    QComboBox *profile, *style, *tail, *capeEnd;
    QPushButton *create;
    QLabel *status;
    QWidget *tools;
    QTabWidget *tabs;
    Scene before;
    QComboBox *trial;
    QPushButton *play;
    QSlider *seek, *wind;
    QCheckBox *simulate, *hoodDown;
    QWidget *fan, *materials;
    QLabel *clothNote, *trainNote, *capeNote;
    QLabel *progress, *pattern;
    QTimer *timer;
    QElapsedTimer clock;
    void showTime();
    struct Row {
        QSlider *slider;
        QSpinBox *field;
    };
    QMap<QString, Row> rows;
    QMap<QPushButton *, J> fabrics;
    QMap<QString, QCheckBox *> items;
    QMap<QString, QPushButton *> colors;

  public:
    AtelierPanel(View &, std::function<bool(J)>);
    void sync();
    void stopPreview();
    J preview(const J &);
};
} // namespace deylam
