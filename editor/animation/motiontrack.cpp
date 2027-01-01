#include "animation/motiontrack.h"
#include "animation/blend.h"
#include "ui/theme.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QToolTip>
#include <QWheelEvent>

namespace deylam {
namespace {
constexpr int margin = 120, right = 22, ruler = 26;
// Rows of the parts of the body, with the joint that stands for each one.
struct Part {
    const char *name;
    int bone;
};
constexpr std::array bodyParts{Part{"Cuerpo", Spine},          Part{"Brazo izq.", ArmL},  Part{"Mano izq.", HandL},
                               Part{"Brazo der.", ArmR},       Part{"Mano der.", HandR},    Part{"Pierna izq.", ThighL},
                               Part{"Pierna der.", ThighR}, Part{"Cabello y tela", HairTip}};
int partOf(int bone) {
    if (bone == HairTip || bone == CoatTip)
        return 7;
    for (int j = bone; j >= 0; j = parentJoint[j])
        switch (j) {
        case HandL: return 2;
        case HandR: return 4;
        case ClavicleL: return 1;
        case ClavicleR: return 3;
        case ThighL: return 5;
        case ThighR: return 6;
        }
    return 0;
}
} // namespace
MotionTrack::MotionTrack() : QSlider(Qt::Horizontal) {
    setMinimumSize(310, 82);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setObjectName("timeline");
    setAccessibleName("Línea de tiempo de animación");
    setToolTip("Arrastra el cursor para revisar la pose. Arrastra un rombo para moverlo o usa Ctrl para "
               "copiarlo.\nCtrl y la rueda acercan. Mayús y la rueda, o el botón central, desplazan.");
}
double MotionTrack::scale() const { return std::max(1, width() - margin - right) / view(); }
int MotionTrack::xAt(int f) const { return margin + qRound((f - first) * scale()); }
int MotionTrack::frameAt(int x) const { return std::clamp(qRound(first + (x - margin) / scale()), 0, maximum()); }
int MotionTrack::filmHeight() const { return height() >= 150 ? std::clamp(height() / 4, 44, 76) : 0; }
int MotionTrack::rowHeight() const {
    const int room = height() - ruler - filmHeight();
    return std::clamp(room / (2 + int(parts.size())), std::min(22, room / 2), std::max(30, parts.empty() ? room / 2 : 30));
}
// The rows of the whole clip and of the joint stay. The parts scroll below them.
int MotionTrack::rowTop(int row) const { return ruler + filmHeight() + row * rowHeight() - (row > 1 ? scroll : 0); }
int MotionTrack::overflow() const {
    return std::max(0, ruler + filmHeight() + (2 + int(parts.size())) * rowHeight() - height());
}
void MotionTrack::window(double start, double frames) {
    span = frames >= maximum() ? 0 : std::max(4., frames);
    first = std::clamp(start, 0., std::max(0., maximum() - view()));
    update();
}
void MotionTrack::zoom(double factor, int x) {
    if (factor <= 0)
        return window(0, maximum());
    const double at = x < 0 ? value() : first + (x - margin) / scale(), share = (at - first) / view();
    const double frames = std::max(4., view() * factor);
    window(at - (x < 0 && (share < 0 || share > 1) ? .5 : share) * frames, frames);
}
void MotionTrack::sliderChange(SliderChange change) {
    if (change == SliderRangeChange)
        window(0, maximum());
    else if (change == SliderValueChange && span > 0 && !isSliderDown() && (value() < first || value() > first + span))
        window(value() < first ? value() - span * .9 : value() - span * .1, span);
    QSlider::sliderChange(change);
}
void MotionTrack::setFilm(const QList<QPixmap> &frames) {
    film = frames;
    update();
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
    parts.clear();
    std::array<QMap<int, int>, bodyParts.size()> frames;
    const auto gather = [&](const auto &tracks) {
        for (auto track = tracks.cbegin(); track != tracks.cend(); ++track)
            for (auto it = track->cbegin(); it != track->cend(); ++it)
                ++frames[partOf(track.key())][it.key()];
    };
    gather(m.keys);
    gather(m.ik);
    part = -1;
    for (int i = 0; i < int(frames.size()); ++i)
        if (!frames[i].empty()) {
            if (i == partOf(bone))
                part = parts.size();
            parts.append({bodyParts[i].name, bodyParts[i].bone, frames[i]});
        }
    scroll = std::min(scroll, overflow());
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
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    auto caption = font();
    caption.setPixelSize(13);
    p.setFont(caption);
    const int row = rowHeight(), strip = filmHeight(), count = 2 + int(parts.size()), end = width() - right;
    const double pixels = scale();
    const QColor ink(tone("#b9c1d6", "#484661")), faint(tone("#7f8698", "#74737f")), accent(tone("#5aa5f5", "#176ac6")),
        teal(tone("#58dace", "#248979")), grid(tone("#2b2d34", "#cdd0d5"));
    p.fillRect(rect(), QColor(tone("#111113", "#e7e8ea")));

    // Rows, from the last one so that the fixed ones cover those that scroll.
    const auto keyRow = [&](int index, const QString &name, const auto &keys, const QColor &color, const QColor &words, bool strong) {
        const int top = rowTop(index), middle = top + row / 2;
        if (top >= height())
            return;
        p.fillRect(0, top, width(), row, QColor(index % 2 ? tone("#191919", "#ebedee") : tone("#202022", "#dedfe2")));
        if (strong)
            p.fillRect(0, top, 3, row, words);
        p.setPen(words);
        p.drawText(9, top, margin - 18, row, Qt::AlignVCenter, p.fontMetrics().elidedText(name, Qt::ElideRight, margin - 18));
        if (keys.empty())
            return;
        p.save();
        p.setClipRect(margin - 7, top, end - margin + 14, row);
        // A line joins the keys that follow each other, so that a dense clip reads as a block.
        int gap = maximum() + 1, last = -1;
        for (auto it = keys.cbegin(); it != keys.cend(); last = it.key(), ++it)
            if (last >= 0)
                gap = std::min(gap, it.key() - last);
        const double size = std::clamp(gap * pixels * .36, 1.5, index < 2 ? 5.5 : 4.);
        QColor soft = color;
        soft.setAlpha(gap * pixels < 9 ? 90 : 55);
        const double thick = gap * pixels < 9 ? size * 2 + 3 : 2;
        p.setPen(Qt::NoPen);
        p.setBrush(soft);
        p.drawRoundedRect(QRectF(xAt(keys.firstKey()), middle - thick / 2, xAt(keys.lastKey()) - xAt(keys.firstKey()), thick), 2, 2);
        for (auto it = keys.cbegin(); it != keys.cend(); ++it) {
            const int x = xAt(it.key());
            if (x < margin - 8 || x > end + 8)
                continue;
            const bool now = it.key() == value();
            const double r = now ? std::max(size, 4.5) : size;
            p.setPen(r > 3 ? QPen(QColor("#10141f"), 1) : QPen(Qt::NoPen));
            p.setBrush(now ? accent : color);
            p.drawPolygon(QPolygonF{{x - r, double(middle)}, {double(x), middle - r}, {x + r, double(middle)}, {double(x), middle + r}});
        }
        p.restore();
    };
    for (int i = count - 1; i >= 2; --i)
        keyRow(i, parts[i - 2].name, parts[i - 2].frames, QColor(tone("#7787ad", "#7d89ab")), i - 2 == part ? ink : faint, i - 2 == part);
    keyRow(1, label, joint, teal, QColor(tone("#6ae8d7", "#185f59")), true);
    keyRow(0, "Todas las claves", poses, QColor(tone("#9fadde", "#596791")), ink, false);
    if (!weights.empty()) {
        const int top = rowTop(0);
        p.save();
        p.setClipRect(margin, top, end - margin, row);
        QColor edge(tone("#81baec", "#245774"));
        p.setPen(edge);
        QPolygonF points;
        for (int f = 0; f < weights.size(); ++f)
            points << QPointF(xAt(f), top + row - 1 - (row - 3) * weights[f]);
        p.drawPolyline(points);
        points << QPointF(xAt(maximum()), top + row) << QPointF(xAt(0), top + row);
        edge.setAlpha(42);
        p.setPen(Qt::NoPen);
        p.setBrush(edge);
        p.drawPolygon(points);
        p.restore();
    }

    // Pictures of the clip. Each one shows the pose at its center.
    if (strip) {
        const QRect area(margin, ruler + 3, end - margin, strip - 6);
        p.fillRect(0, ruler, width(), strip, QColor(tone("#191919", "#e2e3e6")));
        p.setPen(faint);
        p.drawText(11, ruler, margin - 24, strip, Qt::AlignVCenter, "Vista previa");
        p.save();
        p.setClipRect(area);
        if (film.empty()) {
            p.drawText(area, Qt::AlignCenter, "Preparando la vista previa…");
        } else {
            const int tiles = std::max(1, qRound(area.width() / (area.height() * .92)));
            const double wide = double(area.width()) / tiles;
            for (int i = 0; i < tiles; ++i) {
                const QRectF tile(area.left() + i * wide + 1, area.top(), wide - 2, area.height());
                const double at = first + (i + .5) * wide / pixels;
                const auto &frame = film[std::clamp(int(at * film.size() / (maximum() + 1)), 0, int(film.size()) - 1)];
                const double aspect = tile.width() / tile.height(), w = std::min<double>(frame.width(), frame.height() * aspect), h = w / aspect;
                p.drawPixmap(tile, frame, QRectF((frame.width() - w) / 2, (frame.height() - h) / 2, w, h));
            }
        }
        p.restore();
    }

    // Ruler
    p.fillRect(0, 0, width(), ruler, QColor(tone("#242427", "#d8dade")));
    if (!weights.empty()) {
        p.setPen(QColor(tone("#81baec", "#245774")));
        p.drawText(11, 0, margin - 20, ruler, Qt::AlignVCenter, QString("Mezcla %1 %").arg(qRound(100 * weights.value(value()))));
    }
    int step = 300;
    for (int choice : {1, 2, 5, 10, 15, 30, 60, 150})
        if (choice * pixels >= 42) {
            step = choice;
            break;
        }
    const int minor = pixels >= 5 ? 1 : std::max(1, step / 5);
    for (int f = std::max(0, int(first) / minor * minor); f <= maximum() && xAt(f) <= end; f += minor) {
        const int x = xAt(f);
        if (x < margin)
            continue;
        const bool major = f % step == 0;
        p.setPen(major ? faint : grid);
        p.drawLine(x, ruler - (major ? 7 : 4), x, ruler);
        if (!major)
            continue;
        // Whole seconds stand out over the rows.
        p.setPen(f && f % motionFps == 0 ? QColor(tone("#454954", "#a9adb6")) : grid);
        p.drawLine(x, ruler + strip, x, height());
        p.setPen(ink);
        if (qAbs(x - xAt(value())) > 32)
            p.drawText(x - 20, 0, 40, ruler - 7, Qt::AlignCenter, QString::number(f));
    }
    p.setPen(QColor(tone("#2f3239", "#b9bcc3")));
    p.drawLine(margin - 10, ruler, margin - 10, height());
    if (const int hidden = overflow()) {
        const int top = rowTop(2) + scroll, room = height() - top, full = room + hidden;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(tone("#4a4e5a", "#a4a8b2")));
        p.drawRoundedRect(QRectF(width() - 7, top + double(room) * scroll / full, 4, double(room) * room / full), 2, 2);
    }

    if (source >= 0 && source != destination) {
        const int x = xAt(destination), y = rowTop(whole ? 0 : 1) + row / 2;
        p.setPen(QPen(QColor("#10141f"), 1));
        p.setBrush(accent);
        p.drawPolygon(QPolygon{{x, y - 6}, {x + 6, y}, {x, y + 6}, {x - 6, y}});
    }
    const int x = xAt(value());
    if (x < margin - 1 || x > end + 1)
        return;
    p.setPen(QPen(accent, 1.5));
    p.drawLine(x, ruler - 5, x, height());
    p.setPen(Qt::NoPen);
    p.setBrush(accent);
    p.drawRoundedRect(x - 16, 1, 32, ruler - 9, 4, 4);
    p.drawPolygon(QPolygon{{x - 5, ruler - 9}, {x + 5, ruler - 9}, {x, ruler - 3}});
    p.setPen(QColor(tone("#10141f", "#fffdfa")));
    p.drawText(x - 16, 1, 32, ruler - 9, Qt::AlignCenter, QString::number(value()));
}
void MotionTrack::mousePressEvent(QMouseEvent *e) {
    if (e->button() == Qt::MiddleButton) {
        panFrom = e->pos().x();
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;
    if (e->pos().x() < margin - 8) {
        for (int i = int(parts.size()) - 1; i >= 0 && pick && e->pos().y() >= rowTop(1) + rowHeight(); --i)
            if (e->pos().y() >= rowTop(i + 2) && e->pos().y() < rowTop(i + 3))
                return pick(parts[i].bone);
        return;
    }
    pause();
    setSliderDown(true);
    press = e->pos();
    source = -1;
    int f = frameAt(press.x());
    const int row = rowHeight();
    whole = press.y() < rowTop(1);
    if (qAbs(press.y() - (rowTop(whole ? 0 : 1) + row / 2)) <= std::min(9, row / 2)) {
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
    if (panFrom >= 0) {
        window(first - (e->pos().x() - panFrom) / scale(), view());
        panFrom = e->pos().x();
        return;
    }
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
    if (e->button() == Qt::MiddleButton)
        panFrom = -1;
    if (e->button() != Qt::LeftButton || !isSliderDown())
        return;
    setSliderDown(false);
    QToolTip::hideText();
    int from = std::exchange(source, -1);
    if (from >= 0 && from != destination && rect().contains(e->pos()))
        transfer(from, destination, whole, e->modifiers().testFlag(Qt::ControlModifier));
    update();
}
void MotionTrack::wheelEvent(QWheelEvent *e) {
    const auto turn = e->angleDelta();
    const int amount = turn.y() ? turn.y() : turn.x();
    if (e->modifiers().testFlag(Qt::ControlModifier))
        zoom(std::pow(.8, amount / 120.), std::clamp(int(e->position().x()), margin, width() - right));
    else if (e->modifiers().testFlag(Qt::ShiftModifier) || !turn.y())
        window(first - view() * .12 * amount / 120, view());
    else if (overflow() && e->position().y() >= rowTop(1) + rowHeight()) {
        scroll = std::clamp(scroll - rowHeight() * amount / 120, 0, overflow());
        update();
    } else
        return QSlider::wheelEvent(e);
    e->accept();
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
