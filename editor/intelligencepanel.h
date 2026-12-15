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
    QCheckBox *outfit, *pose, *overhead;
    QComboBox *band, *region;
    QSpinBox *passes, *amount;
    QPushButton *preview, *apply;
    QLabel *outcome;
    J previous;
    bool body = false;
    std::function<J(J)> commit;
    void refine(bool simulate);
    QLabel *pictures[3], *scores[3], *summary;
    Comparison data;
    void draw();
    void showEvent(QShowEvent *) override { schedule(); }
    void resizeEvent(QResizeEvent *) override { draw(); }

  public:
    explicit ComparisonPanel(View &, std::function<J(J)> = {});
    void schedule();
    J refresh();
    void configure(bool clothes, bool motion, bool head = false, bool base = false);
};
} // namespace deylam
