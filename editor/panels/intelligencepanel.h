#pragma once
#include "viewport/view.h"
#include <QWidget>
#include "references/intelligence.h"
class QToolButton;
class QSpinBox;
class QComboBox;
class QCheckBox;
class QLabel;
class QPushButton;
namespace deylam {
class IntelligencePanel : public QWidget {
    View &view;
    std::function<bool(J)> dispatch;
    QMap<QString, QToolButton *> buttons;
    QMap<QString, qint64> images;
    QComboBox *profile;
    QSpinBox *height, *strength;
    QCheckBox *pose;
    QPushButton *analyze, *fit, *compare;
    QLabel *status;
    bool bound = false;

  public:
    IntelligencePanel(View &, std::function<bool(J)>);
    void sync();
    void report(const J &);
};
} // namespace deylam
