#include "animation/motion.h"
#include "viewport/view.h"
#include <QPainter>
#include <QLineF>
#include <cmath>
namespace deylam {
struct RigDrag {
    Rig rig;
    Pane pane;
    int joint, channel = -1;
    bool pole = false;
    IKKey goal;
    V rotation;
    QPointF pivot;
    J command;
};
namespace {
QPointF project(const Pane &p, V point) {
    auto a = p.vp.map(point);
    return QPointF(p.rect.center()) + QPointF(a.x() * p.rect.width() / 2, -a.y() * p.rect.height() / 2);
}
IKKey ikHandle(const Motion &m, const Rig &r, const Pose &pose, int end) {
    if (m.ik.contains(end)) {
        auto goal = controlAt(m, end, m.frame);
        if (goal.weight > 0)
            return goal;
    }
    return matchIK(r, pose, end);
}
constexpr int ringRadius(int channel) { return 32 + 14 * channel; }
} // namespace
void View::paintRig(QPainter &p, const Pane &pane, const Rig &rig, const Pose &pose) const {
    if (!motionMode || (!ikMode && !fkHandles))
        return;
    p.save();
    auto joint = [&](int i) { return project(pane, pose.skin[i].map(rig[i])); };
    const QColor edge("#141a2c"), gold("#ffcc68"), mint("#58edcf");
    if (ikMode) {
        for (int end : effectors) {
            bool active = end == effectors[effector];
            auto key = rigDrag && active ? rigDrag->goal : ikHandle(scene.motion, rig, pose, end);
            auto center = project(pane, key.target), pole = project(pane, key.pole);
            if (active) {
                p.setPen(QPen(gold, 1.5, Qt::DashLine));
                p.drawLine(pole, joint(end - 1));
                p.setPen(QPen(edge, 2));
                p.setBrush(gold);
                p.drawPolygon(QPolygonF{pole + QPointF(0, -8), pole + QPointF(8, 0),
                                        pole + QPointF(0, 8), pole + QPointF(-8, 0)});
            }
            p.setBrush(Qt::NoBrush);
            auto color = active ? gold : mint;
            if (QLineF(center, joint(end)).length() > 3) {
                p.setPen(QPen(color, 1.6, Qt::DashLine));
                p.drawLine(center, joint(end));
            }
            p.setPen(QPen(edge, 5));
            p.drawEllipse(center, 12, 12);
            p.setPen(QPen(color, 2.6));
            p.drawEllipse(center, 12, 12);
            if (active) {
                auto label = boneNames[end];
                if (key.weight == 1 && (pose.skin[end].map(rig[end]) - key.target).length() > .001f)
                    label += " · Fuera de alcance";
                QRectF tag(center + QPointF(17, -12),
                           QSizeF(p.fontMetrics().horizontalAdvance(label) + 16, 24));
                if (tag.right() > pane.rect.right())
                    tag.moveRight(center.x() - 17);
                p.setPen(Qt::NoPen);
                p.setBrush(edge);
                p.drawRoundedRect(tag, 5, 5);
                p.setPen(gold);
                p.drawText(tag, Qt::AlignCenter, label);
            }
        }
    } else {
        const auto center = joint(selectedBone);
        p.setBrush(Qt::NoBrush);
        for (int i = 0; i < 3; ++i) {
            auto r = ringRadius(i);
            QColor tint = QColor(i == 0 ? "#ff888c" : i == 1 ? "#6fe9ad" : "#7ebaff");
            p.setPen(QPen(edge, 4));
            p.drawEllipse(center, r, r);
            p.setPen(QPen(tint, rigDrag && rigDrag->channel == i ? 4 : 2));
            p.drawEllipse(center, r, r);
            QPointF pos = center + QPointF(i == 0 ? -r : i == 1 ? 0 : r, i == 1 ? -r : 0);
            p.setPen(Qt::NoPen);
            p.setBrush(edge);
            p.drawEllipse(pos, 10, 10);
            p.setBrush(Qt::NoBrush);
            p.setPen(tint);
            p.drawText(QRectF(pos - QPointF(10, 10), QSizeF(20, 20)), Qt::AlignCenter,
                       QString("XYZ").mid(i, 1));
        }
    }
    p.restore();
}
bool View::pressRig(const Pane &pane, const Rig &rig, const Pose &pose) {
    if (!keyRig || (!ikMode && !fkHandles))
        return false;
    auto drag = std::make_shared<RigDrag>();
    drag->rig = rig;
    drag->pane = pane;
    if (ikMode) {
        double nearest = 17;
        int picked = -1;
        for (int i = 0; i < 4; ++i) {
            int end = effectors[i];
            auto goal = ikHandle(scene.motion, rig, pose, end);
            for (bool pole : {false, true}) {
                if (pole && i != effector)
                    continue;
                auto dist = QLineF(last, project(pane, pole ? goal.pole : goal.target)).length();
                if (dist < nearest) {
                    nearest = dist;
                    picked = i;
                    drag->pole = pole;
                    drag->goal = goal;
                }
            }
        }
        if (picked < 0)
            return false;
        effector = picked;
        drag->joint = selectedBone = effectors[picked];
    } else {
        drag->joint = selectedBone;
        drag->pivot = project(pane, pose.skin[selectedBone].map(rig[selectedBone]));
        auto dist = QLineF(last, drag->pivot).length();
        for (int i = 0; i < 3; ++i)
            if (std::abs(dist - ringRadius(i)) <= 6)
                drag->channel = i;
        if (drag->channel < 0)
            return false;
        drag->rotation = keyAngles(scene.motion, selectedBone);
    }
    start = last;
    axis = -1;
    tool = ikMode ? "IK" : "FK";
    rigDrag = drag;
    refresh(false);
    return true;
}
void View::moveRig(QPointF pos) {
    auto &d = *rigDrag;
    const auto &m = scene.motion;
    if ((pos - start).manhattanLength() < 3 && d.command.isEmpty())
        return;
    auto draft = m;
    J op{{"bone", boneNames[d.joint]}, {"frame", m.frame}};
    if (d.channel >= 0) {
        V values = d.rotation;
        const QLineF initial(d.pivot, start), current(d.pivot, pos);
        auto angle = std::remainder(initial.angleTo(current), 360.);
        values[d.channel] = qBound(-120.f, float(values[d.channel] + angle), 120.f);
        for (int i = 0; i < 3; ++i)
            values[i] = qBound(-120.f, values[i], 120.f);
        draft.keys[d.joint][m.frame] = values;
        op["command"] = "motion.key";
        op["rotation"] = arr(values);
    } else {
        const auto &pane = d.pane;
        V &point = d.pole ? d.goal.pole : d.goal.target;
        // Unproject at the handle's own depth, also in perspective and quad views.
        auto clip = pane.vp.map(point);
        QPointF delta = pos - start;
        if (axis < 0) {
            auto original = clip;
            clip += V(2 * delta.x() / pane.rect.width(), -2 * delta.y() / pane.rect.height(), 0);
            auto inv = pane.vp.inverted();
            point += inv.map(clip) - inv.map(original);
        } else
            point[axis] += (delta.x() - delta.y()) * pane.pixel;
        start = pos;
        draft.ik[d.joint][m.frame] = d.goal;
        op["command"] = "motion.ik";
        op["target"] = arr(d.goal.target);
        op["pole"] = arr(d.goal.pole);
        op["weight"] = d.goal.weight;
        op["radius"] = 5;
    }
    d.command = op;
    posePreview = std::make_shared<Pose>(sampleClip(d.rig, draft).at(m.frame));
    updatePose();
}
void View::finishRig(bool accept) {
    auto drag = std::exchange(rigDrag, {});
    tool.clear();
    axis = -1;
    posePreview.reset();
    if (accept && !drag->command.isEmpty())
        keyRig(drag->command);
    else
        changed();
    refresh(false);
}
} // namespace deylam
