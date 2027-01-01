#include "anatomy/volume.h"
#include "anatomy/hands.h"
#include "anatomy/polish.h"
#include "wardrobe/atelier.h"
#include "appearance/strands.h"
#include "appearance/identity.h"
#include "anatomy/anatomy.h"
#include "anatomy/master.h"
#include "modeling/topology.h"
#include "modeling/sculpt.h"
namespace deylam {
bool currentMaster(const Scene &s) {
    auto &a = s.anatomy;
    if (a.profile.isEmpty() || a.rest.size() != s.meshes.size())
        return false;
    for (int i = 0; i < s.meshes.size(); i++) {
        const Mesh &m = s.meshes[i];
        if (a.evaluated[i] != m.points || a.transforms[i] != m.transform.matrix())
            return false;
    }
    return true;
}
void checkProportions(const J &params) {
    for (auto &c : controls) {
        double n = params[c.key].toDouble(-1);
        require(std::isfinite(n) && n >= c.min && n <= c.max,
                QString("Valor fuera de rango en %1").arg(c.label));
    }
    require(params.size() == std::ssize(controls), "Parámetro anatómico desconocido");
}
namespace {
J neutral(const Anatomy &a) {
    J j;
    for (auto &c : controls)
        j[c.key] = 100;
    j["height"] = qBound(130., std::round(a.height * 10000.) / 100., 220.);
    j["heads"] = a.heads;
    j["legs"] = a.legs;
    return j;
}
void bind(Scene &s, QString profile, double heads, double legs) {
    Anatomy a;
    a.profile = profile;
    V low(1e9, 1e9, 1e9), high = -low;
    for (const auto &m : std::as_const(s.meshes)) {
        auto mat = m.transform.matrix();
        require(mat.determinant() != 0, "Transformación singular");
        a.rest << m.points;
        a.transforms << mat;
        for (auto pt : m.points) {
            auto p = mat.map(pt);
            for (int i = 0; i < 3; i++) {
                low[i] = std::min(low[i], p[i]);
                high[i] = std::max(high[i], p[i]);
            }
        }
    }
    a.height = high.y() - low.y();
    require(a.height >= 1.29999 && a.height <= 2.20001,
            "Se necesita un cuerpo vertical de 1,30 a 2,20 m");
    a.origin = V((low.x() + high.x()) / 2, low.y(), 0);
    a.heads = heads;
    a.legs = legs;
    a.evaluated = a.rest;
    a.params = neutral(a);
    checkProportions(a.params);
    s.anatomy = a;
}
float ramp(float low, float high, float x) {
    float u = qBound(0.f, (x - low) / (high - low), 1.f);
    return u * u * (3 - 2 * u);
}
struct Shape {
    float height, oldHip, hip, oldChin, chin, headScale, shoulders, chest, waist, hips, arms, depth;
    explicit Shape(const Anatomy &a) {
        auto &p = a.params;
        auto factor = [&](const char *key) { return float(p[key].toDouble() * .01); };
        height = p["height"] == neutral(a)["height"] ? a.height : factor("height");
        oldHip = a.legs * .01;
        hip = factor("legs");
        oldChin = 1 - 1 / a.heads;
        chin = 1 - 1 / p["heads"].toDouble();
        headScale = a.heads / p["heads"].toDouble();
        shoulders = factor("shoulders") - 1;
        chest = factor("chest") - 1;
        waist = factor("waist") - 1;
        hips = factor("hips") - 1;
        arms = factor("arms") - 1;
        depth = factor("depth") - 1;
    }
    float vertical(float y) const {
        if (y < oldHip)
            return y * hip / oldHip;
        if (y < oldChin)
            return hip + (y - oldHip) * (chin - hip) / (oldChin - oldHip);
        return chin + (y - oldChin) * headScale;
    }
    V operator()(V p) const {
        float x = std::abs(p.x()), y = p.y(), z = p.z();
        float head = ramp(oldChin - .032f, oldChin + .01f, y);
        // The exclusion zone widens below the armpit, keeping the lateral pelvis
        // and thighs outside the sleeve even for long-legged silhouettes.
        float inset = .085f + .071f * (1 - ramp(.63f, .77f, y));
        float arm = ramp(inset, inset + .066f, x) * ramp(.32f, .48f, y);
        float shoulderY = oldChin - .066f;
        float root = std::min(.1f, x);
        float pelvis = ramp(.30f, oldHip, y) * (1 - ramp(oldHip + .05f, oldHip + .155f, y));
        float belt =
            ramp(oldHip + .04f, oldHip + .145f, y) * (1 - ramp(oldHip + .145f, oldHip + .235f, y));
        float rib = ramp(oldHip + .14f, oldHip + .235f, y) * (1 - ramp(shoulderY - .02f, oldChin, y));
        float trunk = pelvis * hips + belt * waist + rib * chest;
        float shoulder = ramp(shoulderY - .11f, shoulderY, y) * (1 - ramp(shoulderY, oldChin, y));
        float width = x * (1 + trunk + shoulder * shoulders * ramp(.025f, .105f, x));
        float reach = std::max(0.f, x - .108f);
        width = std::lerp(width, x + root * shoulders + reach * arms, arm);
        float yy = std::lerp(vertical(y), vertical(shoulderY) + (y - shoulderY) * (1 + arms), arm);
        float zz = z * (1 + (depth + trunk * .55f) * (1 - arm) * ramp(.32f, .51f, y));
        return height * V(std::copysign(std::lerp(width, x * headScale, head), p.x()), yy,
                          std::lerp(zz, z * headScale, head));
    }
};
} // namespace
// Apply the same proportion map to landmarks in the 1800-unit master cage.
V bodyLandmark(const Anatomy &a, V point) { return a.origin + Shape(a)(point / 1800.f); }
std::function<V(V)> bodyMap(const Anatomy &a) {
    return [origin = a.origin, shape = Shape(a)](V point) { return origin + shape(point / 1800.f); };
}
// Remove only the built-in nose and orbital relief, preserving hand-sculpted offsets.
static QList<V> neutralOffset(bool female) {
    auto points = bodyMaster(female, true).points;
    auto detailed = bodyMaster(female).points;
    for (int i = 0; i < points.size(); ++i)
        points[i] -= detailed[i];
    return points;
}
static QList<V> neutralRest(const Anatomy &a) {
    static const auto male = neutralOffset(false), female = neutralOffset(true);
    const auto &offset = a.profile == "female" ? female : male;
    auto points = a.rest.first();
    if (points.size() == offset.size())
        for (int i = 0; i < points.size(); ++i)
            if (!offset[i].isNull())
                points[i] += offset[i] * (a.height / 1.8f);
    return points;
}
void evaluateBody(Scene &s, J params) {
    auto &a = s.anatomy;
    checkProportions(params);
    bool resizeHead = a.params["height"] != params["height"] || a.params["heads"] != params["heads"];
    const bool refit = a.params != params;
    a.params = params;
    Shape shape(a);
    bool reset = params == neutral(a);
    const bool dressed = !a.outfit.empty(), styled = !a.hair.locks.empty();
    const int count = a.identity.isEmpty() && !dressed && !styled ? s.meshes.size() : 1;
    QString active;
    QList<Mesh> clothing, hair;
    QSet<QString> hidden;
    if (dressed || styled) {
        int start = wardrobeStart(s), end = wardrobeEnd(s);
        if (s.selection.object >= 0)
            active = s.active().name;
        if (!refit)
            clothing = s.meshes.mid(start, end - start);
        if (!resizeHead)
            hair = s.meshes.mid(end);
        for (int i = start; i < s.meshes.size(); i++)
            if (!s.meshes.at(i).visible)
                hidden.insert(s.meshes.at(i).name);
        truncateParts(s, start);
    }
    for (int i = 0; i < count; i++) {
        Mesh &m = s.meshes[i];
        const auto points =
            i == 0 && a.identity.value("useSculptedHead").toBool() ? neutralRest(a) : a.rest.at(i);
        m.points = points;
        if (!reset) {
            auto mat = a.transforms[i];
            auto inverse = mat.inverted();
            for (int j = 0; j < points.size(); j++) {
                V unit = (mat.map(points[j]) - a.origin) / a.height;
                m.points[j] = inverse.map(a.origin + shape(unit));
            }
        }
        if (a.identity.isEmpty()) {
            m.update();
            a.evaluated[i] = m.points;
        }
    }
    if (!a.identity.isEmpty())
        buildFace(s);
    if (dressed)
        attachParts(s, refit ? tailor(s) : clothing);
    if (styled) {
        if (resizeHead)
            rebuildHair(s, 0);
        else
            attachParts(s, hair);
    }
    if (dressed || styled) {
        for (int i = 0; i < s.meshes.size(); ++i) {
            auto &m = s.meshes[i];
            if (hidden.contains(m.name))
                m.visible = false;
            if (m.name == active)
                s.selection = {i, {}};
        }
        if (resizeHead)
            refitRoots(s);
    }
}
static void applyDetail(Scene &study) {
    auto &a = study.anatomy;
    // Detail never replaces the rigged cage. Reconstruct in order so that
    // subsequent edits of a coarse level carry its finer layers with them.
    auto &mesh = study.meshes[0];
    const float scale = a.params["height"].toDouble() * .01;
    for (int i = 0; i < a.detailLevel; ++i)
        subdivideSurface(mesh, a.detail.at(i), scale);
    if (a.detailLevel)
        a.evaluated[0] = mesh.points;
}
Scene characterPreview(const Scene &source) {
    Scene preview = source;
    if (source.anatomy.detailLevel && nativeBody(source) && currentMaster(source)) {
        applyDetail(preview);
        conformPortrait(source.meshes.first(), preview);
    }
    return preview;
}
Scene bodyStudy(const Scene &source) {
    require(nativeBody(source) && currentMaster(source), "Se necesita una base nativa vinculada");
    Scene study = source;
    truncateParts(study, 1);
    auto &a = study.anatomy;
    study.celestial = {};
    study.materials = {};
    a.identity = {};
    a.hair = {};
    a.outfit = {};
    study.selection = {0, {}};
    study.meshes[0].visible = true;
    study.meshes[0].color = QColor("#b4b4b4");
    a.rest[0] = neutralRest(a);
    evaluateBody(study, a.params);
    applyDetail(study);
    return study;
}
J anatomyCommand(Scene &s, const J &j) {
    auto cmd = j["command"].toString();
    if (cmd == "anatomy.handCheck" || cmd == "anatomy.handRepair" || cmd == "anatomy.footCheck" ||
        cmd == "anatomy.footRepair")
        return limbCommand(s, j);
    if (cmd == "anatomy.volume")
        return volumeBody(s, j);
    if (cmd == "anatomy.section")
        return sectionReport(s, j);
    if (cmd == "anatomy.polish" || cmd == "anatomy.diagnose")
        return polishBody(s, j);
    if (cmd == "anatomy.detail") {
        int level = j["level"].toInt(-1);
        require(nativeBody(s) && currentMaster(s) && level >= 0 && level <= 2,
                "Elige un nivel de cuerpo de 0 a 2");
        require(!j.contains("clear") || (j["clear"].isBool() && (level || !j["clear"].toBool())),
                "Solo se pueden borrar capas de detalle");
        if (j["clear"].toBool())
            s.anatomy.detail.at(level - 1).clear();
        s.anatomy.detailLevel = level;
        return {{"level", level}};
    }
    if (cmd == "anatomy.sculpt") {
        Scene study = bodyStudy(s);
        auto before = study.active();
        QList<float> mask;
        if (j.contains("region"))
            mask = bodyMask(before, s.anatomy.detailLevel, j["region"].toString());
        auto result = sculptCommand(study.active(), j, s.sym, mask);
        if (result["modified"].toInt())
            applyBodyStroke(s, before, study.active());
        return result;
    }
    if (cmd == "anatomy.create") {
        require(s.meshes.empty(), "Crea un proyecto vacío para añadir una base");
        auto profile = j["profile"].toString();
        require(profile == "male" || profile == "female", "Perfil de cuerpo desconocido");
        bool female = profile == "female";
        s.append(bodyMaster(female));
        if (female) {
            for (auto &p : s.active().points)
                p *= 1.68f / 1.8f;
            s.active().update();
        }
        bind(s, profile, 8, 50);
        s.axes = s.grid = false;
        s.edit = false;
        s.quad = false;
        execute(s, {{"command", "camera.set"}, {"view", "front"}});
        s.frame();
    } else if (cmd == "anatomy.refine") {
        require(nativeBody(s) && currentMaster(s),
                "Se requiere un cuerpo nativo sin ediciones manuales");
        auto master = bodyMaster(s.anatomy.profile == "female");
        require(s.meshes.first().faces == master.faces &&
                    s.anatomy.rest.first().size() == master.points.size(),
                "La topología del cuerpo no coincide");
        Scene next = s;
        auto &a = next.anatomy;
        for (auto &p : master.points)
            p *= a.height / 1.8f;
        a.detail = {};
        a.detailLevel = 0;
        a.rest[0] = master.points;
        evaluateBody(next, a.params);
        s = std::move(next);
    } else if (cmd == "anatomy.bind") {
        bind(s, "custom", j.value("heads").toDouble(8), j.value("legs").toDouble(50));
    } else if (cmd == "anatomy.set" || cmd == "anatomy.reset") {
        require(currentMaster(s), "La geometría cambió. Vincula la forma actual como nueva base.");
        J params = neutral(s.anatomy);
        if (cmd == "anatomy.set") {
            params = s.anatomy.params;
            require(j["values"].isObject(), "Falta el objeto values");
            auto edits = j["values"].toObject();
            for (auto it = edits.begin(); it != edits.end(); ++it)
                params[it.key()] = it.value();
        }
        evaluateBody(s, params);
    } else
        require(cmd == "anatomy.stats", "Comando de anatomía desconocido");
    auto &a = s.anatomy;
    return {{"level", a.detailLevel},
            {"profile", a.profile},
            {"values", a.params},
            {"current", currentMaster(s)},
            {"parts", a.rest.size()}};
}
} // namespace deylam
