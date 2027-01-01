#include "animation/motion.h"
#include "appearance/celestial.h"
#include "appearance/strands.h"
#include "appearance/identity.h"
#include "viewport/view.h"
#include <QScopeGuard>
#include <QQuaternion>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QCursor>
#include <QPolygonF>
namespace deylam {
void View::turn(int step) {
    auto &cam = limb().active ? limb().camera : scene.cam;
    (limb().active ? limb().quad : scene.quad) = false;
    cam.ortho = true;
    cam.pitch = 0;
    cam.yaw = ((step % 8 + 8) % 8) * 45;
    cam.side = cam.yaw == 0 ? "front" : cam.yaw == 90 ? "side" : cam.yaw == 180 ? "back" : "orbit";
    refresh(false);
}
QList<QImage> View::turntable() {
    require(isExposed() && isValid() && supportsGrab() && !scene.meshes.isEmpty(),
            "Se necesita un visor visible con un modelo");
    auto &cam = limb().active ? limb().camera : scene.cam;
    auto &split = limb().active ? limb().quad : scene.quad;
    auto camera = cam;
    bool quad = split;
    auto restore = qScopeGuard([&] {
        cam = camera;
        split = quad;
        refresh(false);
    });
    QList<QImage> images;
    for (int i = 0; i < 8; i++) {
        turn(i);
        auto frame = grab();
        require(!frame.isNull(), "No se pudo capturar el giro");
        images << frame.scaled(frame.size().boundedTo({1280, 960}), Qt::KeepAspectRatio,
                               Qt::SmoothTransformation);
    }
    return images;
}
QString View::workspace() const {
    if (headNeck.active) return "headNeck";
    if (torso.active) return "torso";
    if (arms.active) return "arms";
    if (legs.active) return "legs";
    if (limb().active)
        return foot.active ? "feet" : "hands";
    if (bodyMode && (anatomyMode || sculptMode))
        return "body";
    if (identityMode)
        return expressionMode ? "expression" : "face";
    if (strandsMode)
        return "hair";
    if (atelierMode)
        return "outfit";
    if (celestialMode)
        return "material";
    if (motionMode)
        return showBones ? "rig" : "animation";
    if (scene.edit || topologyMode || sculptMode || anatomyMode)
        return "tools";
    return "preview";
}
void View::followLimb(const QString &region) {
    trackedBone = region == "handLeft"    ? HandL
                  : region == "handRight" ? HandR
                  : region == "footLeft"  ? FootL
                  : region == "footRight" ? FootR
                                          : -1;
    restTarget = lastTarget = scene.cam.target;
}
void View::focusLimb(int angle) {
    require(angle >= 0 && angle < limb().names().size(), "Vista local desconocida");
    limb().angle = angle;
    limb().quad = false;
    limb().camera = {0, 0, 1, {}, true, limb().names()[angle]};
    refresh(false);
}
QStringList View::viewLabels() const {
    const auto &part = limb();
    if (!part.active)
        return cameraLabels;
    if (part.upperBody) {
        auto labels = torsoLabels;
        if (headNeck.active && jawReference) {
            labels[1] = labels[3] = QString{};
            labels[4] = "Contrapicado";
        }
        return labels;
    }
    if (part.reach)
        return part.zone().labels();
    if (part.feet)
        return part.volume ? footVolumeLabels : footLabels;
    return part.volume ? volumeLabels : handLabels;
}
int View::viewIndex() const {
    const auto &part = limb();
    if (part.active)
        return !part.quad && part.camera.side == part.names()[part.angle] ? part.angle : -1;
    if (scene.quad)
        return -1;
    return cameraViews.indexOf(scene.cam.side == "sideRight" ? "side" : scene.cam.side);
}
void View::lookFrom(int index) {
    finish(false);
    if (limb().active)
        focusLimb(index);
    else {
        scene.quad = false;
        execute(scene, {{"command", "camera.set"}, {"view", cameraViews.at(index)}});
    }
    changed();
}
void View::setLimbVolume(bool enabled, int angle) {
    bool switched = limb().volume != enabled;
    limb().volume = enabled;
    focusLimb(angle);
    if (switched)
        changed();
}
void View::leaveLimb() {
    if (!limb().active)
        return;
    auto &study = limb();
    study.active = false;
    study.geometry = {};
    study.slice = {};
    study.markers.clear();
    sculptRegion = study.previousMask;
    reliefMap = study.previousRelief;
    curvatureMap = false;
    jawMap = 0;
    bodyPose = study.previousPose;
    armTest = legTest = 0;
}
void View::updateCharacter() {
    const auto &a = scene.anatomy;
    if (!a.detailLevel || workspace() == "tools" || !motionReady(scene)) {
        previewCage = {};
        body = {};
        return;
    }

    // Reuse only the subdivided surface. Materials, attachments, pose and
    // visibility always come from the current document.
    const Mesh &cage = std::as_const(scene.meshes).first();
    const auto &prior = body.anatomy;
    if (previewCage.points.isEmpty() || cage.points != previewCage.points ||
        cage.faces != previewCage.faces || prior.detailLevel != a.detailLevel ||
        prior.detail != a.detail || prior.params["height"] != a.params["height"]) {
        body = characterPreview(scene);
        previewCage = cage;
        return;
    }
    const Mesh surface = std::as_const(body.meshes).first();
    body = scene;
    auto &m = body.meshes.first();
    m.points = surface.points;
    m.normals = surface.normals;
    m.faces = surface.faces;
    body.anatomy.evaluated[0] = m.points;
    conformPortrait(cage, body);
}
const Mesh *View::headEars() const {
    // Keep the brush on the single body surface, including during ray picking.
    if (!headNeck.active || !includeHeadEars || sculptMode || scene.anatomy.identity.isEmpty())
        return nullptr;
    for (const auto &m : scene.meshes)
        if (m.name == "Face.Ears" && m.visible)
            return &m;
    return nullptr;
}
void View::updateBody() {
    bodyMode = (anatomyMode || (bodyMode && sculptMode)) &&
               (scene.meshes.empty() || (nativeBody(scene) && currentMaster(scene)));
    if (!bodyMode || !anatomyMode || scene.meshes.empty())
        armTest = legTest = 0;
    if (!bodyMode || scene.meshes.empty())
        leaveLimb();
    if (!identityMode)
        expressionMode = false;
    if (bodyMode && !scene.meshes.empty()) {
        if (scene.selection.object != 0)
            scene.selection = {0, {}};
        previewCage = {};
        body = bodyStudy(scene);
        if (headNeck.active) {
            headNeck.frames = headNeckFrames(body.anatomy, jawReference);
            return;
        }
        if (torso.active) {
            torso.frames = torsoFrames(body.anatomy);
            torso.geometry.indices = torsoProfileSubset(body);
            return;
        }
        if (limb().reach) {
            auto &study = limb();
            const auto rig = skeleton(body);
            auto test = [&](int i) {
                return !i ? Pose{} : study.feet ? legTestPose(rig, i) : armTestPose(rig, i);
            };
            study.drawnTest = study.feet ? 0 : drawnArms(body);
            study.plates = reachFrames(rig, study.zone(), test(study.drawnTest));
            const auto cameras =
                drawnPose() ? study.plates
                            : reachFrames(rig, study.zone(), test(study.feet ? legTest : armTest));
            std::copy(cameras.begin(), cameras.end(), study.frames.begin());
            auto drawings = reachDrawings(body, study.zone(), study.details);
            for (int i = 0; i < 4; ++i)
                drawings[i].opacity = study.refs[i].opacity;
            study.refs = drawings;
            study.geometry = {};
            if (study.feet) // The hands would cover the hips from the side.
                study.geometry.indices = torsoProfileSubset(body);
            return;
        }
        if (limb().active) {
            auto rig = skeleton(body);
            limb().markers.clear();
            if (foot.active) {
                auto pose = legTest ? legTestPose(rig, legTest) : Pose{};
                for (int i = 0; i < 4; i++)
                    foot.frames[i] = footFrame(rig, foot.left, i, pose);
                if (foot.volume) {
                    foot.geometry = handVolume(body, foot.left, legTest, true);
                    foot.slice = foot.geometry.active.section(foot.distance());
                } else {
                    foot.geometry = {};
                    foot.slice = {};
                    // Isolate the same surface for Vulkan and brush ray tests.
                    auto mask =
                        footMask(body.active(), scene.anatomy.detailLevel, "feet", foot.left, false);
                    auto &indices = foot.geometry.indices;
                    indices.reserve(mask.size());
                    for (float weight : mask)
                        indices << (weight > 0 ? 0 : -1);
                }
                return;
            }
            if (limb().volume) {
                limb().geometry = handVolume(body, limb().left, armTest);
                limb().slice = limb().geometry.active.section(limb().distance());
            } else {
                limb().geometry = {};
                limb().slice = {};
            }
            for (int i = 0; i < 4; ++i)
                limb().frames[i] = handFrame(rig, limb().left, i);
            if (armTest) {
                auto pose = armTestPose(rig, armTest);
                for (int i = 0; i < 4; ++i) {
                    auto &f = limb().frames[i];
                    f.center = pose.skin[limb().left ? HandL : HandR].map(f.center);
                }
            }
            return;
        }
        if (scene.cam.target != lastTarget)
            trackedBone = -1;
        if (trackedBone >= 0) {
            auto rig = skeleton(display());
            Pose pose;
            if (armTest)
                pose = armTestPose(rig, armTest);
            else if (legTest)
                pose = legTestPose(rig, legTest);
            else if (posedBody() && duration(scene.motion))
                pose = sampleClip(rig, scene.motion).at(scene.motion.frame);
            lastTarget = scene.cam.target = pose.skin[trackedBone].map(restTarget);
        }
    } else {
        trackedBone = -1;
        updateCharacter();
        if (isolatingHair()) {
            // Keep the detail cache and indices shared by the renderer and picking.
            // At base resolution there is no display copy yet.
            if (body.meshes.empty())
                body = scene;
            const int first = firstLock(scene);
            for (int i = 0; i < first; ++i)
                body.meshes[i].visible = false;
        }
    }
}
void View::showDrawnPose() {
    if (!limb().reach)
        return;
    armTest = legTest = 0;
    (limb().feet ? legTest : armTest) = limb().drawnTest;
    refresh();
}
void View::setWorkspace(QString name) {
    const QMap<QString, LimbStudy *> studies{{"headNeck", &headNeck}, {"torso", &torso}, {"arms", &arms},
                                             {"legs", &legs},         {"hands", &hand},  {"feet", &foot}};
    if (studies.contains(name)) {
        require(motionReady(scene), "Se necesita un cuerpo nativo vinculado");
        if (limb().active && workspace() != name)
            leaveLimb();
        auto &study = *studies[name];
        if (!study.active) {
            study.previousMask = sculptRegion;
            study.previousPose = bodyPose;
            study.previousRelief = reliefMap;
            sculptRegion = name;
            reliefMap = false;
        }
        study.active = true;
        trackedBone = -1;
        armTest = torso.active ? armTests.indexOf("horizontal") : arms.active ? drawnArms(scene) : 0;
        legTest = 0;
        showBones = bodyPose = false;
        focusLimb(study.angle);
        setAnatomy(true);
        return;
    }
    if (name == "body") {
        leaveLimb();
        require(scene.meshes.empty() || (nativeBody(scene) && currentMaster(scene)),
                "Cuerpo requiere una base nativa vinculada o una escena vacía");
        showBones = false;
        setAnatomy(true);
    } else if (name == "face" || name == "expression") {
        hideHair = name == "face";
        expressionMode = name == "expression";
        setIdentity(true);
    } else if (name == "hair") {
        hideHair = false;
        setStrands(true);
    } else if (name == "outfit" || name == "material" || name == "rig" || name == "animation" ||
               name == "preview") {
        finish(false);
        hideHair = false;
        if (!scene.meshes.empty())
            execute(scene, {{"command", "celestial.frame"}, {"region", "full"}});
        showBones = name == "rig";
        if (name == "outfit")
            setAtelier(true);
        else if (name == "material")
            setCelestial(true);
        else if (name == "preview") {
            scene.edit = motionMode = celestialMode = atelierMode = strandsMode = identityMode =
                anatomyMode = drawing = topologyMode = sculptMode = cursorVisible = false;
            corners = {};
            changed();
        } else
            setMotion(true);
    } else
        require(false, "Espacio de trabajo desconocido");
}
QList<Pane> View::panes() const {
    QList<Pane> result;
    bool quad = limb().active ? limb().quad : scene.quad;
    for (int i = 0; i < (quad ? 4 : 1); i++) {
        auto c = scene.cam;
        int angle = quad ? i : limb().angle;
        if (limb().active) {
            c = limb().camera;
            c.target += limb().frame(angle).center;
            c.span *= limb().frame(angle).span;
            if (quad) {
                c.side = limb().names()[angle];
                c.yaw = c.pitch = 0;
            }
        } else if (quad && i < 3) {
            c.ortho = true;
            c.side = QStringList{"front", "side", "back"}[i];
            c.yaw = i * 90;
            c.pitch = 0;
        }
        auto r = quad ? QRect(i % 2 * width() / 2, i / 2 * height() / 2, width() / 2, height() / 2)
                      : QRect(0, 0, width(), height());
        float aspect = float(r.width()) / std::max(r.height(), 1);
        float h = c.span / std::min(1.f, std::max(.1f, aspect)), b = h * aspect;
        auto q = QQuaternion::fromEulerAngles(-c.pitch, c.yaw, 0);
        if (limb().active)
            q = limb().frame(angle).orientation * q;
        V dir = q * V(0, 0, 1), up = q * V(0, 1, 0), right = q * V(1, 0, 0);
        QMatrix4x4 vp;
        if (c.ortho)
            vp.ortho(-b / 2, b / 2, -h / 2, h / 2, -16 * h, 16 * h);
        else
            vp.perspective(35, aspect, h * .005, h * 100);
        vp.lookAt(c.target + dir * (h * 1.5858f), c.target, up);
        QString label = c.side == "orbit"       ? QString("Libre")
                        : c.side == "sideRight" ? QString("Perfil derecho")
                                                : cameraLabels.value(cameraViews.indexOf(c.side));
        if (limb().upperBody) {
            label = (headNeck.active ? "Cabeza y cuello   ·   " : "Torso   ·   ") +
                    (c.side == "orbit" ? QString("Libre") : torsoLabels[angle]);
            if (headNeck.active && jawReference && c.side != "orbit" && angle == 4)
                label = "Mandíbula   ·   Contrapicado";
        } else if (limb().reach && limb().active) {
            label = (limb().feet   ? QString("Piernas")
                     : limb().left ? QString("Brazo izquierdo")
                                   : QString("Brazo derecho")) +
                    "   ·   " + (c.side == "orbit" ? QString("Libre") : viewLabels()[angle]);
        } else if (limb().active) {
            label = (foot.active   ? (foot.left ? QString("Pie izquierdo") : QString("Pie derecho"))
                     : limb().left ? QString("Izquierda")
                                   : QString("Derecha")) +
                    "   ·   " +
                    (c.side == "orbit" ? QString("Libre") : viewLabels()[angle]);
        }
        result.append({r, vp, label + (c.ortho ? "   ·   Ortográfica" : "   ·   Perspectiva"), c.side,
                       right, up, h / std::max(1, r.height()),
                       foot.active   ? foot.geometry.indices
                       : legs.active ? legs.geometry.indices
                       : torso.active && (c.side == "side" || c.side == "sideRight")
                           ? torso.geometry.indices
                           : QList<int>{}});
    }
    return result;
}
Pane View::at(QPointF pos) const {
    for (auto p : panes())
        if (p.rect.contains(pos.toPoint()))
            return p;
    return panes().last();
}
void View::selectPieces(const QSet<QString> &names) {
    selectedPieces.clear();
    int active = -1;
    for (int i = 0; i < scene.meshes.size(); ++i) {
        const auto &mesh = scene.meshes.at(i);
        if (!mesh.visible || !names.contains(mesh.name))
            continue;
        selectedPieces.insert(mesh.name);
        if (active < 0 || i == scene.selection.object)
            active = i;
    }
    if (selectedPieces.size() < 2)
        selectedPieces.clear();
    scene.selection = {active, {}};
    missing.clear();
    changed();
}

void View::selectBox(const Pane &pane, QRect box, bool additive) {
    QSet<QString> names;
    if (additive && scene.selection.object >= 0) {
        names = selectedPieces;
        names.insert(scene.active().name);
    }
    const auto rect = pane.rect;
    const QPolygonF region{QRectF(box)};
    for (const auto &mesh : std::as_const(scene.meshes)) {
        if (!mesh.visible || names.contains(mesh.name))
            continue;
        const auto matrix = pane.vp * mesh.transform.matrix();
        QList<QPointF> projected;
        projected.reserve(mesh.points.size());
        for (const auto &point : mesh.points) {
            const auto p = matrix * QVector4D(point, 1);
            if (p.w() <= 0) {
                projected.append(QPointF(qQNaN(), qQNaN()));
                continue;
            }
            const QPointF pos(rect.x() + (1 + p.x()/p.w()) * rect.width()/2,
                              rect.y() + (1 - p.y()/p.w()) * rect.height()/2);
            if (QRectF(box).contains(pos)) {
                names.insert(mesh.name);
                break;
            }
            projected.append(pos);
        }
        if (names.contains(mesh.name))
            continue;
        // A small box can cross a face without enclosing a single vertex.
        QPolygonF polygon;
        for (const auto &face : mesh.faces) {
            polygon.clear();
            for (int index : face)
                if (qIsFinite(projected.at(index).x()))
                    polygon << projected.at(index);
            if (polygon.size() >= 3 && polygon.boundingRect().intersects(box) && polygon.intersects(region)) {
                names.insert(mesh.name);
                break;
            }
        }
    }
    selectPieces(names);
}

void View::pick(QPointF pos, bool multi) {
    if (bodyMode)
        return;
    auto pane = at(pos);
    auto r = pane.rect;
    float x = (pos.x() - r.x()) * 2 / r.width() - 1, y = 1 - (pos.y() - r.y()) * 2 / r.height();
    auto inv = pane.vp.inverted();
    auto origin = inv.map(V(x, y, -1));
    auto ray = (inv.map(V(x, y, 1)) - origin).normalized();
    if (topologyMode && scene.selection.object >= 0 && !scene.active().source.isEmpty() &&
        scene.active().visible)
        return;
    int hit = scene.edit ? -1 : trace(display(), origin, ray).object;
    float closest = 1e12;
    // Pick the nearest surface with a local-space ray. Vertex mode allows selection through wireframe.
    for (int i = 0; scene.edit && i < scene.meshes.size(); i++) {
        const Mesh &m = scene.meshes.at(i);
        if (!m.visible)
            continue;
        auto mat = m.transform.matrix();
        if (scene.edit && i == scene.selection.object) {
            for (int j = 0; j < m.points.size(); j++) {
                auto p = pane.vp * mat * QVector4D(m.points[j], 1);
                if (p.w() <= 0)
                    continue;
                auto a = p.toVector3DAffine();
                float dist = std::hypot((a.x() - x) * r.width() / 2, (a.y() - y) * r.height() / 2);
                float depth = V::dotProduct(mat.map(m.points[j]) - origin, ray);
                float score = dist + depth / pane.pixel * .09f;
                if (dist < 10 && score < closest) {
                    hit = j;
                    closest = score;
                }
            }
            break;
        }
    }
    if (scene.edit) {
        auto &v = scene.selection.vertices;
        if (!multi)
            v.clear();
        if (hit >= 0) {
            if (v.contains(hit))
                v.remove(hit);
            else
                v.insert(hit);
        }
    } else
        scene.selection = {hit, {}};
    missing.clear();
    changed();
}
void View::setMotion(bool enable) {
    finish(false);
    motionMode = enable;
    if (enable) {
        scene.edit = celestialMode = atelierMode = strandsMode = identityMode = anatomyMode = drawing =
            topologyMode = sculptMode = cursorVisible = false;
        corners = {};
    }
    changed();
}
void View::setCelestial(bool enable) {
    finish(false);
    celestialMode = enable;
    if (enable) {
        scene.edit = motionMode = atelierMode = strandsMode = identityMode = anatomyMode = drawing =
            topologyMode = sculptMode = cursorVisible = false;
        corners = {};
    }
    changed();
}
void View::setAtelier(bool enable) {
    finish(false);
    atelierMode = enable;
    if (enable) {
        hideHair = showBones = false;
        scene.edit = motionMode = celestialMode = strandsMode = identityMode = anatomyMode = drawing =
            topologyMode = sculptMode = cursorVisible = false;
        corners = {};
        if (nativeBody(scene) && currentMaster(scene))
            execute(scene, {{"command", "atelier.frame"}});
    }
    changed();
}
void View::setIdentity(bool enable) {
    finish(false);
    identityMode = enable;
    if (enable) {
        scene.edit = motionMode = celestialMode = atelierMode = strandsMode = anatomyMode = drawing =
            topologyMode = sculptMode = cursorVisible = false;
        corners = {};
        if (nativeBody(scene) && currentMaster(scene))
            execute(scene, {{"command", "identity.frame"}});
    }
    changed();
}
void View::setAnatomy(bool enable) {
    finish(false);
    anatomyMode = enable;
    if (enable) {
        scene.edit = false;
        if (nativeBody(scene) && currentMaster(scene)) {
            scene.selection = {0, {}};
            if (!bodyMode && !limb().active) {
                auto framed = bodyStudy(scene);
                execute(framed, {{"command", "celestial.frame"}, {"region", "full"}});
                scene.cam = framed.cam;
                scene.style = "solid";
                scene.quad = false;
            }
        } else if (!scene.meshes.empty())
            scene.frame();
        motionMode = celestialMode = atelierMode = strandsMode = identityMode = drawing = topologyMode =
            sculptMode = false;
        corners = {};
        cursorVisible = false;
    }
    changed();
}
void View::begin(QString op) {
    if (motionMode)
        setMotion(false);
    if (celestialMode)
        setCelestial(false);
    if (atelierMode)
        setAtelier(false);
    if (strandsMode)
        setStrands(false);
    if (identityMode)
        setIdentity(false);
    if (anatomyMode)
        setAnatomy(false);
    finish(false);
    if (sculptMode)
        setSculpt(false);
    if (topologyMode)
        setTopology(false);
    if (scene.selection.object < 0 || (scene.edit && scene.selection.vertices.empty())) {
        info("Selecciona primero un objeto o sus vértices");
        return;
    }
    base = scene;
    tool = op;
    axis = -1;
    start = last = mapFromGlobal(QCursor::pos());
    if (!QRect(0, 0, width(), height()).contains(start.toPoint()))
        start = last = QPoint(width() / 2, height() / 2);
    refresh(false);
}
void View::finish(bool accept) {
    if (rigDrag) return finishRig(accept);
    if (tool.isEmpty())
        return;
    auto label = tool;
    tool.clear();
    if (label == "Tinta") {
        accept = accept && inkPath.size() >= 2;
        inkPath = {};
    }
    if (dragKnot >= 0) {
        dragKnot = -1;
        if (scene.anatomy.hair == base.anatomy.hair)
            accept = false;
    }
    if (stroke) {
        stroke.reset();
        const Mesh &original = bodyMode ? strokeOrigin : base.active();
        if (accept && display().active().points == original.points) {
            accept = false;
            info("Sin cambios. Aumenta el radio o utiliza una malla más densa");
        }
        if (accept && bodyMode) {
            try {
                applyBodyStroke(scene, original, body.active());
            } catch (const std::exception &e) {
                info(e.what());
                accept = false;
            }
        }
        strokeOrigin = {};
    }
    if (accept)
        commit(base, label);
    else {
        scene = base;
        missing.clear();
        changed();
    }
    base = {};
}
void View::mousePressEvent(QMouseEvent *e) {
    requestActivate();
    last = e->position();
    if (!tool.isEmpty()) {
        finish(!rigDrag && dragKnot < 0 && !stroke && e->button() == Qt::LeftButton);
        return;
    }
    if (e->button() == Qt::LeftButton && pressCompass(last))
        return;
    if (e->button() == Qt::LeftButton && e->modifiers() == (Qt::ControlModifier | Qt::ShiftModifier)) {
        const auto mode = scene.celestial.value("lineMode").toString();
        if ((mode != "anime" && mode != "anatomy") || !nativeBody(scene) || scene.edit ||
            scene.style == "wire" || sculptMode || topologyMode || motionMode || posedBody() ||
            armTest || legTest || (bodyMode && (curvatureMap || reliefMap || jawMap))) {
            info("Usa Líneas en Anatomía o Anime sobre la piel en reposo, sin mapas ni pinceles");
            return;
        }
        base = scene;
        tool = "Tinta";
        axis = -1;
        start = last;
        inkSample(last);
        return;
    }
    if (motionMode && e->button() == Qt::LeftButton) {
        if (showBones && duration(scene.motion) && motionReady(display())) {
            if (pauseRig) pauseRig();
            auto pane = at(last);
            auto rig = skeleton(display());
            auto clip = sampleClip(rig, scene.motion);
            const auto pose = posePreview ? *posePreview
                                          : playbackPose(rig, clip, scene.motion.frame, motionFraction);
            if (pressRig(pane, rig, pose) || ikMode) return;
            auto nearest = 14.;
            int hit = -1;
            for (int i = 0; i < JointCount; i++) {
                auto a = pane.vp.map(pose.skin[i].map(rig[i]));
                QPointF point(pane.rect.center().x() + a.x() * pane.rect.width() / 2,
                              pane.rect.center().y() - a.y() * pane.rect.height() / 2);
                double distance = QLineF(last, point).length();
                if (distance < nearest) {
                    hit = i;
                    nearest = distance;
                }
            }
            if (hit >= 0) {
                selectedBone = hit;
                changed();
            }
        }
        return;
    }
    if (strandsMode && e->button() == Qt::LeftButton) {
        pressGuide(last);
        return;
    }
    if (drawing && e->button() == Qt::RightButton) {
        if (!corners.empty())
            corners.removeLast();
        refresh(false);
        return;
    }
    if (drawing && e->button() == Qt::LeftButton) {
        placeCorner(last);
        return;
    }
    if (sculptMode && e->button() == Qt::LeftButton && !(e->modifiers() & Qt::AltModifier)) {
        cursorVisible = true;
        startStroke(e->modifiers());
        refresh(false);
        return;
    }
    if (e->button() == Qt::LeftButton)
        pick(last, e->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier));
}
// A quick second click on the corner counts as another click.
void View::mouseDoubleClickEvent(QMouseEvent *e) {
    if (e->button() == Qt::LeftButton && tool.isEmpty() && pressCompass(e->position()))
        return;
    QVulkanWindow::mouseDoubleClickEvent(e);
}
void View::mouseMoveEvent(QMouseEvent *e) {
    auto pos = e->position(), delta = pos - last;
    last = pos;
    if (dragCompass(pos, delta))
        return;
    if (compass && !e->buttons() && tool.isEmpty())
        hoverCompass(pos);
    if (rigDrag) return moveRig(pos);
    if (tool == "Tinta") {
        if ((pos - sample).manhattanLength() >= 5)
            inkSample(pos);
        return;
    }
    if (dragKnot >= 0) {
        dragGuide(pos);
        return;
    }
    if (sculptMode || drawing) {
        cursorVisible = true;
        refresh(false);
    }
    if (stroke) {
        continueStroke(pos);
        return;
    }
    if (!tool.isEmpty()) {
        auto p = at(start);
        auto diff = pos - start;
        V move = (p.right * diff.x() - p.up * diff.y()) * p.pixel;
        V dir = V::crossProduct(p.right, p.up);
        V scale(1, 1, 1);
        float amount = diff.x() - diff.y();
        if (axis >= 0) {
            dir = {};
            dir[axis] = 1;
            move = dir * (amount * p.pixel);
        }
        if (tool == "S")
            scale += (axis < 0 ? V(1, 1, 1) : dir) * (std::exp(qBound(-5., amount * .006, 5.)) - 1);
        V turn = tool == "R" ? dir * (amount * .5) : V();
        if (tool != "G")
            move = {};
        scene = base;
        if (scene.edit) {
            auto local = scene.active().transform.matrix().inverted().mapVector(move);
            try {
                auto result = execute(scene, {{"command", "mesh.transform"},
                                              {"offset", arr(local)},
                                              {"rotation", arr(turn)},
                                              {"scale", arr(scale)}});
                missing.clear();
                for (auto j : result["unmatched"].toArray())
                    missing.insert(j.toInt());
            } catch (std::exception &e) {
                finish(false);
                info(e.what());
                return;
            }
        } else if (objectMode && selectedPieces.size() > 1 && selectedPieces.contains(scene.active().name)) {
            try {
                execute(scene, {{"command", "object.transform"}, {"objects", A::fromStringList(selectedPieces.values())},
                                {"offset", arr(move)}, {"rotation", arr(turn)}, {"scale", arr(scale)}});
            } catch (const std::exception &e) {
                finish(false);
                info(e.what());
                return;
            }
        } else {
            auto &t = scene.active().transform;
            t.position += move;
            t.rotation += turn;
            t.scale *= scale;
        }
        refresh();
        return;
    }
    if (e->buttons() & Qt::MiddleButton) {
        auto &c = limb().active ? limb().camera : scene.cam;
        auto p = at(pos);
        if (limb().active && limb().quad) {
            focusLimb(limb().names().indexOf(p.side));
            changed();
        }
        if (e->modifiers() & Qt::ShiftModifier)
            c.target -= (p.right * delta.x() - p.up * delta.y()) * p.pixel;
        else {
            orbit(delta);
        }
        refresh(false);
    }
}
void View::wheelEvent(QWheelEvent *e) {
    if (!tool.isEmpty())
        return;
    auto &h = limb().active ? limb().camera.span : scene.cam.span;
    h = qBound(.001f, float(h * std::pow(.85, e->angleDelta().y() / 120.)), 10000.f);
    refresh(false);
}
void View::keyPressEvent(QKeyEvent *e) {
    int k = e->key();
    if (!tool.isEmpty()) {
        if (k == Qt::Key_Escape)
            finish(false);
        else if (k == Qt::Key_Return || k == Qt::Key_Enter)
            finish(true);
        else if (k >= Qt::Key_X && k <= Qt::Key_Z) {
            axis = k - Qt::Key_X;
            refresh(false);
        }
        return;
    }
    if ((k == Qt::Key_M && !e->modifiers()) || (motionMode && k == Qt::Key_Escape)) {
        setMotion(!motionMode);
        return;
    }
    if (motionMode && k == Qt::Key_Space && togglePlay) {
        if (!e->isAutoRepeat())
            togglePlay();
        return;
    }
    if ((k == Qt::Key_C && !e->modifiers()) || (celestialMode && k == Qt::Key_Escape)) {
        setCelestial(!celestialMode);
        return;
    }
    if ((k == Qt::Key_V && !e->modifiers()) || (atelierMode && k == Qt::Key_Escape)) {
        setAtelier(!atelierMode);
        return;
    }
    if ((k == Qt::Key_H && !e->modifiers()) || (strandsMode && k == Qt::Key_Escape)) {
        setStrands(!strandsMode);
        return;
    }
    if ((k == Qt::Key_I && !e->modifiers()) || (identityMode && k == Qt::Key_Escape)) {
        setIdentity(!identityMode);
        return;
    }
    if (k == Qt::Key_A && !e->modifiers()) {
        setAnatomy(!anatomyMode);
        return;
    }
    if (anatomyMode && k == Qt::Key_Escape) {
        setAnatomy(false);
        return;
    }
    if (k == Qt::Key_T && !e->modifiers()) {
        setTopology(!topologyMode);
        return;
    }
    if (topologyMode && k == Qt::Key_Escape) {
        if (!corners.empty()) {
            corners = {};
            refresh(false);
        } else
            setTopology(drawing);
        return;
    }
    if (drawing && k == Qt::Key_Backspace) {
        if (!corners.empty())
            corners.removeLast();
        refresh(false);
        return;
    }
    if (k == Qt::Key_B && !e->modifiers()) {
        setSculpt(!sculptMode);
        return;
    }
    if (sculptMode && k == Qt::Key_Escape) {
        setSculpt(false);
        return;
    }
    if (sculptMode && (k == Qt::Key_BracketLeft || k == Qt::Key_BracketRight)) {
        radius = qBound(4, radius + (k == Qt::Key_BracketLeft ? -5 : 5), 250);
        changed();
        return;
    }
    if (e->modifiers() & Qt::KeypadModifier) {
        QString side;
        if (k == Qt::Key_1)
            side = e->modifiers() & Qt::ControlModifier ? "back" : "front";
        if (k == Qt::Key_3)
            side = !limb().active && (e->modifiers() & Qt::ControlModifier) ? "sideRight" : "side";
        if (k == Qt::Key_7)
            side = "top";
        if (limb().active) {
            const auto &fixed =
                limb().reach ? limb().names() : QStringList{"front", "back", "side", "top"};
            if (fixed.contains(side))
                focusLimb(fixed.indexOf(side));
            if (k == Qt::Key_Period || k == Qt::Key_Comma)
                focusLimb(limb().angle);
            changed();
            return;
        }
        if (!side.isEmpty()) {
            execute(scene, {{"command", "camera.set"}, {"view", side}});
            if (portraitReferences())
                changed();
        }
        if (k == Qt::Key_5)
            scene.cam.ortho = !scene.cam.ortho;
        if (k == Qt::Key_Period || k == Qt::Key_Comma)
            scene.frame(true);
        refresh(false);
        return;
    }
    if (k == Qt::Key_Tab && e->modifiers() == Qt::ControlModifier && !e->isAutoRepeat() &&
        scene.selection.object >= 0) {
        motionMode = celestialMode = atelierMode = strandsMode = identityMode = anatomyMode =
            topologyMode = drawing = false;
        corners = {};
        sculptMode = false;
        scene.edit = !scene.edit;
        changed();
    }
    if (e->modifiers() & Qt::ControlModifier)
        return;
    if (k == Qt::Key_G || k == Qt::Key_S || k == Qt::Key_R)
        begin(QString(QChar(k)));
}
} // namespace deylam
