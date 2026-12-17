#include "atlas.h"
#include "motion.h"
#include "anatomy.h"
#include "intelligence.h"
#include <QDir>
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
    for (int i = 0; i < atlasFolders.size(); ++i) {
        auto sheet = loadImage(atlasFolders[i] + "/Lamina.png");
        if (std::max(sheet.width(), sheet.height()) > 1600)
            sheet = sheet.scaled(1600, 1600, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        refs[atlasKey(i + 1)].image = sheet;
    }
    auto views = plateNames;
    views << "top";
    for (int i = 0; i < views.size(); i++) {
        Reference r;
        r.image = loadImage(atlasFolders.first() + QString("/Vista-0%1.png").arg(i + 1));
        refs["body_" + views[i]] = r;
    }
    s.refs = refs;
    s.atlas = {};
    return {{"zones", atlasFolders.size()}, {"views", views.size()}};
}

J calibrate(Scene &s, const J &j) {
    int cm = j.value("height").toInt(-1);
    double opacity = j.value("opacity").toDouble(j.contains("opacity") ? -1 : .35);
    require(cm >= 130 && cm <= 220 && opacity >= 0 && opacity <= 1,
            "Estatura u opacidad fuera de rango");
    require(s.refs.contains(atlasKey(1)) && s.refs.contains("body_top"), "Importa primero las láminas");
    auto analysis = intelligenceCommand(s, {{"command", "intelligence.analyze"},
                                            {"body", true},
                                            {"profile", j.value("profile").toString("male")}});
    auto refs = s.refs;
    QMap<QString, Silhouette> plates;
    const float h = cm * .01f;
    for (auto key : plateNames) {
        auto &r = refs["body_" + key];
        auto p = silhouette(r.image);
        r.anchor = {0, h * .5f, 0};
        r.height = h * r.image.height() / p.bounds.height();
        r.x = (.5 - p.center) * r.image.width() / r.image.height();
        r.y = .5 - (p.bounds.top() + p.bounds.height() * .5) / r.image.height();
        r.scale = 1;
        r.opacity = opacity;
        plates[key] = p;
    }
    auto f = plates["front"];
    double spanCm = double(f.bounds.width()) * cm / f.bounds.height();
    auto &top = refs["body_top"];
    QRectF box;
    overheadMask(top.image, nullptr, &box);
    top.anchor = {0, h * .5f, 0};
    top.height = .01 * spanCm * top.image.height() / (top.image.width() * box.width());
    top.x = (.5 - box.center().x()) * top.image.width() / top.image.height();
    top.y = .5 - box.center().y();
    top.scale = 1;
    top.opacity = opacity;
    A sections;
    for (double t : {.25, .34, .42, .65, .92}) {
        auto width = [&](QString k) { return qRound(10 * cm * plates[k].width(t)) * .1; };
        sections << J{
            {"level", t}, {"front", width("front")}, {"depth", width("side")}, {"back", width("back")}};
    }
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
    throw std::runtime_error("Comando de atlas desconocido");
}
} // namespace deylam
