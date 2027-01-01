#include "references/atlas.h"
#include "modeling/topology.h"
#include "anatomy/master.h"
#include "animation/motion.h"
#include "anatomy/anatomy.h"
#include "references/intelligence.h"
#include <QDir>
#include <QPainter>
namespace deylam {
const QStringList atlasFolders{"01_Cuerpo_completo",
                               "02_Cabeza",
                               "03_Rostro",
                               "04_Orejas",
                               "05_Cuello",
                               "06_Claviculas",
                               "07_Hombros",
                               "08_Axilas",
                               "09_Pecho",
                               "10_Espalda",
                               "11_Abdomen",
                               "12_Cintura",
                               "13_Brazos",
                               "14_Codos",
                               "15_Antebrazos",
                               "16_Munecas",
                               "17_Manos",
                               "18_Dedos_de_las_manos",
                               "19_Pelvis",
                               "20_Caderas",
                               "21_Gluteos",
                               "22_Ingle",
                               "23_Piernas_completas",
                               "24_Muslos",
                               "25_Rodillas",
                               "26_Pantorrillas",
                               "27_Espinillas",
                               "28_Tobillos",
                               "29_Talones",
                               "30_Pies",
                               "31_Dedos_de_los_pies"};
const QStringList atlasLabels{"Cuerpo completo",
                              "Cabeza",
                              "Rostro",
                              "Orejas",
                              "Cuello",
                              "Clavículas",
                              "Hombros",
                              "Axilas",
                              "Pecho",
                              "Espalda",
                              "Abdomen",
                              "Cintura",
                              "Brazos",
                              "Codos",
                              "Antebrazos",
                              "Muñecas",
                              "Manos",
                              "Dedos de las manos",
                              "Pelvis",
                              "Caderas",
                              "Glúteos",
                              "Pliegue inguinal",
                              "Piernas completas",
                              "Muslos",
                              "Rodillas",
                              "Pantorrillas",
                              "Espinillas",
                              "Tobillos",
                              "Talones",
                              "Pies",
                              "Dedos de los pies"};
QString atlasKey(int zone) {
    require(zone >= 1 && zone <= atlasFolders.size(), "Zona de anatomía desconocida");
    return QString("atlas_%1").arg(zone, 2, 10, QChar('0'));
}
namespace {
QString namedView(int zone, int view) {
    return atlasFolders.at(zone - 1) + "/" + bodyViewFiles.at(view - 1) + ".png";
}
} // namespace
QString atlasViewFile(const QString &root, int zone, int view) {
    require(zone >= 1 && zone <= atlasFolders.size() && view >= 1 && view <= bodyViewFiles.size(),
            "Vista de anatomía desconocida");
    const QDir dir(root);
    const auto numbered = atlasFolders.at(zone - 1) + QString("/Vista-0%1.png").arg(view);
    const auto named = namedView(zone, view);
    return !dir.exists(numbered) && dir.exists(named) ? named : numbered;
}
namespace {
// Four columns by two rows, using the first view's corner as background.
QImage composeSheet(const QList<QImage> &views) {
    constexpr int cell = 400;
    QImage sheet(4 * cell, 2 * cell, QImage::Format_ARGB32_Premultiplied);
    sheet.fill(views.first().pixelColor(0, 0));
    QPainter painter(&sheet);
    for (int i = 0; i < views.size(); ++i) {
        const auto view = views.at(i).scaled(cell, cell, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        painter.drawImage(i % 4 * cell + (cell - view.width()) / 2,
                          i / 4 * cell + (cell - view.height()) / 2, view);
    }
    painter.end();
    return sheet;
}
J importAtlas(Scene &s, const J &j) {
    const QDir dir(j["path"].toString());
    require(!j["path"].toString().isEmpty() && dir.exists(), "Selecciona la carpeta referencia");
    auto refs = s.refs;
    auto loadImage = [&](QString name) {
        try {
            return readPlate(dir.filePath(name));
        } catch (const std::exception &e) {
            throw std::runtime_error((name + " · " + e.what()).toStdString());
        }
    };
    A guides;
    for (int i = 0; i < atlasFolders.size(); ++i) {
        const auto file = atlasFolders[i] + "/Lamina.png";
        QImage sheet;
        if (!dir.exists(file) && dir.exists(namedView(i + 1, 1))) {
            QList<QImage> cells;
            for (int view = 1; view <= bodyViewFiles.size(); ++view)
                cells << loadImage(namedView(i + 1, view));
            sheet = composeSheet(cells);
            guides.append(i + 1);
        } else {
            sheet = loadImage(file);
        }
        if (std::max(sheet.width(), sheet.height()) > 1600)
            sheet = sheet.scaled(1600, 1600, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        refs[atlasKey(i + 1)].image = sheet;
    }
    auto views = plateNames;
    views << "top";
    for (int i = 0; i < views.size(); i++) {
        Reference r;
        r.image = loadImage(atlasViewFile(dir.path(), 1, i + 1));
        refs["body_" + views[i]] = r;
    }
    s.refs = refs;
    auto loops = s.atlas.value("loops");
    s.atlas = {};
    if (!s.meshes.empty() && loops.isObject())
        s.atlas["loops"] = loops;
    // Composed sheets do not follow the framing that fitAtlasRegion measures.
    if (!guides.isEmpty())
        s.atlas["guides"] = guides;
    return {{"zones", atlasFolders.size()}, {"views", views.size()}, {"guides", guides.size()}};
}

J calibrate(Scene &s, const J &j) {
    int cm = j.value("height").toInt(-1);
    double opacity = j.value("opacity").toDouble(j.contains("opacity") ? -1 : .35);
    require(cm >= 130 && cm <= 220 && opacity >= 0 && opacity <= 1,
            "Estatura u opacidad fuera de rango");
    require(s.refs.contains(atlasKey(1)) && s.refs.contains("body_top"), "Importa primero las láminas");
    auto profile = j.value("profile").toString("male");
    require(profile == "male" || profile == "female", "Perfil desconocido");
    J analysis{{"profile", profile}}, views;
    for (QString key : {"loops", "guides"})
        if (s.atlas.contains(key))
            analysis[key] = s.atlas[key];
    auto refs = s.refs;
    QMap<QString, Silhouette> plates;
    const float h = cm * .01f;
    for (auto key : plateNames) {
        auto &r = refs["body_" + key];
        auto p = silhouette(r.image);
        standPlate(r, p, h);
        r.opacity = opacity;
        views[key] = J{{"bounds", A{p.bounds.x(), p.bounds.y(), p.bounds.width(), p.bounds.height()}},
                       {"neck", p.neck},
                       {"gap", p.gap}};
        plates[key] = p;
    }
    auto f = plates["front"];
    double spanCm = double(f.bounds.width()) * cm / f.bounds.height();
    auto &top = refs["body_top"];
    layPlate(top, .01 * spanCm, h);
    top.opacity = opacity;
    double disagreement = 0;
    A sections;
    for (double t : {.25, .34, .42, .65, .92}) {
        auto width = [&](QString k) { return qRound(10 * cm * plates[k].width(t)) * .1; };
        double front = width("front"), back = width("back");
        disagreement = std::max(disagreement, std::abs(front - back) / std::max(front, back));
        sections << J{
            {"level", t}, {"front", width("front")}, {"depth", width("side")}, {"back", width("back")}};
    }
    A warnings;
    if (disagreement > .1)
        warnings.append("El ancho de frente y espalda difiere más de un 10 % en alguna sección.");
    if (!f.gap)
        warnings.append("No se distingue la entrepierna. Revisa el marcador manualmente.");
    analysis["views"] = views;
    analysis["warnings"] = warnings;
    analysis["disagreement"] = qRound(disagreement * 100);
    analysis["height"] = cm;
    analysis["spanCm"] = spanCm;
    analysis["sectionsCm"] = sections;
    s.refs = refs;
    s.atlas = analysis;
    return analysis;
}

J landmarks(Scene &s, const J &j) {
    auto data = s.atlas;
    int cm = data["height"].toInt();
    require(cm >= 130 && cm <= 220, "Calibra primero la estatura");
    auto front = silhouette(s.refs.value("body_front").image);
    auto side = silhouette(s.refs.value("body_side").image);
    // Infer the top and bottom of the arm band in a spread-arm plate.
    int first = -1, last = -1;
    for (int i = 140; i <= 240; i += 2)
        if (front.width(i * .001) > .5) {
            if (first < 0)
                first = i;
            last = i;
        }
    double gap = std::clamp(front.gap ? front.gap : .50, .44, .56);
    double shoulder = first < 0 ? .19 : std::clamp(.0005 * (first + last), .166, .207);
    J levels{{"chin", std::clamp(front.neck + .019, .115, .15)},
             {"shoulder", shoulder},
             {"chest", .254},
             {"waist", .34},
             {"hip", gap - .046},
             {"crotch", gap},
             {"knee", gap + .45 * (1 - gap)},
             {"ankle", .935}};
    if (data["levels"].isObject())
        levels = data["levels"].toObject();
    require(!j.contains("levels") || j["levels"].isObject(), "Se esperaba un mapa de alturas");
    for (auto [key, value] : j["levels"].toObject().asKeyValueRange()) {
        require(atlasLevels.contains(key.toString()), "Marcador desconocido");
        levels[key.toString()] = value;
    }
    double prev = 0;
    for (auto key : atlasLevels) {
        double t = levels[key].toDouble(-1);
        require(t > prev + .012 && t < .98, "Orden incorrecto en " + key);
        prev = t;
    }
    auto level = [&](QString key) { return levels[key].toDouble(); };
    double chin = level("chin"), hip = level("hip"), chest = level("chest"), waist = level("waist");
    require(chin >= 1. / 9 && chin <= 1. / 6 && level("crotch") >= .44 && level("crotch") <= .56,
            "Cabeza o piernas fuera del rango de la base");
    // In a T pose the silhouette at the shoulder spans both hands. Estimate
    // breadth from the rib cage below the axilla instead of fitting to the arms.
    double width = front.width(chest);
    require(width < .36, "Baja la guía del pecho por debajo de las axilas");
    double breadth = front.width(level("shoulder"));
    if (breadth > .36)
        breadth = width * 1.14;
    Measurements inputs{chin + .015,        level("crotch"),  breadth,           width,
                        front.width(waist), front.width(hip), side.width(chest), side.width(waist),
                        side.width(hip)};
    auto params = estimateBody(data["profile"] == "female", inputs);
    params["height"] = cm;
    params["heads"] = 1 / chin;
    params["legs"] = std::clamp(100 * (1 - level("crotch")), 44., 56.);
    params["arms"] = std::clamp(100 * (data["spanCm"].toDouble() / cm - breadth) / .8, 85., 115.);
    checkProportions(params);
    data["levels"] = levels;
    data["proportions"] = params;
    data.remove("joints");
    data.remove("volumes");
    s.atlas = data;
    return {{"levels", levels}, {"proportions", params}};
}

J planSkeleton(Scene &s) {
    const auto levels = s.atlas["levels"].toObject();
    checkProportions(s.atlas["proportions"].toObject());
    float h = s.atlas["height"].toInt() * .01f;
    require(h >= 1.29f && h <= 2.21f, "Revisa la estatura");
    auto front = silhouette(s.refs.value("body_front").image);
    auto side = silhouette(s.refs.value("body_side").image);
    auto t = [&](QString key) {
        double v = levels[key].toDouble();
        require(v > 0 && v < 1, "Revisa los puntos anatómicos");
        return v;
    };
    J joints;
    auto place = [&](int id, double x, double level) {
        int y = side.bounds.top() + qRound((side.bounds.height() - 1) * level);
        auto [a, b] = side.spans.at(std::clamp(y, 0, int(side.spans.size() - 1)));
        double center = side.center * s.refs.value("body_side").image.width();
        double z = (center - (a + b + 1) * .5) / side.bounds.height();
        joints[boneNames[id]] = arr(h * V(x, 1 - level, std::clamp(z, -.04, .04)));
    };
    place(Hips, 0, (t("hip") + t("crotch")) * .5);
    place(Spine, 0, t("waist"));
    place(Chest, 0, t("chest"));
    place(Neck, 0, .5 * (t("chin") + t("shoulder")));
    place(Head, 0, t("chin"));
    double shoulder = std::clamp(front.width(t("chest")) * .515, .078, .117);
    double span = s.atlas["spanCm"].toDouble() / (200 * h);
    require(span > .34 && span < .61, "Usa un frente con los brazos en T");
    for (int sign : {1, -1}) {
        int arm = sign > 0 ? ArmL : ArmR, leg = sign > 0 ? ThighL : ThighR;
        place(sign > 0 ? ClavicleL : ClavicleR, sign * .014, t("shoulder"));
        place(arm, sign * shoulder, t("shoulder"));
        place(arm + 1, sign * std::lerp(shoulder, span, .427), t("shoulder"));
        place(arm + 2, sign * std::lerp(shoulder, span, .758), t("shoulder"));
        place(leg, sign * front.width(t("hip")) * .26, t("crotch"));
        for (int k : {1, 2}) {
            double level = t(k == 1 ? "knee" : "ankle");
            place(leg + k, sign * std::clamp(front.width(level) * (k == 1 ? .351 : .386), .034, .087),
                  level);
        }
    }
    s.atlas["joints"] = joints;
    s.atlas.remove("volumes");
    return {{"joints", joints}, {"unit", "m"}};
}

J volumes(Scene &s, const J &j) {
    auto joints = s.atlas["joints"].toObject();
    require(joints.size() == 19, "Proyecta primero el esqueleto");
    double h = s.atlas["height"].toDouble() * .01;
    double gain = j.contains("muscle") ? j["muscle"].toDouble(-1) * .01 : 1;
    require(h >= 1.29 && h <= 2.21 && gain >= .85 && gain <= 1.15,
            "Musculatura fuera del rango 85–115 %");
    QImage mask;
    auto img = s.refs.value("body_front").image;
    auto f = silhouette(img, &mask), p = silhouette(s.refs.value("body_side").image);
    double scale = double(mask.height()) / img.height();
    auto joint = [&](int i) {
        auto pos = vec(joints[boneNames[i]]);
        require(pos.length() < 2 * h, "Pivote inválido");
        return pos;
    };
    // Measure perpendicular to each segment. Use the connected span through
    // the pivot line, so the other leg cannot inflate a thigh measurement.
    auto diameter = [&](V center, bool arm) {
        int x = qRound((f.center * img.width() + f.bounds.height() * center.x() / h) * scale);
        int y = qRound((f.bounds.top() + f.bounds.height() * (1 - center.y() / h)) * scale);
        auto inside = [&](int d) {
            int u = x + (arm ? 0 : d), v = y + (arm ? d : 0);
            return mask.valid(u, v) && mask.constScanLine(v)[u] != 0;
        };
        int count = 0;
        if (inside(0)) {
            for (int d = 0; inside(d); d++)
                count++;
            for (int d = -1; inside(d); d--)
                count++;
        }
        return count / (scale * f.bounds.height());
    };
    J result;
    for (int id : {Spine, Chest, ElbowL, HandL, KneeL, FootL, ElbowR, HandR, KneeR, FootR}) {
        auto a = joint(parentJoint[id]), b = joint(id);
        bool arm = id == ElbowL || id == HandL || id == ElbowR || id == HandR;
        bool torso = id == Spine || id == Chest;
        auto mid = a * .55f + b * .45f;
        double t = std::clamp(1 - mid.y() / h, .05, .95);
        double w = diameter(mid, arm);
        double maxWidth = arm ? .085 : torso ? .31 : .115;
        require(w > .009 && w < maxWidth, "Revisa la sección de " + boneNames[id] + " y los marcadores");
        double depth = arm ? w : p.width(t);
        require(depth > .01 && depth < .4, "Revisa el perfil de " + boneNames[id]);
        result[boneNames[id]] = J{{"width", w * h * gain},
                                  {"depth", depth * h * gain},
                                  {"length", (a - b).length()},
                                  {"jointWidth", h * diameter(b, arm)},
                                  {"level", t}};
    }
    s.atlas["volumes"] = result;
    return {{"volumes", result}, {"unit", "m"}};
}

void fitCapsules(Scene &s) {
    auto rig = skeleton(s);
    const auto data = s.atlas["volumes"].toObject(), joints = s.atlas["joints"].toObject();
    const float height = s.anatomy.params["height"].toDouble() * .01;
    const Mesh &body = s.meshes.first();
    Mesh target = body;
    for (int id : {Spine, Chest, ElbowL, HandL, KneeL, FootL, ElbowR, HandR, KneeR, FootR}) {
        auto section = data[boneNames[id]].toObject();
        const float width = section["width"].toDouble(), depth = section["depth"].toDouble();
        require(width > 0 && depth > 0 && width < height && depth < height,
                "Sección de volumen incompleta");
        V a = rig[parentJoint[id]], axis = rig[id] - a;
        V across = V::crossProduct(axis, V(0, 0, 1)).normalized();
        V forward = V::crossProduct(across, axis.normalized());
        bool torso = id == Spine || id == Chest;
        float radius = height * (torso ? .15f : .074f);
        auto local = [&](V p) {
            auto t = V::dotProduct(p - a, axis) / axis.lengthSquared();
            V delta = p - a - axis * t;
            return V(V::dotProduct(delta, across), V::dotProduct(delta, forward), t);
        };
        // Measure both transverse diameters in the rest frame, then taper
        // radial displacements to zero at the joint, keeping its pivot fixed.
        float x0 = radius, x1 = -radius, z0 = radius, z1 = -radius;
        for (auto p : body.points) {
            V q = local(p);
            if (std::abs(q.z() - .45f) > .095f || std::hypot(q.x(), q.y()) > radius)
                continue;
            x0 = std::min(x0, q.x());
            x1 = std::max(x1, q.x());
            z0 = std::min(z0, q.y());
            z1 = std::max(z1, q.y());
        }
        require(x1 > x0 && z1 > z0, "Falta una sección en la malla");
        float dx = std::clamp(width / (x1 - x0) - 1, -.16f, .12f);
        float dz = std::clamp(depth / (z1 - z0) - 1, -.16f, .12f);
        for (int i = 0; i < body.points.size(); i++) {
            V q = local(body.points[i]);
            if (q.z() <= 0 || q.z() >= 1)
                continue;
            float fade = std::clamp(4 * (1 - std::hypot(q.x(), q.y()) / radius), 0.f, 1.f);
            float w = 4 * q.z() * (1 - q.z());
            target.points[i] += (across * (dx * q.x()) + forward * (dz * q.y())) * (fade * w * w);
        }
    }
    for (int knee : {KneeL, KneeR}) {
        float dy = std::clamp(vec(joints[boneNames[knee]]).y() - rig[knee].y(), -.019f * height,
                              .019f * height);
        for (auto &p : target.points) {
            if (p.x() * rig[knee].x() < 0)
                continue;
            float u = std::abs(p.y() - rig[knee].y()) / (height * .176f);
            if (u < 1)
                p[1] += dy * (1 - u * u) * (1 - u * u);
        }
    }
    applyBodyStroke(s, body, target);
}
J buildBase(Scene &s, const J &j) {
    require(s.meshes.empty() && s.motion.clip.isEmpty(),
            "La base necesita una escena vacía. Conserva el modelo actual.");
    require(s.atlas["volumes"].toObject().size() == 10, "Calcula los volúmenes antes de crear la base");
    Scene next = s;
    auto params = s.atlas["proportions"].toObject();
    checkProportions(params);
    anatomyCommand(next, {{"command", "anatomy.create"}, {"profile", s.atlas["profile"]}});
    anatomyCommand(next, {{"command", "anatomy.set"}, {"values", params}});
    fitCapsules(next);
    execute(next, {{"command", "motion.create"}, {"clip", "rest"}});
    next.motion.physics = false;
    next.motion.rig.autoFit = true;
    next.motion.rig.adaptiveFeet = true;
    auto rig = skeleton(next);
    for (int arm : {ArmL, ArmR}) {
        V direction = rig[arm + 1] - rig[arm];
        float angle = qRadiansToDegrees(std::atan2(-direction.y(), std::abs(direction.x())));
        next.motion.keys[arm][0] = V(0, 0, arm == ArmL ? angle : -angle);
    }
    // Standard plates are painted over Motion independently of body overlays.
    // Keep the images for editing, but show the actual mesh during playback.
    for (QString view : {"front", "side", "back", "top"})
        if (next.refs.contains(view))
            next.refs[view].opacity = 0;
    next.frame();
    require(!j.contains("fit") || j["fit"].isBool(), "fit debe ser booleano");
    auto report = j["fit"].toBool() ? refineSilhouette(next, {{"body", true},
                                                              {"motion", true},
                                                              {"top", true},
                                                              {"iterations", 5},
                                                              {"strength", 70}})["after"]
                                          .toObject()
                                    : compareBody(next, true).report;
    s = std::move(next);
    return report;
}

J tuneTopology(Scene &s, const J &j) {
    require(motionReady(s) && s.meshes.size() == 1 && !s.anatomy.detailLevel &&
                s.atlas.contains("volumes"),
            "Usa la base del atlas en nivel cero, antes de añadir detalles");
    auto region = j.value("region").toString("all");
    require(region == "all" || region == "knees" || region == "elbows", "Elige rodillas o codos");
    int strength = j.contains("strength") ? j["strength"].toInt() : 65;
    require(strength >= 1 && strength <= 100, "Intensidad de 1 a 100");
    auto done = s.atlas["loops"].toObject();
    const auto &body = s.meshes.first();
    auto stats = topologyStats(body);
    require(body.faces == bodyMaster(s.anatomy.profile == "female").faces && stats["boundary"] == 0 &&
                stats["nonManifold"] == 0 && stats["orientation"] == 0,
            "Se necesita la jaula nativa cerrada");
    const auto rig = skeleton(s);
    Mesh out = body;
    J moved;
    const auto &patches = bodyPatches();
    require(patches.size() * 4 == body.faces.size(), "Distribución de anillos desconocida");
    for (QString key : {"elbows", "knees"}) {
        if ((region != "all" && key != region) || done.contains(key))
            continue;
        const bool arm = key == "elbows";
        QSet<int> ring;
        for (int k = 0; k < patches.size(); ++k) {
            auto patch = patches[k];
            if (patch.zone != (arm ? Zone::Arm : Zone::Leg) || patch.row < 5 || patch.row > 12 ||
                patch.digit >= 0)
                continue;
            for (int face = 4 * k; face < 4 * k + 4; ++face)
                for (int id : body.faces[face])
                    ring.insert(id);
        }
        int count = 0;
        // Slide only along the tangent plane. Compress ring spacing at the hinge
        // with a compact falloff; preserve face order, skin indices and end rings.
        for (int id : ring) {
            V p = body.points[id];
            int joint = arm ? (p.x() > 0 ? ElbowL : ElbowR) : (p.x() > 0 ? KneeL : KneeR);
            V axis = (rig[joint + 1] - rig[joint - 1]).normalized();
            float span = .27f * std::min((rig[joint] - rig[joint - 1]).length(),
                                         (rig[joint + 1] - rig[joint]).length());
            float distance = V::dotProduct(p - rig[joint], axis);
            if (std::abs(distance) >= span)
                continue;
            float falloff = 1 - distance * distance / (span * span);
            V n = body.normals.at(id);
            V tangent = axis - n * V::dotProduct(axis, n);
            out.points[id] -= tangent * (.0024f * strength * distance * falloff * falloff);
            ++count;
        }
        require(count > 0, "No se localizaron anillos de flexión");
        moved[key] = count;
        done[key] = strength;
    }
    require(!moved.empty(), "Los anillos elegidos ya se ajustaron. Deshaz para cambiar la intensidad.");
    applyBodyStroke(s, body, out);
    s.atlas["loops"] = done;
    return {{"moved", moved}, {"topology", stats}};
}
} // namespace
J atlasCommand(Scene &s, const J &j) {
    const auto cmd = j["command"].toString();
    if (cmd == "atlas.import")
        return importAtlas(s, j);
    if (cmd == "atlas.calibrate")
        return calibrate(s, j);
    if (cmd == "atlas.landmarks")
        return landmarks(s, j);
    if (cmd == "atlas.skeleton")
        return planSkeleton(s);
    if (cmd == "atlas.volumes")
        return volumes(s, j);
    if (cmd == "atlas.build")
        return buildBase(s, j);
    if (cmd == "atlas.fitRegion")
        return fitAtlasRegion(s, j);
    if (cmd == "atlas.topology")
        return tuneTopology(s, j);
    return atlasMotion(s, j);
}
} // namespace deylam
