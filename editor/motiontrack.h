#pragma once
#include "motion.h"
#include <QSlider>

namespace deylam {
class MotionTrack final : public QSlider {
    QMap<int, int> poses;
    QMap<int, V> joint;
    QString label;
    QList<float> weights;
    int source = -1, destination = -1;
    bool whole = false;
    QPoint press;
    int xAt(int) const;
    int frameAt(int) const;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;

  public:
    MotionTrack();
    void setKeys(const Motion &, int bone, bool ik = false);
    int adjacent(bool all, bool forward) const;
    std::function<void(int, int, bool, bool)> transfer;
    std::function<void()> pause;
};
} // namespace deylam
