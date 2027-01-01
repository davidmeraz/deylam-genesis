#pragma once
#include "animation/motion.h"
#include <QWidget>
class QComboBox;
class QDoubleSpinBox;
class QLabel;

namespace deylam {
// Edits a temporary copy during a drag. A release produces one undoable edit.
class CurveEditor : public QWidget {
    const Motion &clip;
    std::function<bool(J)> commit;
    std::function<void()> pause;
    QComboBox *channel, *mode;
    QDoubleSpinBox *in, *out;
    QLabel *bone;
    QWidget *bar;
    int joint = -1, axis = 0;
    float first = 0, span = 0, center = 0, radius = 10;
    enum Drag { None, Value, Time, Incoming, Outgoing, Scrub } drag = None;
    Motion draft;
    int startFrame = 0, targetFrame = 0;
    bool moved = false;
    QPointF press;
    QRectF graph() const;
    QPointF point(float frame, float value) const;
    float timeAt(double x) const;
    float angleAt(double y) const;
    QPointF handle(const Motion &, int sign) const;
    int hit(QPointF) const;
    void fit();
    void seek(int);
    void applyTangent(const Tangent &);
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;

  public:
    CurveEditor(const Motion &, std::function<bool(J)>, std::function<void()>);
    void sync(int selected, bool refresh = false);
};
} // namespace deylam
