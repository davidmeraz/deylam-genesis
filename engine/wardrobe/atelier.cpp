#include "wardrobe/atelier.h"
#include "appearance/identity.h"
#include "appearance/strands.h"
namespace deylam {
void fillFabricDefaults(J &p) {
    // Outfits saved before this setting keep the cut they had.
    if (!p.contains("slim"))
        p["slim"] = 0;
    if (!p.contains("hood"))
        p["hood"] = false;
    if (!p.contains("hoodDown"))
        p["hoodDown"] = false;
    if (!p.contains("tail"))
        p["tail"] = "classic";
    if (!p.contains("cape"))
        p["cape"] = false;
    if (!p.contains("capeEnd"))
        p["capeEnd"] = "vee";
    if (!p.contains("capeLength"))
        p["capeLength"] = 118;
    if (!p.contains("capeFlare"))
        p["capeFlare"] = 50;
    for (auto c : trainSettings)
        if (!p.contains(c.key))
            p[c.key] = QString(c.key) == "border" ? 28 : QString(c.key) == "opening" ? 25 : 50;
    if (!p.contains("simulate"))
        p["simulate"] = true;
    for (auto c : fabricSettings)
        if (!p.contains(c.key))
            p[c.key] = 50;
}
bool auroraCut(const J &outfit) {
    const auto style = outfit["style"].toString();
    return style == "aurora" || style == "hooded";
}
bool hoodUp(const J &outfit) { return outfit["hood"].toBool() && !outfit["hoodDown"].toBool(); }
J outfitPreset(QString style) {
    struct Pattern {
        const char *id;
        int ease, sleeve, length, flare, folds;
        const char *colors[5];
    };
    static constexpr Pattern sets[] = {
        {"aurora", 10, 12, 80, 84, 46, {"#f2eff9", "#242553", "#25222e", "#edc582", "#55d9ff"}},
        {"hooded", 9, 12, 84, 62, 30, {"#ece8f1", "#262a6c", "#24232d", "#e9b978", "#ffc21c"}},
        {"astral", 12, 12, 72, 66, 58, {"#414471", "#ebe4cc", "#302b48", "#f5c578", "#42e6dd"}},
        {"ranger", 10, 4, 41, 28, 19, {"#2f685c", "#8da779", "#4b3440", "#e9b368", "#ff9e44"}},
        {"academy", 9, 8, 35, 88, 89, {"#ac455c", "#faebd9", "#353453", "#ffcf81", "#86cfff"}}};
    for (auto &set : sets) {
        if (style != set.id)
            continue;
        J p{{"style", style},     {"ease", set.ease},   {"sleeve", set.sleeve}, {"length", set.length},
            {"flare", set.flare}, {"folds", set.folds}, {"jewel", 100}};
        for (int i = 0; i < std::ssize(dyes); i++)
            p[dyes[i]] = set.colors[i];
        for (auto key : pieces)
            p[key] = true;
        p["bracers"] = style != "academy";
        p["cape"] = false;
        p["hood"] = style == "hooded";
        p["tail"] = style == "hooded" ? "vee" : "classic";
        p["slim"] = style == "aurora" ? 70 : style == "hooded" ? 85 : 0;
        fillFabricDefaults(p);
        return p;
    }
    require(false, "Conjunto desconocido");
    return {};
}
void checkOutfit(const J &p) {
    auto defaults = outfitPreset(p["style"].toString());
    require(p.size() == defaults.size(), "Propiedades de vestuario inválidas");
    require(p["simulate"].isBool(), "Se requiere un booleano en simulate");
    for (auto c : fabricSettings) {
        int n = p[c.key].toInt(c.min - 1);
        require(n >= c.min && n <= c.max, QString("Valor inválido en %1").arg(c.label));
    }
    for (auto c : tailoring) {
        int n = p[c.key].toInt(c.min - 1);
        require(n >= c.min && n <= c.max, QString("Valor inválido en %1").arg(c.label));
    }
    for (auto c : trainSettings) {
        int n = p[c.key].toInt(c.min - 1);
        require(n >= c.min && n <= c.max, QString("Valor inválido en %1").arg(c.label));
    }
    for (auto c : capeSettings) {
        int n = p[c.key].toInt(c.min - 1);
        require(n >= c.min && n <= c.max, QString("Valor inválido en %1").arg(c.label));
    }
    require(std::ranges::find(capeEnds, p["capeEnd"].toString()) != std::end(capeEnds),
            "Forma de capa desconocida");
    require(!p["cape"].toBool() || !p["coat"].toBool(), "La capa y el faldón no se pueden usar a la vez");
    require(std::ranges::find(tails, p["tail"].toString()) != std::end(tails),
            "Forma de faldón desconocida");
    require(p["hoodDown"].isBool(), "Se requiere un booleano en hoodDown");
    for (auto key : pieces)
        require(p[key].isBool(), QString("Se requiere un booleano en %1").arg(key));
    for (auto key : dyes) {
        auto v = p[key].toString();
        require(v.size() == 7 && v.startsWith('#') && QColor(v).isValid(), "Usa colores #RRGGBB");
    }
}
// Native parts keep this order even when an expression changes the face count.
int wardrobeEnd(const Scene &s) {
    return s.anatomy.hair.locks.empty() ? s.meshes.size() : firstLock(s) - 1;
}
int wardrobeStart(const Scene &s) {
    int i = wardrobeEnd(s);
    while (i > 1 && s.meshes.at(i - 1).name.startsWith("Wear."))
        --i;
    return i;
}
void truncateParts(Scene &s, int count) {
    s.meshes.resize(count);
    auto &a = s.anatomy;
    a.rest.resize(count);
    a.evaluated.resize(count);
    a.transforms.resize(count);
    if (s.selection.object >= count)
        s.selection = {0, {}};
}
void attachParts(Scene &s, const QList<Mesh> &parts) {
    auto &a = s.anatomy;
    for (const auto &m : parts) {
        a.rest << m.points;
        a.evaluated << m.points;
        a.transforms << m.transform.matrix();
    }
    s.meshes.append(parts);
}
static void dress(Scene &s, const J &p, bool replace) {
    auto &a = s.anatomy;
    int first = wardrobeStart(s), end = wardrobeEnd(s);
    auto hair = s.meshes.mid(end);
    QString selection = s.selection.object >= 0 ? s.active().name : QString{};
    const bool covered = hoodUp(a.outfit);
    QSet<QString> hidden;
    if (!replace)
        for (int i = first; i < end; i++)
            if (!s.meshes.at(i).visible)
                hidden.insert(s.meshes.at(i).name);
    truncateParts(s, first);
    a.outfit = p;
    if (!p.empty()) {
        auto clothes = tailor(s);
        for (auto &m : clothes)
            m.visible = !hidden.contains(m.name);
        attachParts(s, clothes);
    }
    attachParts(s, hair);
    // The hair goes under a new hood, and comes back when the hood goes.
    if (covered != hoodUp(p) && !a.hair.locks.empty())
        rebuildHair(s, a.hair.locks.size());
    s.edit = false;
    s.selection = {0, {}};
    for (int i = 0; i < s.meshes.size(); ++i)
        if (s.meshes.at(i).name == selection)
            s.selection.object = i;
}
static void frame(Scene &s, QString region) {
    require(QStringList{"full", "bust", "waist", "boots"}.contains(region),
            "Encuadre de vestuario desconocido");
    execute(s, {{"command", "camera.set"}, {"view", "front"}});
    s.style = "solid";
    s.quad = false;
    if (region == "full") {
        s.frame();
        s.cam.span *= .89f;
        return;
    }
    const auto &p = s.anatomy.params;
    float h = p["height"].toDouble() * .01, hip = p["legs"].toDouble() * .01,
          chin = 1 - 1 / p["heads"].toDouble();
    float y = region == "boots" ? .26f * hip : std::lerp(hip, chin, region == "bust" ? .72f : .21f);
    s.cam.target = {0, y * h, 0};
    s.cam.span = h * (region == "boots" ? .37f : .44f);
}
J atelierCommand(Scene &s, const J &j) {
    auto cmd = j["command"].toString();
    if (cmd != "atelier.stats") {
        Scene next = s;
        bool create = cmd == "atelier.create";
        if (create && s.meshes.empty()) {
            auto profile = j["profile"].toString();
            execute(next, {{"command", "strands.create"}, {"profile", profile}, {"style", "vivo"}});
        }
        require(nativeBody(next) && currentMaster(next),
                "Se necesita un cuerpo nativo sin cambios manuales");
        auto p = next.anatomy.outfit;
        if (cmd == "atelier.frame")
            frame(next, j.value("region").toString("full"));
        else {
            require(create || !p.empty(), "Crea un conjunto primero");
            if (create)
                p = outfitPreset(j["style"].toString());
            else if (cmd == "atelier.reset")
                p = outfitPreset(p["style"].toString());
            else if (cmd == "atelier.clear")
                p = {};
            else {
                require(cmd == "atelier.set" && j["values"].isObject(),
                        "Se espera atelier.set con values");
                auto edits = j["values"].toObject();
                for (auto it = edits.begin(); it != edits.end(); ++it) {
                    require(p.contains(it.key()) && it.key() != "style",
                            "Ajuste desconocido. Usa atelier.create para cambiar el conjunto.");
                    p[it.key()] = it.value();
                }
                // The cape and the train share the simulation. Putting one on takes the other off.
                if (edits.value("cape").toBool() && !edits.contains("coat"))
                    p["coat"] = false;
                else if (edits.value("coat").toBool() && !edits.contains("cape"))
                    p["cape"] = false;
                checkOutfit(p);
            }
            // Changing physical properties leaves the cut, visibility and selection intact.
            bool recut = cmd != "atelier.set";
            if (!recut) {
                auto shape = p;
                shape["simulate"] = next.anatomy.outfit["simulate"];
                for (auto c : fabricSettings)
                    shape[c.key] = next.anatomy.outfit[c.key];
                recut = shape != next.anatomy.outfit;
            }
            if (recut)
                dress(next, p, create || cmd == "atelier.reset");
            else
                next.anatomy.outfit = p;
            if (create) {
                execute(next, {{"command", "scene.select"}, {"object", "Wear.Doublet"}});
                frame(next, "full");
            }
        }
        s = std::move(next);
    }
    bool active = !s.anatomy.outfit.empty() && currentMaster(s);
    return {{"values", s.anatomy.outfit},
            {"current", active},
            {"parts", active ? wardrobeEnd(s) - wardrobeStart(s) : 0}};
}
} // namespace deylam
