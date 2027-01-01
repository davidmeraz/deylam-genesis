#pragma once
#include "animation/motion.h"
#include <QPixmap>
#include <QSlider>

namespace deylam {
// Pictures of the clip, a row with every key, one for the chosen joint and one per part of the body.
class MotionTrack final : public QSlider {
    struct Row {
        QString name;
        int bone; // The one that a click on the name selects
        QMap<int, int> frames;
    };
    QList<Row> parts;
    int part = -1; // The one of the chosen joint
    QMap<int, int> poses;
    QMap<int, V> joint;
    QString label;
    QList<float> weights;
    QList<QPixmap> film;
    int source = -1, destination = -1;
    bool whole = false;
    QPoint press;
    double first = 0, span = 0; // Frames in view. Zero shows the whole clip
    int scroll = 0;
    int panFrom = -1;
    double view() const { return span > 0 ? span : std::max(1, maximum()); }
    double scale() const; // Pixels per frame
    int xAt(int) const;
    int frameAt(int) const;
    int filmHeight() const;
    int rowHeight() const;
    int rowTop(int row) const;
    int overflow() const;
    void window(double start, double frames);
    void sliderChange(SliderChange) override;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;

  public:
    MotionTrack();
    void setKeys(const Motion &, int bone, bool ik = false);
    void setFilm(const QList<QPixmap> &);
    // Multiplies the frames in view around the cursor. Zero shows the whole clip.
    void zoom(double factor, int x = -1);
    int adjacent(bool all, bool forward) const;
    std::function<void(int, int, bool, bool)> transfer;
    std::function<void()> pause;
    std::function<void(int)> pick;
};
} // namespace deylam
