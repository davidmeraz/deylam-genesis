#include "viewport/view.h"
#include "anatomy/anatomy.h"
#include "anatomy/polish.h"
#include "appearance/celestial.h"
#include <QMouseEvent>
#include <QGuiApplication>
namespace deylam {
SurfaceHit surface(const Scene &s, const Pane &p, QPointF pos, int skip) {
    auto rect = p.rect;
    float x = 2 * (pos.x() - rect.x()) / rect.width() - 1;
    float y = 1 - 2 * (pos.y() - rect.y()) / rect.height();
    auto inv = p.vp.inverted();
    auto o = inv.map(V(x, y, -1));
    auto hit = trace(s, o, (inv.map(V(x, y, 1)) - o).normalized(), skip, p.subset);
    // Never sculpt the interior or the opposite side through an open shoulder cut.
    if (!p.subset.isEmpty() && (p.side == "side" || p.side == "sideRight") && hit.object >= 0) {
        float side = p.side == "side" ? 1 : -1;
        if (hit.normal.x() * side <= 0 || hit.point.x() * side < 0)
            return {};
    }
    return hit;
}
QList<float> View::sculptMask(const Mesh &mesh, bool mirror) const {
    int level = scene.anatomy.detailLevel;
    if (foot.active)
        return footMask(mesh, level, sculptRegion, foot.left, mirror);
    if (hand.active)
        return handMask(mesh, level, sculptRegion, hand.left, mirror);
    return bodyMask(mesh, level, sculptRegion);
}
void View::setSculpt(bool enabled) {
    finish(false);
    if (enabled) {
        motionMode = celestialMode = atelierMode = strandsMode = identityMode = anatomyMode =
            topologyMode = drawing = false;
        corners = {};
    }
    if (!enabled && bodyMode)
        anatomyMode = true;
    const bool back = sculptMode && !enabled;
    sculptMode = enabled;
    if (back && arms.active)
        armTest = arms.drawnTest;
    if (enabled) {
        scene.edit = false;
        scene.selection.vertices.clear();
    }
    cursorVisible = false;
    changed();
}
void View::startStroke(Qt::KeyboardModifiers mods) {
    auto pane = at(last);
    auto hit = surface(display(), pane, last);
    if (hit.object < 0)
        return;
    if (scene.selection.object < 0)
        scene.selection.object = hit.object;
    if (hit.object != scene.selection.object) {
        info("Selecciona esa pieza con Alt + clic antes de esculpir");
        return;
    }
    base = scene;
    start = sample = last;
    tool = "Escultura";
    if (bodyMode)
        strokeOrigin = body.active();
    QList<float> mask;
    if (bodyMode && sculptRegion != "all")
        mask = sculptMask(strokeOrigin, scene.sym);
    stroke = std::make_unique<Sculpt>(display().active(), std::move(mask));
    dab = {};
    dab.brush = mods & Qt::ShiftModifier ? Brush::Smooth : brush;
    dab.strength = intensity * .01f;
    dab.mirror = scene.sym;
    dab.invert = negative != bool(mods & Qt::ControlModifier);
    stamp(pane, hit);
}
void View::stamp(const Pane &pane, SurfaceHit hit) {
    if (hit.object != scene.selection.object)
        return;
    auto &m = display().active();
    auto clip = pane.vp * m.transform.matrix() * QVector4D(hit.point, 1);
    // At the hit depth, one logical pixel may cover a different world distance than at the orbit target.
    dab.radius = 2 * clip.w() /
                 (pane.rect.height() * std::abs((pane.vp.transposed().mapVector(V(0, 1, 0))).length()));
    dab.radius *= radius;
    dab.center = hit.point;
    if (dab.brush != Brush::Grab && stroke->apply(m, dab))
        refresh();
}
void View::continueStroke(QPointF pos) {
    auto pane = at(start);
    if (dab.brush == Brush::Grab) {
        auto delta = pos - start;
        if (bodyMode)
            body.active() = strokeOrigin;
        else
            scene = base;
        auto &m = display().active();
        dab.offset = m.transform.matrix().inverted().mapVector(
            (pane.right * delta.x() - pane.up * delta.y()) * (dab.radius / radius));
        stroke->apply(m, dab);
        refresh();
        return;
    }
    // Fixed spacing avoids building up more material on high-frequency input devices.
    double step = std::max(2., radius * .2);
    auto diff = pos - sample;
    double distance = std::hypot(diff.x(), diff.y());
    if (distance < step)
        return;
    auto direction = diff / distance;
    for (double n = step; n <= distance; n += step) {
        sample += direction * step;
        if (pane.rect.contains(sample.toPoint()))
            stamp(pane, surface(display(), pane, sample));
    }
}
void View::inkSample(QPointF pos) {
    sample = pos;
    auto pane = at(start);
    if (!pane.rect.contains(pos.toPoint())) {
        finish(true);
        return;
    }
    const auto hit = surface(display(), pane, pos);
    if (hit.object != 0) {
        // Never bridge a gap, clothing or two different pieces of skin.
        finish(true);
        return;
    }
    auto q = linePosition(scene.anatomy, hit.point);
    if (!inkPath.empty()) {
        float step = (q - vec(inkPath.last())).length();
        if (step < .6f)
            return;
        if (step > 28) {
            finish(true);
            return;
        }
    }
    auto paths = base.celestial["lineStrokes"].toArray();
    int total = inkPath.size();
    for (auto path : paths)
        total += path.toArray().size();
    if (total >= maxInkPoints) {
        finish(true);
        info("Límite de 96 puntos de tinta. Elimina un trazo en Líneas");
        return;
    }
    inkPath.append(arr(q));
    if (inkPath.size() < 2)
        return;
    paths.append(inkPath);
    if (!validLines(paths)) {
        finish(false);
        return;
    }
    scene.celestial["lineStrokes"] = paths;
    refresh(false);
}
void View::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() == Qt::LeftButton && releaseCompass(e->position()))
        return;
    if(rigDrag && e->button()==Qt::LeftButton){
        moveRig(e->position());
        finish(true);
        return;
    }
    if (tool == "Tinta" && e->button() == Qt::LeftButton) {
        inkSample(e->position());
        finish(true);
        return;
    }
    if (dragKnot >= 0 && e->button() == Qt::LeftButton) {
        dragGuide(e->position());
        finish(true);
        return;
    }
    if (stroke && e->button() == Qt::LeftButton) {
        last = e->position();
        continueStroke(last);
        finish(true);
    }
}
bool View::event(QEvent *e) {
    if (e->type() == QEvent::Leave) {
        if (compassInside && !compassHeld)
            hoverCompass({-1, -1});
        cursorVisible = false;
        if (sculptMode || drawing)
            refresh(false);
    }
    if (e->type() == QEvent::FocusOut && (rigDrag || stroke || dragKnot >= 0 || tool == "Tinta"))
        finish(false);
    return QVulkanWindow::event(e);
}
} // namespace deylam
