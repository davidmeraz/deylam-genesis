#pragma once
#include "animation/motion.h"
#include <QWidget>
class QLabel;
class QComboBox;
class QSpinBox;
class QCheckBox;
namespace deylam {
class LayerPanel final : public QWidget {
    QLabel *label;
    QWidget *fields;
    QComboBox *mode, *scope;
    QSpinBox *weight, *first, *last, *offset;
    QCheckBox *syncTime;
    std::function<bool(J)> dispatch;

  public:
    LayerPanel(std::function<bool(J)>, std::function<void()> pause);
    void sync(const Motion &);
};
} // namespace deylam
