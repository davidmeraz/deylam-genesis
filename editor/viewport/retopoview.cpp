#include "viewport/view.h"
#include "modeling/topology.h"
#include <QPainter>
namespace deylam {
void View::setTopology(bool enable, bool draw) {
    finish(false);
    topologyMode = enable;
    drawing = enable && draw && scene.selection.object >= 0 && scene.active().source.isEmpty();
    corners = {};
    if (enable) {
        motionMode = celestialMode = atelierMode = strandsMode = identityMode = anatomyMode =
            sculptMode = false;
        scene.edit = false;
        scene.selection.vertices.clear();
    }
    cursorVisible = false;
    changed();
}
static QPointF screenPoint(const Pane &p, V pt, const QMatrix4x4 &mat) {
    auto ndc = (p.vp * mat).map(pt);
    return QPointF(p.rect.left() + (.5 + .5 * ndc.x()) * p.rect.width(),
                   p.rect.top() + (.5 - .5 * ndc.y()) * p.rect.height());
}
void View::placeCorner(QPointF pos) {
    int active = scene.selection.object;
    if (active < 0) {
        info("Selecciona la pieza de origen en Escena");
        return;
    }
    auto pane = at(pos);
    auto target = retopoIndex(scene);
    auto hit = surface(scene, pane, pos, target);
    if (hit.object != active) {
        info("Haz clic en la superficie visible de la pieza activa");
        return;
    }
    auto mat = scene.active().transform.matrix();
    QJsonValue corner = arr(hit.point);
    if (target >= 0) {
        const auto &mesh = scene.meshes.at(target);
        double best = 10;
        float depth = (pane.vp * mat * QVector4D(hit.point, 1)).w();
        float unit =
            2 * depth / (pane.rect.height() * pane.vp.transposed().mapVector(V(0, 1, 0)).length());
        for (int i = 0; i < mesh.points.size(); i++) {
            V pt = mesh.points[i];
            if (mat.mapVector(pt - hit.point).length() > unit * 22)
                continue;
            auto dist = QLineF(pos, screenPoint(pane, pt, mat)).length();
            if (dist < best) {
                best = dist;
                corner = i;
            }
        }
    }
    if (corners.contains(corner)) {
        info("Esquina ya seleccionada");
        return;
    }
    corners.append(corner);
    if (corners.size() == 4) {
        Scene before = scene;
        try {
            execute(scene, {{"command", "topology.quad"}, {"corners", corners}});
            corners = {};
            commit(before, "Trazar cuadrilátero");
        } catch (std::exception &e) {
            scene = before;
            corners.removeLast();
            info(e.what());
        }
    }
    refresh(false);
}
void View::paintTopology(QPainter &p, const Pane &pane) const {
    if (!drawing || scene.selection.object < 0)
        return;
    const auto &mesh = scene.meshes.at(scene.selection.object);
    auto mat = mesh.transform.matrix();
    auto index = retopoIndex(scene);
    p.save();
    auto project = [&](V v) { return screenPoint(pane, v, mat); };
    if (index >= 0) {
        auto &dst = scene.meshes[index];
        if (dst.visible) {
            QPolygonF poly;
            for (auto &f : dst.faces) {
                poly.clear();
                for (int i : f)
                    poly << project(dst.points[i]);
                p.setPen(QPen(QColor("#59e5c2"), 1.7));
                p.setBrush(QColor(37, 203, 169, 44));
                p.drawPolygon(poly);
            }
            p.setPen(QPen(QColor("#103e3b"), 1));
            p.setBrush(QColor("#a2ffe6"));
            for (auto v : dst.points)
                p.drawEllipse(project(v), 3, 3);
        }
    }
    QPolygonF draft;
    for (auto c : corners) {
        if (c.isArray())
            draft << project(vec(c));
        else if (index >= 0)
            draft << project(scene.meshes[index].points.value(c.toInt()));
    }
    p.setPen(QPen(QColor("#ffcb85"), 2));
    p.setBrush(QColor("#ffe1b0"));
    p.drawPolyline(draft);
    for (auto v : draft)
        p.drawEllipse(v, 4, 4);
    if (!draft.empty() && cursorVisible && pane.rect.contains(last.toPoint())) {
        p.setPen(QPen(QColor("#ffcfa6"), 1.4, Qt::DashLine));
        p.drawLine(draft.last(), last);
        if (draft.size() == 3)
            p.drawLine(last, draft.first());
    }
    p.setPen(QColor("#adebda"));
    p.drawText(pane.rect.left() + 15, pane.rect.bottom() - 16,
               QString("Trazar   %1 / 4    ·    Clic derecho para retroceder").arg(corners.size()));
    p.restore();
}
} // namespace deylam
