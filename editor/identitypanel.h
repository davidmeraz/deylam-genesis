#pragma once
#include "view.h"
#include <QWidget>
class QCheckBox;
class QTabWidget;
class QSlider;
class QSpinBox;
class QLabel;
class QPushButton;
namespace deylam {
class ReferencePlate;
class PortraitReferences : public QWidget {
    View &view;
    QString prefix;
    bool &enabled;
    int &alpha;
    ReferencePlate *plate;
    QMap<QString, QPushButton *> buttons;
    QMap<QString, qint64> icons;
    QCheckBox *overlay;
    QSlider *opacity;
    QSpinBox *hairScale = nullptr, *hairX = nullptr, *hairY = nullptr;
    QString selected = "front";

  public:
    PortraitReferences(View &, std::function<bool(J)>, bool hair = false);
    void sync();
};
class IdentityPanel : public QWidget {
    View &view;
    std::function<bool(J)> dispatch;
    QLabel *status;
    QPushButton *create, *study;
    QTabWidget *tabs;
    QCheckBox *hideHair, *useSculptedHead;
    QWidget *start, *tools;
    QMap<QString, QPushButton *> colors;
    QMap<QString, QSlider *> sliders;
    QMap<QString, QSpinBox *> fields;
    Scene before;

  public:
    IdentityPanel(View &, std::function<bool(J)>);
    void sync();
    void focusTraits(bool expression);
};
} // namespace deylam
