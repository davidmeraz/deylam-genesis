#include "viewport/view.h"
#include "appearance/strands.h"
#include "appearance/identity.h"
#include <QPainter>
namespace deylam {
void View::setStrands(bool enable) {
    finish(false);
    strandsMode = enable;
    if (enable) {
        scene.edit = motionMode = celestialMode = atelierMode = identityMode = anatomyMode = drawing =
            topologyMode = sculptMode = cursorVisible = false;
        corners = {};
        if (nativeBody(scene) && currentMaster(scene)) {
            execute(scene, {{"command", "strands.frame"}});
            if (selectedLock(scene) < 0 && !scene.anatomy.hair.locks.empty())
                scene.selection = {firstLock(scene), {}};
        }
    }
    changed();
}
static QPointF project(const Pane &pane, V pt) {
    auto v = pane.vp.map(pt);
    return {pane.rect.left() + (.5 + .5 * v.x()) * pane.rect.width(),
            pane.rect.top() + (.5 - .5 * v.y()) * pane.rect.height()};
}
void View::paintGuide(QPainter &p, const Pane &pane) const {
    if (!rootColors.isEmpty() && currentMaster(scene)) {
        p.save();
        p.setPen(QPen(QColor("#141a2c"), 1));
        for (auto [index, color] : rootColors.asKeyValueRange()) {
            if (index >= scene.anatomy.hair.locks.size())
                continue;
            p.setBrush(color);
            p.drawEllipse(project(pane, guidePoints(scene.anatomy, index).first()), 5, 5);
        }
        p.restore();
        return;
    }
    int id = selectedLock(scene);
    if (!showGuide || id < 0 || !currentMaster(scene) ||
        !scene.meshes.at(scene.selection.object).visible)
        return;
    p.save();
    if (combHair && dragKnot > 0) {
        p.setPen(QPen(QColor("#98f6e6"), 1, Qt::DashLine));
        p.setBrush(QColor(80, 200, 190, 18));
        float radius = combRadius * headUnit(scene.anatomy) / pane.pixel;
        p.drawEllipse(project(pane, guidePoints(scene.anatomy, id).at(dragKnot)), radius, radius);
    }
    QPolygonF path;
    for (auto pt : guideCurve(scene.anatomy, id))
        path << project(pane, pt);
    p.setPen(QPen(QColor(14, 19, 38, 200), 4));
    p.drawPolyline(path);
    p.setPen(QPen(QColor("#8aebdc"), 1.6));
    p.drawPolyline(path);
    int i = 0;
    for (auto pt : guidePoints(scene.anatomy, id)) {
        p.setPen(QPen(QColor("#141a2c"), 1.5));
        p.setBrush(QColor(i == dragKnot ? "#ffffff" : i == 0 ? "#ffc37d" : "#98f6e6"));
        p.drawEllipse(project(pane, pt), 4.5, 4.5);
        i++;
    }
    p.restore();
}
void View::pressGuide(QPointF pos) {
    if (!currentMaster(scene) || scene.anatomy.hair.locks.empty())
        return;
    auto pane = at(pos);
    int id = selectedLock(scene);
    if (showGuide && id >= 0 && scene.active().visible) {
        auto pts = guidePoints(scene.anatomy, id);
        double best = 10;
        for (int i = 0; i < pts.size(); i++) {
            double distance = QLineF(project(pane, pts[i]), pos).length();
            if (distance < best) {
                best = distance;
                dragKnot = i;
            }
        }
        if (dragKnot >= 0) {
            if (combHair && dragKnot == 0) {
                dragKnot = -1;
                info("El peine fija las raíces. Desactívalo para mover la raíz.");
                return;
            }
            start = pos;
            base = scene;
            tool = combHair ? "Peinar capa" : "Mover punto de guía";
            refresh(false);
            return;
        }
    }
    auto hit = surface(display(), pane, pos);
    if (hit.object >= firstLock(scene)) {
        scene.selection = {hit.object, {}};
        showGuide = true;
        changed();
    }
}
void View::dragGuide(QPointF pos) {
    int index = selectedLock(base);
    if (index < 0 || dragKnot < 0)
        return;
    if (pos == start) {
        scene = base;
        refresh();
        return;
    }
    const auto &a = base.anatomy;
    V world = guidePoints(a, index).at(dragKnot);
    auto pane = at(start);
    auto ndc = pane.vp.map(world);
    auto delta = pos - start;
    ndc += V(2 * delta.x() / pane.rect.width(), -2 * delta.y() / pane.rect.height(), 0);
    V dest = pane.vp.inverted().map(ndc);
    try {
        Scene next = base;
        if (combHair) {
            execute(next, {{"command", "strands.comb"},
                           {"index", index},
                           {"knot", dragKnot},
                           {"delta", arr((dest - world) / headUnit(a))},
                           {"radius", combRadius}});
        } else {
            auto points = a.hair.locks[index].points;
            points[dragKnot] = guidePosition(a, index, dragKnot, dest);
            A data;
            for (auto pt : points)
                data << arr(pt);
            execute(next,
                    {{"command", "strands.edit"}, {"index", index}, {"values", J{{"points", data}}}});
        }
        scene = std::move(next);
        refresh();
    } catch (std::exception &e) {
        info(e.what());
    }
}
} // namespace deylam
