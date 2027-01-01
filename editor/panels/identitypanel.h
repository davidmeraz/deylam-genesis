#pragma once
#include "viewport/view.h"
#include <QWidget>
class QCheckBox;
class QSlider;
class QSpinBox;
class QLabel;
class QPushButton;
namespace deylam {
class ReferencePlate;
class Section;
class PortraitReferences : public QWidget {
  public:
    enum Kind { Face, Hair, Expression, Garment };

  private:
    View &view;
    Kind kind;
    bool &enabled;
    int &alpha;
    ReferencePlate *plate;
    QMap<QString, QPushButton *> buttons;
    QMap<QString, qint64> icons;
    QCheckBox *overlay;
    QSlider *opacity;
    QSpinBox *hairScale = nullptr, *hairX = nullptr, *hairY = nullptr;
    QString selected;
    QString name(const QString &key) const; // Of the reference in the scene

  public:
    PortraitReferences(View &, std::function<bool(J)>, Kind = Face, std::function<void()> table = {});
    void sync();
};
class IdentityPanel : public QWidget {
    View &view;
    std::function<bool(J)> dispatch;
    QLabel *status;
    QPushButton *create, *study;
    QWidget *expression, *shape; // Expresión and Rostro show one each
    Section *skull;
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
