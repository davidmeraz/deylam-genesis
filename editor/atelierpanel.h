#pragma once
#include "view.h"
#include <QWidget>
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
    QComboBox *profile, *style;
    QPushButton *create;
    QLabel *status;
    QWidget *tools;
    Scene before;
    struct Row {
        QSlider *slider;
        QSpinBox *field;
    };
    QMap<QString, Row> rows;
    QMap<QString, QCheckBox *> items;
    QMap<QString, QPushButton *> colors;

  public:
    AtelierPanel(View &, std::function<bool(J)>);
    void sync();
};
} // namespace deylam
