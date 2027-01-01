#include "appearance/identity.h"
#include "anatomy/polish.h"
#include "appearance/celestial.h"
#include <QRegularExpression>

namespace deylam {
J lineDefaults() {
    J j{{"lineMode", "auto"}, {"lineWidth", 18},       {"lineColor", "#532f39"}, {"lineOpacity", 82},
        {"lineSoftness", 38}, {"lineSensitivity", 48}, {"jawShadow", 0},         {"lineFade", 68},
        {"lineAngle", 65},    {"lineStrokes", A{}}};
    const int defaults[]{100, 74, 80, 65, 62, 70, 58, 100};
    for (int i = 0; i < lineRegions.size(); ++i)
        j[lineRegions[i]] = defaults[i];
    return j;
}

bool validLines(const QJsonValue &value) {
    if (!value.isArray())
        return false;
    int count = 0;
    for (const auto &stroke : value.toArray()) {
        auto path = stroke.toArray();
        if (path.size() < 2 || path.size() > maxInkPoints - count)
            return false;
        count += path.size();
        for (const auto &pt : path) {
            auto coords = pt.toArray();
            if (coords.size() != 3)
                return false;
            for (const auto &n : coords)
                if (!n.isDouble() || !std::isfinite(n.toDouble()) || std::abs(n.toDouble()) > 4000)
                    return false;
        }
    }
    return true;
}

// Rest-space units shared by the surface brush and the GPU. Bone poses change
// the rendered position, but leave this interpolated coordinate unchanged.
V linePosition(const Anatomy &a, V local) {
    return (local - a.origin) * float(180000. / a.params["height"].toDouble(180));
}

static J preset(QString name) {
    J p{{"enabled", true},    {"clean", true},
        {"azimuth", -35},     {"elevation", 36},
        {"threshold", 18},    {"softness", 7},
        {"shadow", 66},       {"rim", 45},          {"hairShadow", 0}, {"rootShadow",0},
        {"clothFolds", 80},   {"clothShade", "#a5a0c8"},
        {"gloss", 70},        {"width", 13},          {"hairInk", 0},
        {"shade", "#8173a2"}, {"light", "#fff5ea"},
        {"ink", "#291d39"},   {"background", "#a6bfd6"}};
    auto lines = lineDefaults();
    for (auto i = lines.begin(); i != lines.end(); ++i)
        p[i.key()] = i.value();
    if (name == "sunset") {
        p["light"] = "#ffce94";
        p["shade"] = "#834879";
        p["background"] = "#eaad94";
        p["azimuth"] = 54;
        p["elevation"] = 22;
        p["rim"] = 76;
        p["shadow"] = 74;
    } else if (name == "moon") {
        p["light"] = "#adcaff";
        p["shade"] = "#454593";
        p["background"] = "#394874";
        p["azimuth"] = -58;
        p["elevation"] = 46;
        p["rim"] = 88;
        p["shadow"] = 81;
        p["ink"] = "#130e27";
    } else
        require(name == "studio", "Iluminación desconocida");
    return p;
}
J lighting(const Scene &s) {
    if (!s.celestial.empty())
        return s.celestial;
    auto p = preset("studio");
    p["enabled"] = false;
    return p;
}
static int category(QString name) {
    if (name == "Body" || name == "Face.Ears")
        return 1;
    if (name.startsWith("Hair."))
        return 2;
    if (name.startsWith("Face.")) {
        static const QSet<QString> eyes{"Iris",  "Pupil", "Gleam", "Sclera", "Halo",
                                        "Light", "Shade", "Rim",   "Prism"};
        return eyes.contains(name.mid(5)) ? 6 : 7;
    }
    if (name.startsWith("Wear.")) {
        auto piece = name.mid(5);
        static const QSet<QString> metals{"Brass", "Settings",   "Braid",   "Piping",
                                          "Cuffs", "Embroidery", "Insignia"};
        static const QSet<QString> leather{"Boots", "Belt", "Soles", "Bracers", "Shoulders", "Collar"};
        if (piece.endsWith("Trim") || metals.contains(piece))
            return 3;
        if (piece == "Jewels")
            return 4;
        if (leather.contains(piece))
            return 5;
    }
    return 0;
}
Surface surface(const Scene &s, const Mesh &m) {
    const auto a = s.materials.value(m.name).toObject();
    int role = a.contains("role") ? int(finishes.indexOf(a["role"].toString())) : category(m.name);
    static constexpr int shine[]{14, 12, 68, 95, 100, 37, 50, 0, 95, 80, 88, 75, 100, 100, 95, 60};
    return {a.contains("color") ? QColor(a["color"].toString()) : m.color, role,
            a["shine"].toInt(shine[role]), a["emission"].toInt(role == auraRole ? 80 : role == 4 ? 24 : 0),
            a["outline"].toBool(role < 6)};
}
J Surface::settings() const {
    return {{"role", finishes.at(role)},
            {"color", color.name()},
            {"shine", shine},
            {"emission", emission},
            {"outline", outline}};
}
static J merge(J base, const J &values, bool material) {
    static const QRegularExpression color("^#[0-9a-fA-F]{6}$");
    for (auto it = values.begin(); it != values.end(); ++it) {
        const auto k = it.key();
        auto v = it.value();
        bool valid = false;
        if (material) {
            if (k == "role")
                valid = finishes.contains(v.toString());
            if (k == "color")
                valid = color.match(v.toString()).hasMatch();
            if (k == "outline")
                valid = v.isBool();
            if (k == "shine" || k == "emission")
                valid = v.toInt(-1) >= 0 && v.toInt() <= 100;
        } else if (base.contains(k)) {
            if (k == "lineMode")
                valid = lineModes.contains(v.toString());
            else if (k == "lineStrokes")
                valid = validLines(v);
            else if (base[k].isBool())
                valid = v.isBool();
            else if (base[k].isString())
                valid = color.match(v.toString()).hasMatch();
            else {
                int limit = k == "azimuth"                       ? 180
                            : k == "elevation"                   ? 90
                            : (k == "width" || k == "lineWidth") ? 40
                                                                 : 100;
                int min = k == "azimuth" || k == "elevation" || k == "threshold" ? -limit : 0;
                int n = v.toInt(-999);
                valid = n >= min && n <= limit;
            }
        }
        require(valid, "Valor Celestial inválido: " + k);
        base[k] = v;
    }
    return base;
}
void loadCelestial(Scene &s, const J &j) {
    require(j["lighting"].isObject() && j["materials"].isObject(), "Celestial inválido");
    auto p = merge(preset("studio"), j["lighting"].toObject(), false);
    auto materials = j["materials"].toObject();
    for (auto it = materials.constBegin(); it != materials.constEnd(); ++it) {
        require(!it.key().isEmpty() && it.value().isObject(), "Material inválido");
        merge({}, it.value().toObject(), true);
    }
    s.celestial = p;
    s.materials = materials;
}
J celestialCommand(Scene &s, J j) {
    auto cmd = j["command"].toString();
    auto values = j["values"].toObject();
    if (cmd == "celestial.frame") {
        auto region = j.contains("region") ? j["region"].toString() : QString("portrait");
        require(region == "portrait" || region == "full" || region == "shoulders" ||
                    region == "neckBase" || region == "pelvis" || region == "legs" ||
                    limbFrames.contains(region),
                "Encuadre Celestial desconocido");
        require(region == "full" || (nativeBody(s) && currentMaster(s)),
                "El encuadre requiere un cuerpo nativo activo");
        execute(s, {{"command", "camera.set"}, {"view", "front"}});
        s.quad = false;
        s.style = "solid";
        if (region == "full") {
            s.frame();
            s.cam.span *= .89f;
        } else if (limbFrames.contains(region)) {
            bool hand = region.startsWith("hand"), left = region.endsWith("Left");
            const auto &mesh = s.meshes.first();
            auto mask = bodyMask(mesh, 0, hand ? "hands" : "feet");
            V low(1e6f, 1e6f, 1e6f), high = -low;
            auto matrix = mesh.transform.matrix();
            for (int i = 0; i < mask.size(); ++i) {
                V p = matrix.map(mesh.points[i]);
                if (mask[i] < .05f || (p.x() > s.anatomy.origin.x()) != left)
                    continue;
                for (int k = 0; k < 3; ++k) {
                    low[k] = std::min(low[k], p[k]);
                    high[k] = std::max(high[k], p[k]);
                }
            }
            require(low.x() < high.x(), "No se encontró la extremidad");
            s.cam.target = (low + high) * .5f;
            s.cam.span = (high - low).length() * 1.23f;
            if (!hand) {
                s.cam.side = "orbit";
                s.cam.yaw = left ? 55 : -55;
                s.cam.pitch = 23;
            }
        } else if (region == "pelvis" || region == "legs") {
            bool pelvis = region == "pelvis";
            s.cam.target = bodyLandmark(s.anatomy, V(0, pelvis ? 925 : 550, 0));
            float height = s.anatomy.params["height"].toDouble() * .01f;
            s.cam.span =
                pelvis ? height * .31f : 2 * (s.cam.target.y() - s.anatomy.origin.y()) + height * .08f;
        } else if (region == "neckBase") {
            s.cam.target = bodyLandmark(s.anatomy, V(0, 1510, 30));
            s.cam.span = s.anatomy.params["height"].toDouble() * .00155f;
        } else if (region == "shoulders") {
            s.cam.target = bodyLandmark(s.anatomy, V(0, 1445, 0));
            s.cam.span = s.anatomy.params["height"].toDouble() * .0035f;
        } else {
            auto &params = s.anatomy.params;
            float height = params["height"].toDouble() * .01, head = height / params["heads"].toDouble();
            float top = height;
            for (const auto &mesh : std::as_const(s.meshes)) {
                if (!mesh.visible || !mesh.name.startsWith("Hair."))
                    continue;
                auto transform = mesh.transform.matrix();
                for (auto point : mesh.points)
                    top = std::max(top, transform.map(point).y());
            }
            float bottom = height - 2.22f * head;
            top += .18f * head;
            s.cam.target = {0, (top + bottom) * .5f, 0};
            s.cam.span = top - bottom;
        }
        return {};
    }
    if (cmd == "celestial.apply") {
        auto next = preset(j.contains("preset") ? j["preset"].toString() : "studio");
        for (const auto &key : lineDefaults().keys())
            if (s.celestial.contains(key))
                next[key] = s.celestial.value(key);
        s.celestial = next;
    } else if (cmd == "celestial.set") {
        require(!values.empty(), "Faltan ajustes de luz");
        s.celestial = merge(lighting(s), values, false);
    } else if (cmd == "celestial.material" || cmd == "celestial.clearMaterial") {
        QString name = j.contains("object") ? j["object"].toString() : s.active().name;
        auto m = std::ranges::find(std::as_const(s.meshes), name, &Mesh::name);
        require(m != s.meshes.cend(), "Objeto desconocido");
        if (cmd == "celestial.clearMaterial")
            s.materials.remove(name);
        else {
            require(!values.empty(), "Faltan ajustes de material");
            const auto role = values.value("role").toString();
            require(s.anatomy.profile.isEmpty() || finishes.indexOf(role) < glassRole,
                    "Este material requiere un objeto estático");
            s.materials[name] = merge(s.materials.value(name).toObject(), values, true);
            if (j.value("enable").toBool()) {
                s.celestial = lighting(s);
                s.celestial["enabled"] = true;
            }
        }
        return {{"object", name}, {"material", surface(s, *m).settings()}};
    } else if (cmd == "celestial.reset") {
        s.celestial = {};
        s.materials = {};
    } else
        require(cmd == "celestial.stats", "Comando Celestial desconocido");
    J result{{"lighting", lighting(s)}, {"materials", s.materials}};
    if (s.selection.object >= 0 && s.selection.object < s.meshes.size()) {
        result["object"] = s.active().name;
        result["material"] = surface(s, s.active()).settings();
    }
    return result;
}
float exportOpacity(int role) {
    return role == glassRole     ? .22f
           : role == essenceRole ? .58f
           : role == haloRole    ? .06f
           : role == auraRole    ? .45f
           : role == elixirRole  ? .81f
                                 : 1.f;
}
} // namespace deylam
