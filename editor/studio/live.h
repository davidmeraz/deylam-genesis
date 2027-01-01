#pragma once
#include "viewport/view.h"
#include <QMainWindow>
#include <QTimer>
class QLabel;
class QSlider;
class QPushButton;
namespace deylam {
QString stepName(QString command);
class LiveWindow : public QMainWindow {
    struct Step {
        Scene scene;
        QString command;
        int number;
    };
    QList<Step> history;
    View *view;
    QTimer advance;
    QLabel *badge, *label;
    QPushButton *pause, *portrait, *quad;
    QSlider *track;
    bool demo, following = true;
    int shown = 0, total = 0;
    void display(int index);
    void updateControls();
    void frame(bool head);
    void follow(bool);

  public:
    LiveWindow(QVulkanInstance &, bool replay);
    void append(const Scene &, QString command);
};
int liveSession(QVulkanInstance &, QString root, QString replay);
} // namespace deylam
