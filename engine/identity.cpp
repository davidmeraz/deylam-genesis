#include "identity.h"
#include "strands.h"
#include "intelligence.h"
namespace deylam {
bool nativeBody(const Scene &s) {
    auto &a = s.anatomy;
    return (a.profile == "male" || a.profile == "female") && !s.meshes.empty() &&
           (s.meshes.size() == 1 || !a.outfit.isEmpty() || !a.identity.isEmpty() ||
            !a.hair.locks.empty());
}
static J defaults(bool female) {
    J p{{"skinColor", "#ffdbc7"},
        {"irisColor", female ? "#9774e0" : "#38bfc3"},
        {"inkColor", "#362233"}};
    for (auto t : traits)
        p[t.key] = t.initial;
    if (!female) {
        p["jaw"] = 106;
        p["opening"] = 82;
        p["iris"] = 89;
        p["tilt"] = 42;
        p["nose"] = 110;
    }
    return p;
}
void checkIdentity(const J &p) {
    for (auto t : traits) {
        int value = p[t.key].toInt(t.min - 1);
        require(value >= t.min && value <= t.max, QString("Rango inválido en %1").arg(t.label));
    }
    for (auto key : {"skinColor", "irisColor", "inkColor"}) {
        auto c = p[key].toString();
        require(c.size() == 7 && c.startsWith('#') && QColor(c).isValid(), "Usa un color #RRGGBB");
    }
    const bool linked = p.contains("useSculptedHead");
    require(!linked || p["useSculptedHead"].isBool(), "useSculptedHead debe ser booleano");
    require(p.size() == std::size(traits) + 3 + linked, "Rasgo desconocido");
}
static const QStringList portraitViews{"front", "side", "sideRight"};
static void portrait(Scene &s, const QString &side = "front") {
    require(portraitViews.contains(side), "Elige frente o uno de los dos perfiles");
    execute(s, {{"command", "camera.set"}, {"view", side}});
    auto &p = s.anatomy.params;
    float height = p["height"].toDouble() * .01, head = height / p["heads"].toDouble();
    s.cam.target = {0, height - .55f * head, .02f};
    s.cam.span = head * 1.45f;
    s.quad = false;
    s.style = "solid";
}
static void express(J &p, QString name, double intensity) {
    struct Pose {
        const char *key;
        int blink, brow, smile, open;
    };
    static constexpr Pose poses[] = {{"neutral", 0, 0, 0, 0},     {"happy", 12, 36, 92, 44},
                                     {"angry", 20, -94, -48, 0},  {"sad", 25, 82, -92, 12},
                                     {"surprised", 0, 58, 0, 92}, {"closed", 100, 0, 28, 0}};
    require(intensity >= 0 && intensity <= 1, "Intensidad fuera de 0–1");
    for (auto pose : poses) {
        if (name != pose.key)
            continue;
        p["blink"] = qRound(pose.blink * intensity);
        p["brow"] = qRound(pose.brow * intensity);
        p["smile"] = qRound(pose.smile * intensity);
        p["open"] = qRound(pose.open * intensity);
        return;
    }
    require(false, "Expresión desconocida");
}
J identityCommand(Scene &s, const J &j) {
    auto cmd = j["command"].toString();
    if (cmd != "identity.stats") {
        bool create = cmd == "identity.create";
        if (create && s.meshes.isEmpty())
            anatomyCommand(s, {{"command", "anatomy.create"}, {"profile", j["profile"]}});
        require(nativeBody(s) && currentMaster(s),
                "Usa una base nativa de Anatomy sin ediciones manuales");
        auto &a = s.anatomy;
        if (cmd == "identity.references") {
            require(!a.identity.isEmpty(), "Crea el rostro primero");
            // Keep the portrait close-ups independent of the full-body fitting plates.
            auto refs = s.refs;
            const float height = a.params["height"].toDouble() * .01f;
            const float head = height / a.params["heads"].toDouble();
            for (const auto &side : portraitViews) {
                Reference r;
                r.image = readPlate(j[side].toString());
                r.anchor = {0, height - .69f * head, 0};
                r.height = 1.53f * head;
                refs["face_" + side] = r;
            }
            s.refs = std::move(refs);
        } else if (cmd == "identity.frame")
            portrait(s, j.value("view").toString("front"));
        else {
            require(create == a.identity.isEmpty(),
                    create ? "Ya hay un rostro" : "Crea el rostro primero");
            auto p = a.identity;
            if (create || cmd == "identity.reset") {
                p = defaults(a.profile == "female");
                if (a.identity.value("useSculptedHead").toBool())
                    p["useSculptedHead"] = true;
            } else if (cmd == "identity.expression")
                express(p, j["name"].toString(),
                        j.value("intensity").toDouble(j.contains("intensity") ? -1 : 1));
            else {
                require(cmd == "identity.set" && j["values"].isObject(),
                        "Se espera identity.set con values");
                J values = j["values"].toObject();
                for (auto it = values.begin(); it != values.end(); ++it)
                    p[it.key()] = it.value();
            }
            checkIdentity(p);
            if (!p.value("useSculptedHead").toBool())
                p.remove("useSculptedHead");
            bool resize =
                !a.hair.locks.empty() && (p["forehead"].toInt() != a.identity["forehead"].toInt() ||
                                          p["skullWidth"].toInt() != a.identity["skullWidth"].toInt() ||
                                          p["skullDepth"].toInt() != a.identity["skullDepth"].toInt());
            Scene next = s;
            next.anatomy.identity = p;
            evaluateBody(next, next.anatomy.params);
            if (resize) {
                rebuildHair(next, next.anatomy.hair.locks.size());
                refitRoots(next);
            }
            s = std::move(next);
            if (create)
                portrait(s);
        }
    }
    return {{"values", s.anatomy.identity},
            {"current", !s.anatomy.identity.isEmpty() && currentMaster(s)}};
}
} // namespace deylam
