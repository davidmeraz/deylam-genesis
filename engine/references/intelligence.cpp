#include "references/intelligence.h"
#include "appearance/identity.h"
#include "animation/motion.h"
#include <QDir>
namespace deylam {
void standPlate(Reference &r, const Silhouette &p, float height) {
    r.anchor = {0, height / 2, 0};
    r.height = height * r.image.height() / p.bounds.height();
    r.scale = 1;
    r.x = (.5 - p.center) * r.image.width() / r.image.height();
    r.y = .5 - (p.bounds.top() + .5 * p.bounds.height()) / r.image.height();
}
void layPlate(Reference &r, double span, float height) {
    QRectF box;
    overheadMask(r.image, nullptr, &box);
    r.anchor = {0, height / 2, 0};
    r.height = span * r.image.height() / (r.image.width() * box.width());
    r.scale = 1;
    r.x = (.5 - box.center().x()) * r.image.width() / r.image.height();
    r.y = .5 - box.center().y();
}
// A numbered name wins over a short one.
QMap<QString, QString> folderViews(const QString &path) {
    const QDir dir(path);
    require(!path.isEmpty() && dir.exists(), "Selecciona la carpeta de las vistas");
    const QMap<QString, QStringList> aliases{{"front", {"frente", "front", "front_ortho"}},
                                             {"side", {"perfil", "side", "side_ortho"}},
                                             {"back", {"atras", "atrás", "espalda", "back", "back_ortho"}},
                                             {"top", {"arriba", "top", "top_ortho"}}};
    const auto files = dir.entryInfoList(QDir::Files | QDir::Readable, QDir::Name);
    QMap<QString, QString> found;
    for (int i = 0; i < bodyViews.size(); ++i) {
        const auto &view = bodyViews[i];
        for (const auto &name : QStringList{bodyViewFiles[i].toLower()} + aliases.value(view)) {
            for (const auto &file : files)
                if (!found.contains(view) && file.completeBaseName().toLower() == name &&
                    QStringList{"png", "jpg", "jpeg"}.contains(file.suffix().toLower()))
                    found[view] = file.absoluteFilePath();
        }
        require(found.contains(view) || !plateNames.contains(view),
                QString("Falta %1.png en la carpeta").arg(bodyViewFiles[i]));
    }
    return found;
}
namespace {
// Fit a complete set to the body. An optional drawing without a clear figure
// keeps its default placement.
void placeViews(QMap<QString, Reference> &refs, const QString &prefix, float height) {
    double span = 0;
    for (const auto &view : bodyViews) {
        auto it = refs.find(prefix + view);
        if (it == refs.end())
            continue;
        try {
            if (view == "top" || view == "bottom") {
                layPlate(*it, span, height);
                continue;
            }
            auto figure = silhouette(it->image);
            standPlate(*it, figure, height);
            if (view == "front")
                span = double(figure.bounds.width()) * height / figure.bounds.height();
        } catch (const std::exception &e) {
            require(!plateNames.contains(view), view + ": " + QString::fromUtf8(e.what()));
        }
    }
}
struct Study {
    QMap<QString, Silhouette> plates;
    J report;
};
Study analyze(const Scene &s, QString profile, QString prefix) {
    Study study;
    J views;
    for (const auto &name : plateNames) {
        auto it = s.refs.constFind(prefix + name);
        require(it != s.refs.cend(), "Falta la vista " + name);
        try {
            auto p = silhouette(it->image);
            study.plates.insert(name, p);
            views[name] =
                J{{"bounds", A{p.bounds.x(), p.bounds.y(), p.bounds.width(), p.bounds.height()}},
                  {"neck", p.neck},
                  {"gap", p.gap}};
        } catch (std::exception &e) {
            throw std::runtime_error(name.toStdString() + ": " + e.what());
        }
    }
    const auto &f = study.plates["front"], &b = study.plates["back"], &side = study.plates["side"];
    A warnings;
    double neck = (f.neck + b.neck) * .5;
    double gap = f.gap && b.gap ? (f.gap + b.gap) * .5 : std::max(f.gap, b.gap);
    if (!f.gap || !b.gap)
        warnings.append("Separación de piernas poco visible. Revisa la longitud.");
    if (!gap)
        gap = .503;
    if (std::abs(f.neck - b.neck) > .025 || (f.gap && b.gap && std::abs(f.gap - b.gap) > .035))
        warnings.append("La altura de los rasgos difiere entre frente y espalda.");
    auto row = [&](double mm) { return std::lerp(neck, gap, (1548 - mm) / (1548 - 895)); };
    double disagreement = 0;
    auto width = [&](double mm) {
        double a = f.width(row(mm)), c = b.width(row(mm));
        disagreement = std::max(disagreement, std::abs(a - c) / std::max(a, c));
        return (a + c) * .5;
    };
    Measurements x{neck,
                   gap,
                   width(1450),
                   width(1365),
                   width(1165),
                   width(985),
                   side.width(row(1365)),
                   side.width(row(1165)),
                   side.width(row(985))};
    require(x[4] > .045 && x[4] < .4 && x[7] > .035 && x[7] < .38,
            "Revisa las siluetas de cintura y perfil");
    require(
        f.width(f.neck) < x[2] * .85 && b.width(b.neck) < x[2] * .85,
        "No se distinguen el cuello y los hombros. Usa vistas de una sola figura con fondo uniforme.");
    if (disagreement > .15)
        warnings.append("Frente y espalda difieren en anchura. Revisa brazos y ropa.");
    if (x[7] > x[4] * .95)
        warnings.append("El perfil parece ancho. Comprueba el lateral.");
    auto values = estimateBody(profile == "female", x);
    for (auto &c : controls) {
        if (!values.contains(c.key))
            continue;
        if (values[c.key] == c.min || values[c.key] == c.max)
            warnings.append(QString("Límite de ajuste en %1").arg(c.label));
    }
    A features;
    for (auto n : x)
        features.append(n);
    double reach = .25 * (double(f.bounds.width()) / f.bounds.height() +
                          double(b.bounds.width()) / b.bounds.height());
    double shoulder = profile == "male" ? .106 : .089;
    int angle = std::clamp(
        qRound(49 - qRadiansToDegrees(std::asin(std::clamp((reach - shoulder) / .40, 0., 1.)))), -30,
        40);
    study.report = {{"profile", profile},   {"values", values},
                    {"armAngle", angle},    {"views", views},
                    {"features", features}, {"disagreement", qRound(disagreement * 100)},
                    {"warnings", warnings}};
    return study;
}
} // namespace
J intelligenceCommand(Scene &s, const J &j) {
    auto cmd = j["command"].toString();
    if (cmd == "intelligence.headSheet")
        return loadHeadSheet(s, j["path"].toString());
    if (cmd == "intelligence.refine")
        return refineSilhouette(s, j);
    if (cmd == "intelligence.compare")
        return compareSelection(s, j).report;
    if (cmd == "intelligence.load") {
        require(!j.contains("body") || j["body"].isBool(), "body debe ser booleano");
        const bool body = j["body"].toBool(), folder = j.contains("folder");
        QString prefix = body ? "body_" : "";
        QMap<QString, QString> files;
        if (folder)
            files = folderViews(j["folder"].toString());
        else
            for (const auto &name : bodyViews)
                if (plateNames.contains(name) || j.contains(name))
                    files[name] = j[name].toString();
        auto refs = s.refs;
        // The optional views of the previous set belong to other drawings.
        for (const auto &name : bodyViews)
            refs.remove(prefix + name);
        for (auto it = files.cbegin(); it != files.cend(); ++it) {
            Reference r;
            r.image = readPlate(it.value());
            r.anchor = s.cam.target;
            r.height = s.cam.span / 1.28f;
            refs.insert(prefix + it.key(), r);
        }
        if (folder && motionReady(s)) {
            placeViews(refs, prefix, s.anatomy.params["height"].toDouble() * .01);
            // The anatomy calibration measured the drawings that this set replaces.
            if (body)
                for (const auto &key : s.atlas.keys())
                    if (key != "loops" && key != "guides")
                        s.atlas.remove(key);
        }
        s.refs = refs;
        return {{"views", files.size()}};
    }
    require(cmd == "intelligence.analyze" || cmd == "intelligence.fit",
            "Comando de inteligencia desconocido");
    bool native = nativeBody(s) && currentMaster(s);
    QString profile = j.contains("profile") ? j["profile"].toString()
                      : native              ? s.anatomy.profile
                                            : "male";
    require(profile == "male" || profile == "female", "Perfil desconocido");
    require(!j.contains("body") || j["body"].isBool(), "body debe ser booleano");
    auto prefix = j["body"].toBool() ? bodyReferencePrefix(s) : QString{};
    auto study = analyze(s, profile, prefix);
    auto &report = study.report;
    if (cmd == "intelligence.analyze")
        return report;
    require(s.meshes.empty() || (native && s.anatomy.profile == profile),
            "Usa una escena vacía o un cuerpo nativo activo del mismo perfil");
    int strength = j.contains("strength") ? j["strength"].toInt(-1) : 100;
    require(strength >= 0 && strength <= 100, "Intensidad fuera de 0 a 100");
    require(!j.contains("pose") || j["pose"].isBool(), "pose requiere un booleano");
    bool pose = j["pose"].toBool();
    require(!pose || s.motion.clip.isEmpty(),
            "Ya existe un clip. Desactiva la pose de referencia para conservarlo.");
    Scene next = s;
    if (!native)
        execute(next, {{"command", "anatomy.create"}, {"profile", profile}});
    const auto previous = next.anatomy.params;
    auto edits = report["values"].toObject();
    for (auto &c : controls) {
        if (!edits.contains(c.key))
            continue;
        double value = std::lerp(previous[c.key].toDouble(), edits[c.key].toDouble(), strength * .01);
        edits[c.key] = strength ? std::round(value * 100) / 100 : previous[c.key].toDouble();
    }
    if (j.contains("height"))
        edits["height"] = j["height"];
    execute(next, {{"command", "anatomy.set"}, {"values", edits}});
    float h = next.anatomy.params["height"].toDouble() * .01;
    for (auto &name : plateNames) {
        auto &r = next.refs[prefix + name];
        standPlate(r, study.plates[name], h);
        r.opacity = .34;
    }
    if (pose) {
        int angle = report["armAngle"].toInt();
        execute(next, {{"command", "motion.create"}, {"clip", "rest"}});
        execute(next, {{"command", "motion.set"}, {"values", J{{"physics", false}}}});
        for (auto name : {"UpperArm.L", "UpperArm.R"})
            execute(next, {{"command", "motion.key"},
                           {"bone", name},
                           {"frame", 0},
                           {"rotation", A{0, 0, QString(name).endsWith(".L") ? -angle : angle}}});
    }
    report["applied"] = next.anatomy.params;
    next.edit = false;
    next.cam.target = {0, h / 2, 0};
    next.cam.span = h * 1.13f;
    execute(next, {{"command", "camera.set"}, {"view", "orbit"}});
    next.quad = true;
    next.style = "solid";
    next.grid = next.axes = false;
    s = next;
    return report;
}
} // namespace deylam
