#include "studio/motionmap.h"
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

namespace deylam {
QColor mixColor(QColor a, QColor b, float t) {
    return QColor::fromRgbF(std::lerp(a.redF(), b.redF(), t), std::lerp(a.greenF(), b.greenF(), t), std::lerp(a.blueF(), b.blueF(), t));
}
static QColor familyColor(const QString &family) {
    static const QHash<QString, QColor> colors{{"Still", "#5b93e6"},  {"Movement", "#4fc08d"}, {"Air", "#e0c04c"},
                                               {"Climb", "#e0705f"},  {"Swim", "#45b8cf"},     {"Combat", "#d9608c"},
                                               {"Gesture", "#a884e0"}, {"Face", "#c79a78"},     {"Other", "#8d96a5"}};
    return colors.value(family, "#8d96a5");
}
QColor motionColor(const QString &id) {
    return id == "Static" ? QColor("#7d8694") : id == "Run" ? QColor("#f0a63c") : familyColor(motionFamily(id));
}
static const QColor ground("#111214");

MotionMap::MotionMap(const Sequence &s) : seq(s), search(new QLineEdit(this)) {
    setObjectName("stageGraph");
    setMouseTracking(true);
    search->setObjectName("stageSearch");
    search->setPlaceholderText("Search");
    search->setClearButtonEnabled(true);
    connect(search, &QLineEdit::textChanged, this, [this] {
        still = {};
        update();
    });
}
const StageTrack *MotionMap::track() const {
    return selected >= 0 && selected < seq.tracks.size() ? &seq.tracks.at(selected) : nullptr;
}
QColor MotionMap::tone(const MotionNode &n) const { return n.id.isEmpty() ? familyColor(n.family) : motionColor(n.id); }
void MotionMap::sync(int index) {
    if (index != selected) {
        folded.clear();
        own = false;
    }
    selected = index;
    const auto *t = track();
    graph = t ? motionGraph(t->motions(), t->clips, folded) : MotionGraph{};
    hover = hoverLink = -1;
    search->setVisible(graph.where.size() > 8);
    still = {};
    fitView();
    update();
}
void MotionMap::moveTo(float at) {
    moment = at;
    if (isVisible())
        update();
}
QPointF MotionMap::spot(const QString &id) const { return map(graph.nodes.at(graph.where.value(id)).place); }
void MotionMap::fitView() {
    if (own)
        return;
    float wide = 120, high = 90;
    for (const auto &n : std::as_const(graph.nodes)) {
        const float text = n.id.isEmpty() ? 30 : 26 + fontMetrics().horizontalAdvance(n.label);
        wide = std::max(wide, float(std::abs(n.place.x())) + text);
        high = std::max(high, float(std::abs(n.place.y())) + 34);
    }
    zoom = std::clamp(std::min((width() / 2.f - 16) / wide, (height() / 2.f - 8) / high), .04f, 1.35f);
    pan = {};
}
QPainterPath MotionMap::branch(int i) const {
    const auto &n = graph.nodes.at(i);
    const QPointF to = map(n.place), from = map(n.parent < 0 ? QPointF(0, 0) : graph.nodes.at(n.parent).place);
    const double half = (to.x() - from.x()) / 2;
    QPainterPath path(from);
    path.cubicTo(from + QPointF(half, 0), to - QPointF(half, 0), to);
    return path;
}
QPainterPath MotionMap::arc(const MotionLink &l) const {
    const QPointF a = graph.nodes.at(graph.where.value(l.from)).place, b = graph.nodes.at(graph.where.value(l.to)).place;
    QPainterPath path(map(a));
    if (a == b) { // The same animation again.
        path.cubicTo(map(a + QPointF(-34, -48)), map(a + QPointF(34, -48)), map(a));
    } else if (a.x() * b.x() > 0) {
        // Bow towards the character. The way back bows further, so the two stay apart.
        // With both ways in use there is also room for a duration between them.
        const bool both = std::ranges::any_of(graph.links, [&](const MotionLink &o) { return o.from == l.to && o.to == l.from; });
        const double apart = std::min(std::hypot(a.x() - b.x(), a.y() - b.y()), 120.);
        const double out = b.y() > a.y() ? .45 * apart : both ? std::max(1.9 * apart, 135. / zoom) : .95 * apart;
        const double bow = out * (a.x() > 0 ? -1 : 1);
        path.cubicTo(map(a + QPointF(bow, 0)), map(b + QPointF(bow, 0)), map(b));
    } else {
        // Over the character towards its left side, which is on the right, and below on the way back.
        const double y = b.x() > a.x() ? std::min({a.y(), b.y(), -40.}) - 60 - 14 / zoom : std::max({a.y(), b.y(), 40.}) + 60 + 14 / zoom;
        path.cubicTo(map({a.x() * .7, y}), map({b.x() * .7, y}), map(b));
    }
    return path;
}
bool MotionMap::shown(int i) const {
    if (graph.links.size() <= 14 || i == hoverLink)
        return true;
    const auto &l = graph.links.at(i);
    return hover >= 0 && (graph.where.value(l.from) == hover || graph.where.value(l.to) == hover);
}
QList<MotionMap::Tag> MotionMap::tags() const {
    QList<Tag> result;
    const auto *t = track();
    if (!t || zoom < .45)
        return result;
    const double body = figureRadius() + 2;
    QList<QRectF> taken{QRectF(map({0, 0}) - QPointF(body, body), QSizeF(body, body) * 2)};
    for (const auto &n : graph.nodes) {
        const auto at = map(n.place);
        taken << QRectF(at - QPointF(13, 13), QSizeF(26, 26));
        const double wide = fontMetrics().horizontalAdvance(n.label) + 4;
        if (n.id.isEmpty())
            taken << QRectF(at.x() - wide / 2, at.y() - 30, wide, 20);
        else
            taken << QRectF(n.place.x() > 0 ? at.x() + 13 : at.x() - 13 - wide, at.y() - 10, wide, 20);
    }
    QList<QPointF> lines; // Points of every visible transition.
    for (int i = 0; i < graph.links.size(); ++i)
        if (shown(i))
            for (int k = 0; k <= 60; ++k)
                lines << arc(graph.links.at(i)).pointAtPercent(k / 60.);
    for (int i = 0; i < graph.links.size(); ++i) {
        if (!shown(i))
            continue;
        const auto &l = graph.links.at(i);
        int low = Sequence::limit, high = 0;
        for (int c : l.clips) {
            low = std::min(low, t->clips.at(c).blend);
            high = std::max(high, t->clips.at(c).blend);
        }
        const auto text = low == high ? QString("%1 f").arg(low) : QString("%1–%2 f").arg(low).arg(high);
        const QSizeF size(fontMetrics().horizontalAdvance(text) + 12, 20);
        const auto path = arc(l);
        QRectF best;
        int fewest = INT_MAX;
        for (double along : {.5, .38, .62, .26, .74})
            for (double away : {1., -1., 1.5, -1.5}) {
                const QPointF at = path.pointAtPercent(along);
                const QPointF way = path.pointAtPercent(along + .02) - path.pointAtPercent(along - .02);
                const double length = std::max(std::hypot(way.x(), way.y()), .001);
                const QPointF side(-way.y() / length, way.x() / length);
                // Far enough for the whole label to clear the line.
                const double gap = (std::abs(side.x()) * size.width() + std::abs(side.y()) * size.height()) / 2 + 7;
                QRectF box({}, size);
                box.moveCenter(at + side * gap * away);
                int hits = rect().toRectF().contains(box) ? 0 : 50;
                for (const auto &r : std::as_const(taken))
                    hits += r.intersects(box) ? 20 : 0;
                for (const auto &p : std::as_const(lines))
                    hits += box.contains(p);
                if (hits < fewest) {
                    fewest = hits;
                    best = box;
                }
            }
        taken << best;
        result << Tag{i, best, text};
    }
    return result;
}
int MotionMap::nodeAt(QPointF at) const {
    int best = -1;
    double distance = 14;
    for (int i = 0; i < graph.nodes.size(); ++i) {
        const auto &n = graph.nodes.at(i);
        const auto p = map(n.place);
        if (const double d = QLineF(p, at).length(); d < distance)
            best = i, distance = d;
        if (best < 0 && !n.id.isEmpty() && zoom > .45) {
            const double wide = 16 + fontMetrics().horizontalAdvance(n.label);
            if (QRectF(n.place.x() > 0 ? p.x() : p.x() - wide, p.y() - 10, wide, 20).contains(at))
                return i;
        }
    }
    return best;
}
int MotionMap::linkAt(QPointF at) const {
    for (int i = 0; i < graph.links.size(); ++i) {
        if (!shown(i))
            continue;
        const auto path = arc(graph.links.at(i));
        for (int k = 0; k <= 40; ++k)
            if (QLineF(path.pointAtPercent(k / 40.), at).length() < 7)
                return i;
    }
    return -1;
}
void MotionMap::paintStill() {
    still = QPixmap(size() * devicePixelRatioF());
    still.setDevicePixelRatio(devicePixelRatioF());
    still.fill(ground);
    stillLive = live;
    QPainter p(&still);
    p.setFont(font());
    p.setRenderHint(QPainter::Antialiasing);
    const auto *t = track();
    if (!t)
        return;
    const auto wanted = search->isVisible() ? search->text().trimmed() : QString();
    const auto matches = [&](const MotionNode &n) { return wanted.isEmpty() || n.id.contains(wanted, Qt::CaseInsensitive); };
    for (int i = 0; i < graph.nodes.size(); ++i) {
        const auto &n = graph.nodes.at(i);
        const float wide = std::min(1.4f + 1.5f * std::sqrt(float(n.leaves)), 11.f) * std::clamp(zoom, .35f, 1.2f);
        p.setPen(QPen(mixColor(ground, tone(n), !wanted.isEmpty() ? .22f : live ? .5f : .28f), wide, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(branch(i));
    }
    for (int i = 0; i < graph.links.size(); ++i) {
        if (!shown(i))
            continue;
        const auto path = arc(graph.links.at(i));
        const bool strong = i == hoverLink;
        // At rest the transitions stand out over the branches. Playback leaves that to the light.
        const QColor ink = strong ? QColor("#ffffff") : live ? QColor("#a3abb8") : QColor("#dfe3ea");
        p.setPen(QPen(ink, live ? (strong ? 2 : 1.3) : (strong ? 3 : 2.4), live ? Qt::DashLine : Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
        // The arrow sits in the middle, where it does not hide the points.
        const QPointF middle = path.pointAtPercent(.5), way = path.pointAtPercent(.53) - path.pointAtPercent(.47);
        const double length = std::max(std::hypot(way.x(), way.y()), .001);
        const QPointF f = way / length * (live ? 6 : 8), s(-f.y() * .7, f.x() * .7);
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawPolygon(QPolygonF{middle + f, middle - f * .6 + s, middle - f * .6 - s});
    }
    for (const auto &[link, box, text] : tags()) {
        p.setPen(link == hoverLink ? QColor("#ffffff") : live ? QColor("#858d99") : QColor("#dfe3ea"));
        p.drawText(box, Qt::AlignCenter, text);
    }
    for (int i = 0; i < graph.nodes.size(); ++i) {
        const auto &n = graph.nodes.at(i);
        const auto at = map(n.place);
        const auto color = tone(n);
        const bool used = std::ranges::any_of(t->clips, [&](const StageClip &c) { return graph.where.value(c.id, -1) == i; });
        if (n.id.isEmpty()) {
            p.setPen(QPen(color, 2));
            p.setBrush(n.folded ? color : ground);
            p.drawEllipse(at, 6, 6);
            if (zoom > .3 || n.depth == 0) {
                p.setPen(mixColor(color, Qt::white, .45f));
                const auto text = n.folded ? QString("%1  +%2").arg(n.label).arg(n.leaves) : n.label;
                p.drawText(QRectF(at.x() - 90, at.y() - 30, 180, 20), Qt::AlignCenter, text);
            }
            continue;
        }
        const bool found = matches(n), strong = found && (used || i == hover || !wanted.isEmpty());
        p.setPen(Qt::NoPen);
        p.setBrush(strong ? mixColor(color, Qt::white, .25f) : mixColor(ground, color, found ? .6f : .25f));
        p.drawEllipse(at, strong ? 5 : 3.5, strong ? 5 : 3.5);
        if (found && (zoom > .45 || strong)) {
            p.setPen(strong ? QColor("#f1f3f6") : QColor("#858d99"));
            const bool right = n.place.x() > 0;
            p.drawText(QRectF(right ? at.x() + 13 : at.x() - 313, at.y() - 10, 300, 20),
                       Qt::AlignVCenter | (right ? Qt::AlignLeft : Qt::AlignRight), n.label);
        }
    }
}
// The character itself: its skeleton in the pose of this moment.
void MotionMap::paintFigure(QPainter &p) const {
    const QPointF center = map({0, 0});
    const float radius = figureRadius();
    p.setPen(QPen(QColor("#3a3e46"), 1.5));
    p.setBrush(QColor("#1a1c20"));
    p.drawEllipse(center, radius, radius);
    const auto *t = track();
    const auto joints = t->jointsAt(std::max(moment, float(t->clips.first().start)));
    if (joints.size() < FirstFinger) {
        p.setPen(QColor("#f1f3f6"));
        p.drawText(QRectF(center.x() - radius, center.y() - 10, radius * 2, 20), Qt::AlignCenter,
                   fontMetrics().elidedText(t->name, Qt::ElideRight, int(radius * 2 - 14)));
        return;
    }
    // Seen from a three-quarter view, around the hips.
    const float scale = radius * .95f / std::max((joints[Head] - joints[Hips]).length() * 1.55f, .01f);
    const auto point = [&](int j) {
        const V v = joints[j] - joints[Hips];
        return center + QPointF(v.x() * .5f + v.z() * .87f, -v.y()) * scale;
    };
    for (int j = 1; j < FirstFinger; ++j) {
        if (j == HairTip || j == CoatTip)
            continue;
        const bool far = j == ClavicleR || (j >= ArmR && j <= HandR) || (j >= ThighR && j <= FootR);
        p.setPen(QPen(far ? QColor("#7f8794") : QColor("#eef1f5"), j <= Head ? 3.5 : 2.5, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(point(parentJoint[j]), point(j));
    }
    for (auto [foot, toe] : {std::pair{FootL, ForefootL}, {FootR, ForefootR}}) {
        p.setPen(QPen(foot == FootR ? QColor("#7f8794") : QColor("#eef1f5"), 2.5, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(point(foot), point(toe));
    }
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#eef1f5"));
    p.drawEllipse(point(Head) - QPointF(0, radius * .07), radius * .11, radius * .13);
}
void MotionMap::paintLive(QPainter &p) const {
    const auto *t = track();
    if (moment < t->clips.first().start)
        return;
    const int now = t->clipAt(moment);
    const float weight = t->weightAt(moment);
    const auto light = [&](const QString &id, float amount) {
        const int leaf = graph.where.value(id);
        const auto color = motionColor(id);
        p.setBrush(Qt::NoBrush);
        for (int i = leaf; i >= 0; i = graph.nodes.at(i).parent)
            for (auto [wide, opacity] : {std::pair{12.f, .1f}, {6.f, .25f}, {2.5f, 1.f}}) {
                p.setOpacity(opacity * amount * (live ? 1.f : .4f));
                p.setPen(QPen(color, wide, Qt::SolidLine, Qt::RoundCap));
                p.drawPath(branch(i));
            }
        const auto at = map(graph.nodes.at(leaf).place);
        p.setOpacity(amount);
        p.setPen(QPen(QColor(255, 255, 255, 150), 1.5));
        p.drawEllipse(at, 11, 11);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawEllipse(at, 6, 6);
        p.setOpacity(1);
    };
    if (weight < 1) {
        const auto &from = t->clips.at(now - 1).id, &to = t->clips.at(now).id;
        light(from, 1 - weight);
        light(to, weight);
        const auto path = arc({from, to, {}});
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(255, 255, 255, 200), 2));
        p.drawPath(path);
        p.setPen(Qt::NoPen);
        p.setBrush(Qt::white);
        p.drawEllipse(path.pointAtPercent(weight), 5, 5);
    } else
        light(t->clips.at(now).id, 1);
}
void MotionMap::paintEvent(QPaintEvent *) {
    if (still.size() != size() * devicePixelRatioF() || stillLive != live)
        paintStill();
    QPainter p(this);
    p.drawPixmap(0, 0, still);
    p.setRenderHint(QPainter::Antialiasing);
    if (!track()) {
        p.setPen(QColor("#858d99"));
        p.drawText(rect(), Qt::AlignCenter, "Add a character to see its animations");
        return;
    }
    paintLive(p);
    paintFigure(p);
}
void MotionMap::resizeEvent(QResizeEvent *) {
    search->setGeometry(width() - 212, 10, 200, 32);
    still = {};
    fitView();
}
void MotionMap::wheelEvent(QWheelEvent *e) {
    const float before = zoom;
    zoom = std::clamp(zoom * std::pow(1.0015f, float(e->angleDelta().y())), .04f, 3.f);
    // Keep what is under the cursor in place.
    const QPointF from = e->position() - QPointF(width() / 2., height() / 2.);
    pan = from - (from - pan) * (zoom / before);
    own = true;
    still = {};
    update();
    e->accept();
}
void MotionMap::mousePressEvent(QMouseEvent *e) {
    grabbed = e->position();
    dragged = false;
}
void MotionMap::mouseMoveEvent(QMouseEvent *e) {
    if (e->buttons() & (Qt::LeftButton | Qt::MiddleButton)) {
        if (!dragged && (e->position() - grabbed).manhattanLength() < 5)
            return;
        dragged = own = true;
        pan += e->position() - grabbed;
        grabbed = e->position();
        still = {};
        update();
        return;
    }
    const int node = nodeAt(e->position()), link = node < 0 ? linkAt(e->position()) : -1;
    setCursor(node >= 0 || link >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    if (node == hover && link == hoverLink)
        return;
    hover = node;
    hoverLink = link;
    still = {};
    update();
}
void MotionMap::mouseReleaseEvent(QMouseEvent *e) {
    const auto *t = track();
    if (dragged || e->button() != Qt::LeftButton || !t)
        return;
    const int node = nodeAt(e->position());
    // Each click goes to the next time that it happens on the timeline.
    const auto next = [&](const QList<int> &clips, bool settled) {
        if (clips.empty())
            return;
        const auto frame = [&](int i) { return t->clips.at(i).start + (settled ? t->clips.at(i).blend : 0); };
        const auto later = std::ranges::find_if(clips, [&](int i) { return frame(i) > moment; });
        const int clip = later == clips.end() ? clips.first() : *later;
        go(clip, frame(clip));
    };
    if (node < 0) {
        if (const int link = linkAt(e->position()); link >= 0)
            next(graph.links.at(link).clips, false);
        return;
    }
    const auto &n = graph.nodes.at(node);
    if (n.id.isEmpty()) {
        if (!folded.remove(n.key))
            folded << n.key;
        sync(selected);
        return;
    }
    QList<int> clips;
    for (int i = 0; i < t->clips.size(); ++i)
        if (t->clips.at(i).id == n.id)
            clips << i;
    next(clips, true);
}
void MotionMap::mouseDoubleClickEvent(QMouseEvent *e) {
    const auto *t = track();
    const int node = nodeAt(e->position());
    dragged = true; // The release that follows is part of this gesture.
    if (!t || e->button() != Qt::LeftButton)
        return;
    if (node < 0) {
        own = false;
        fitView();
        still = {};
        update();
        return;
    }
    const auto id = graph.nodes.at(node).id;
    if (!id.isEmpty() && std::ranges::none_of(t->clips, [&](const StageClip &c) { return c.id == id; }))
        add(id);
}
void MotionMap::leaveEvent(QEvent *) {
    hover = hoverLink = -1;
    still = {};
    update();
}
bool MotionMap::event(QEvent *e) {
    if (e->type() != QEvent::ToolTip || !track())
        return QWidget::event(e);
    const auto *help = static_cast<QHelpEvent *>(e);
    const int node = nodeAt(help->pos()), link = node < 0 ? linkAt(help->pos()) : -1;
    QString text;
    if (link >= 0) {
        const auto &l = graph.links.at(link);
        QStringList frames;
        for (int i : l.clips)
            frames << QString::number(track()->clips.at(i).blend);
        text = QString("%1 → %2\nBlend: %3 frames").arg(l.from, l.to, frames.join(", "));
    } else if (node >= 0) {
        const auto &n = graph.nodes.at(node);
        const bool used = std::ranges::any_of(track()->clips, [&](const StageClip &c) { return c.id == n.id; });
        text = n.id.isEmpty() ? QString("%1 animations. Click to %2.").arg(n.leaves).arg(n.folded ? "open" : "fold")
               : used         ? n.id + "\nClick to go to it on the timeline"
                              : n.id + "\nDouble-click to add it at the current frame";
    }
    QToolTip::showText(help->globalPos(), text, this);
    return true;
}
} // namespace deylam
