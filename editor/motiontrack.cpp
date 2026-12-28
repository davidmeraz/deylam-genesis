#include "motiontrack.h"
#include "blend.h"
#include "theme.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QToolTip>

namespace deylam {
namespace {
constexpr int margin = 120, right = 22, ruler = 24;
}
MotionTrack::MotionTrack() : QSlider(Qt::Horizontal) {
    setMinimumSize(310, 82);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setObjectName("timeline");
    setAccessibleName("Línea de tiempo de animación");
    setToolTip("Arrastra el cursor para revisar la pose. Arrastra un rombo para moverlo o usa Ctrl para "
               "copiarlo.");
}
int MotionTrack::xAt(int f) const {
    return margin + QStyle::sliderPositionFromValue(0, maximum(), f, width() - margin - right);
}
int MotionTrack::frameAt(int x) const {
    return QStyle::sliderValueFromPosition(0, maximum(), x - margin, width() - margin - right);
}
void MotionTrack::setKeys(const Motion &m, int bone, bool ik) {
    weights.clear();
    if (m.layer.source)
        for (int f = 0; f < duration(m); ++f)
            weights << layerWeight(m.layer, f);
    poses.clear();
    for (const auto &track : m.keys)
        for (auto it = track.begin(); it != track.end(); ++it)
            ++poses[it.key()];
    for (const auto &track : m.ik)
        for (auto it = track.cbegin(); it != track.cend(); ++it)
            ++poses[it.key()];
    joint.clear();
    if (ik) {
        const auto values = m.ik.value(bone);
        for (auto it = values.cbegin(); it != values.cend(); ++it)
            joint.insert(it.key(), it->target);
    } else
        joint = m.keys.value(bone);
    label = (ik ? "IK · " : "") + boneNames.at(bone);
    source = -1;
    update();
}
int MotionTrack::adjacent(bool all, bool forward) const {
    auto find = [&](const auto &keys) {
        if (keys.empty())
            return -1;
        if (forward) {
            auto it = keys.upperBound(value());
            return it == keys.end() ? keys.firstKey() : it.key();
        }
        auto it = keys.lowerBound(value());
        return it == keys.begin() ? keys.lastKey() : std::prev(it).key();
    };
    return all ? find(poses) : find(joint);
}
void MotionTrack::paintEvent(QPaintEvent *) {
    QPainter p(this);
    const int row = (height() - ruler) / 2;
    p.fillRect(rect(), QColor(tone("#101113", "#e7e8ea")));
    p.fillRect(0, ruler, width(), row, QColor(tone("#1b1c20", "#dedfe2")));
    p.fillRect(0, ruler + row, width(), row, QColor(tone("#151619", "#ebedee")));
    p.setPen(QColor(tone("#b9c1d6", "#484661")));
    p.drawText(9, ruler, margin - 20, row, Qt::AlignVCenter, "Todas las claves");
    p.setPen(QColor(tone("#6ae8d7", "#185f59")));
    p.drawText(9, ruler + row, margin - 20, row, Qt::AlignVCenter,
               fontMetrics().elidedText(label, Qt::ElideRight, margin - 20));
    const int space = std::max(1, width() - margin - right);
    const int step = std::max(1, qCeil(maximum() * 42.0 / space / 5)) * 5;
    for (int f = 0; f <= maximum(); f += step) {
        int x = xAt(f);
        p.setPen(QColor(tone("#3b3e45", "#b8bdc4")));
        p.drawLine(x, ruler - 4, x, height());
        p.setPen(QColor(tone("#b9c1d6", "#484661")));
        if (qAbs(x - xAt(value())) > 32)
            p.drawText(x - 18, 0, 36, ruler - 4, Qt::AlignCenter, QString::number(f));
    }
    p.setRenderHint(QPainter::Antialiasing);
    if (!weights.empty()) {
        QColor edge(tone("#81baec", "#245774"));
        p.setPen(edge);
        p.drawText(9, 0, margin - 20, ruler, Qt::AlignVCenter,
                   QString("Mezcla %1 %").arg(qRound(100 * weights.value(value()))));
        QPolygonF points;
        for (int f = 0; f < weights.size(); ++f)
            points << QPointF(xAt(f), ruler + row - 1 - (row - 3) * weights[f]);
        p.drawPolyline(points);
        points << QPointF(xAt(maximum()), ruler + row) << QPointF(margin, ruler + row);
        edge.setAlpha(42);
        p.setPen(Qt::NoPen);
        p.setBrush(edge);
        p.drawPolygon(points);
    }
    auto diamond = [&](int f, bool all, QColor color) {
        int x = xAt(f), y = ruler + row / 2 + (all ? 0 : row);
        p.setPen(QPen(QColor("#10141f"), 1));
        p.setBrush(color);
        p.drawPolygon(QPolygon{{x, y - 6}, {x + 6, y}, {x, y + 6}, {x - 6, y}});
    };
    const QColor gold(tone("#ffc474", "#b77720"));
    for (auto it = poses.cbegin(); it != poses.cend(); ++it) {
        diamond(it.key(), true, it.key() == value() ? gold : QColor(tone("#9fadde", "#596791")));
        if (joint.contains(it.key()))
            diamond(it.key(), false, it.key() == value() ? gold : QColor(tone("#58dace", "#248979")));
    }
    if (source >= 0 && source != destination)
        diamond(destination, whole, gold);
    int x = xAt(value());
    p.setPen(QPen(gold, 1.5));
    p.drawLine(x, ruler - 4, x, height());
    p.setBrush(gold);
    p.drawRoundedRect(x - 15, 2, 30, ruler - 6, 4, 4);
    p.setPen(QColor(tone("#10141f", "#fffdfa")));
    p.drawText(x - 15, 2, 30, ruler - 6, Qt::AlignCenter, QString::number(value()));
}
void MotionTrack::mousePressEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton || e->pos().x() < margin - 8)
        return;
    pause();
    setSliderDown(true);
    press = e->pos();
    source = -1;
    int f = frameAt(press.x());
    int row = (height() - ruler) / 2;
    whole = press.y() < ruler + row;
    if (qAbs(press.y() - (ruler + row / 2 + (whole ? 0 : row))) <= 9) {
        // Snap only on marker hits, leaving the ruler free for exact scrubbing.
        int distance = 8;
        for (auto it = poses.cbegin(); it != poses.cend(); ++it) {
            int delta = qAbs(xAt(it.key()) - press.x());
            if ((whole || joint.contains(it.key())) && delta < distance) {
                distance = delta;
                f = source = destination = it.key();
            }
        }
    }
    setValue(f);
}
void MotionTrack::mouseMoveEvent(QMouseEvent *e) {
    if (!isSliderDown())
        return;
    int f = frameAt(e->pos().x());
    if (source < 0)
        setValue(f);
    else if (qAbs(e->pos().x() - press.x()) >= 4 || destination != source) {
        destination = f;
        QToolTip::showText(e->globalPosition().toPoint(), QString("%1 → %2").arg(source).arg(f), this);
        update();
    }
}
void MotionTrack::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton || !isSliderDown())
        return;
    setSliderDown(false);
    QToolTip::hideText();
    int from = std::exchange(source, -1);
    if (from >= 0 && from != destination && rect().contains(e->pos()))
        transfer(from, destination, whole, e->modifiers().testFlag(Qt::ControlModifier));
    update();
}
void MotionTrack::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_Escape && isSliderDown()) {
        source = -1;
        setSliderDown(false);
        QToolTip::hideText();
        update();
    } else
        QSlider::keyPressEvent(e);
}
} // namespace deylam
