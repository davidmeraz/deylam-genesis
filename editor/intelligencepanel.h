#pragma once
#include "view.h"
#include <QWidget>
#include <QTimer>
#include "intelligence.h"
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
class ComparisonPanel : public QWidget {
    View &view;
    QTimer delay;
    QCheckBox *outfit, *head, *pose;
    QLabel *pictures[3], *scores[3], *summary;
    Comparison data;
    void draw();
    void showEvent(QShowEvent *) override { schedule(); }
    void resizeEvent(QResizeEvent *) override { draw(); }

  public:
    explicit ComparisonPanel(View &);
    void schedule();
    J refresh();
    void configure(bool clothes, bool motion);
};
} // namespace deylam
