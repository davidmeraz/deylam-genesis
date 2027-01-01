#pragma once
#include "animation/motiongraph.h"
#include <QColor>
#include <QLineEdit>
#include <QPainterPath>
#include <QPixmap>
#include <QWidget>

namespace deylam {
QColor motionColor(const QString &id);
QColor mixColor(QColor a, QColor b, float t);

// The animations of one track around its character. It shows the same clips as the timeline:
// the animation that plays is lit, and a light crosses a link while two of them blend.
class MotionMap final : public QWidget {
    const Sequence &seq;
    MotionGraph graph;
    QSet<QString> folded;
    QLineEdit *search;
    float moment = 0, zoom = 1;
    QPointF pan, grabbed;
    bool own = false, dragged = false; // The user moved the view, so it stays put.
    int hover = -1, hoverLink = -1;
    QPixmap still;
    bool stillLive = false; // The tree was drawn for playback.
    const StageTrack *track() const;
    QPointF map(QPointF p) const { return QPointF(width() / 2., height() / 2.) + pan + p * zoom; }
    QPainterPath branch(int node) const;
    QPainterPath arc(const MotionLink &) const;
    bool shown(int link) const;
    int nodeAt(QPointF) const;
    int linkAt(QPointF) const;
    QColor tone(const MotionNode &) const;
    void fitView();
    void paintStill();
    void paintFigure(QPainter &) const;
    void paintLive(QPainter &) const;
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
    bool event(QEvent *) override;

  public:
    int selected = -1;
    bool live = false; // Playing: the tree itself does not change.
    std::function<void(int clip, int frame)> go;
    std::function<void(const QString &id)> add;
    explicit MotionMap(const Sequence &);
    void sync(int track); // After any change to the clips.
    void moveTo(float at);
    QPointF spot(const QString &id) const; // Where an animation is drawn.
    struct Tag {
        int link;
        QRectF box;
        QString text;
    };
    float figureRadius() const { return 58 * std::clamp(zoom, .35f, 1.2f); }
    QList<Tag> tags() const; // How long each transition takes, placed where nothing is covered.
};
} // namespace deylam
