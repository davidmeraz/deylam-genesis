#include "strands.h"
#include "identity.h"
#include "intelligence.h"
namespace deylam {
int firstLock(const Scene &s) { return s.meshes.size() - s.anatomy.hair.locks.size(); }
int selectedLock(const Scene &s) {
    int id = s.selection.object - firstLock(s);
    return id >= 0 && id < s.anatomy.hair.locks.size() ? id : -1;
}
namespace {
int number(J j, QString key, int lo, int hi) {
    int value = j[key].toInt(lo - 1);
    require(value >= lo && value <= hi, QString("Rango inválido en %1").arg(key));
    return value;
}
J options(const Hair &h) {
    return {
        {"length", h.length},         {"volume", h.volume},           {"wave", h.wave},
        {"color", h.color.name()},    {"crownVolume", h.crownVolume}, {"backVolume", h.backVolume},
        {"napeVolume", h.napeVolume}, {"sideVolume", h.sideVolume},   {"frontVolume", h.frontVolume}};
}
void settings(Hair &h, J edits) {
    J j = options(h);
    for (auto it = edits.begin(); it != edits.end(); ++it) {
        require(j.contains(it.key()), "Ajuste de cabello desconocido");
        j[it.key()] = it.value();
    }
    h.crownVolume = number(j, "crownVolume", 75, 125);
    h.backVolume = number(j, "backVolume", 75, 125);
    h.napeVolume = number(j, "napeVolume", 75, 125);
    h.frontVolume = number(j, "frontVolume", 75, 125);
    h.sideVolume = number(j, "sideVolume", 75, 125);
    h.length = number(j, "length", 65, 145);
    h.volume = number(j, "volume", 65, 145);
    h.wave = number(j, "wave", 0, 100);
    auto color = j["color"].toString();
    h.color = QColor(color);
    require(h.color.isValid() && color.size() == 7 && color.startsWith('#'), "Usa un color #RRGGBB");
}
J guideData(const Guide &g) {
    A points;
    for (auto p : g.points)
        points << arr(p);
    return {{"layer", g.layer},
            {"points", points},
            {"axis", arr(g.axis)},
            {"mirrored", g.mirrored},
            {"width", g.width},
            {"twist", g.twist},
            {"shade", g.shade},
            {"thickness", g.thickness},
            {"taper", g.taper},
            {"follow", g.follow},
            {"protected", g.protectedRoot},
            {"anchored", g.anchored}};
}
Guide parseGuide(J j) {
    Guide g;
    g.layer = j.contains("layer") ? number(j, "layer", 0, transitionLayer) : 0;
    g.width = number(j, "width", 2, 85);
    g.twist = number(j, "twist", -180, 180);
    g.shade = number(j, "shade", 55, 155);
    if (j.contains("thickness"))
        g.thickness = number(j, "thickness", 20, 140);
    if (j.contains("taper"))
        g.taper = number(j, "taper", -50, 80);
    if (j.contains("follow"))
        g.follow = number(j, "follow", 0, 100);
    require(!j.contains("mirrored") || j["mirrored"].isBool(), "Reflejo inválido");
    for (QString key : {"protected", "anchored"})
        require(!j.contains(key) || j[key].isBool(), "Marca de raíz inválida");
    g.protectedRoot = j["protected"].toBool();
    g.anchored = j["anchored"].toBool();
    g.mirrored = j["mirrored"].toBool();
    g.axis = vec(j["axis"]);
    require(g.axis.length() > .01f && g.axis.length() < 10, "Eje inválido");
    auto points = j["points"].toArray();
    require(points.size() >= 3 && points.size() <= 16, "Usa entre 3 y 16 puntos");
    for (auto item : points) {
        V pt = vec(item);
        require(pt.length() < 1000 && (g.points.empty() || pt.distanceToPoint(g.points.last()) >= 1),
                "Puntos demasiado próximos o fuera de rango");
        g.points << pt;
    }
    return g;
}
// Build a new set of editable guides from the main locks. The roots stay
// embedded, the middle lifts outward and the tips fan away from the parent.
int addLayer(Hair &h, const J &cmd) {
    QList<int> roots;
    int level = 1;
    for (int i = 0; i < h.locks.size(); ++i) {
        const auto &g = h.locks.at(i);
        if (g.layer < innerLayer)
            level = std::max(level, g.layer + 1);
        if (g.layer == 0 && g.width >= 10)
            roots << i;
    }
    require(!roots.empty() && level <= 3, "Se necesitan guías base y una capa libre");
    int count = cmd.contains("count") ? number(cmd, "count", 1, 32)
                                      : std::min({16, int(roots.size()), maxLocks - int(h.locks.size())});
    require(count > 0 && count <= roots.size() && h.locks.size() + count <= maxLocks,
            "Demasiados mechones para esta capa");
    int start = h.locks.size();
    for (int i = 0; i < count; ++i) {
        int k = roots[(i * roots.size() / count + level - 1) % roots.size()];
        auto g = h.locks.at(k);
        float sign = (i + level) % 2 ? 1.f : -1.f;
        float spread = g.width * (.43f + .11f * level);
        g.layer = level;
        g.width = std::max(3, qRound(g.width * (.39f - .05f * level)));
        g.shade = qBound(65, g.shade + (i % 3 == 1 ? -10 : 5 + 3 * level), 142);
        g.twist = qBound(-175, g.twist + int(sign * (13 + level * 6)), 175);
        for (int j = 1; j < g.points.size(); j++) {
            float t = float(j) / (g.points.size() - 1);
            auto &p = g.points[j];
            V normal = V(p.x(), std::max(0.f, p.y() - 124), p.z()).normalized();
            V tangent = V(normal.z(), 0, -normal.x()).normalized();
            float wave = std::sin(3.14159265f * t);
            p += normal * ((4 + 3 * level) * wave + (7 + 2 * level) * t * t) +
                 tangent * (sign * spread * t * (.7f + .32f * wave)) +
                 V(0, t * t * ((i % 4) * 5 - 4 + level * 3), 0);
        }
        h.locks << parseGuide(guideData(g));
    }
    return start;
}
void frame(Scene &s) {
    execute(s, {{"command", "identity.frame"}});
    auto &a = s.anatomy;
    float unit = headUnit(a), top = a.params["height"].toDouble() * .01 + 45 * unit,
          bottom = top - 310 * unit;
    float extent = 0;
    for (int i = firstLock(s); i < s.meshes.size(); i++)
        for (auto pt : s.meshes.at(i).points) {
            top = std::max(top, pt.y());
            bottom = std::min(bottom, pt.y());
            extent = std::max(extent, std::abs(pt.x()));
        }
    s.cam.target = V(0, (top + bottom) / 2, 0);
    s.cam.span = std::max(top - bottom, 2 * extent) * 1.15f;
}
void replace(Scene &s, int id, Mesh m) {
    auto &a = s.anatomy;
    m.visible = s.meshes.at(id).visible;
    m.update();
    a.evaluated[id] = a.rest[id] = m.points;
    s.meshes[id] = std::move(m);
}
// Brush in evaluated 3D space, then invert the global hair modifiers at
// each knot. Roots never move, even in overlapping layers.
int comb(Scene &s, int index, const J &j) {
    auto &a = s.anatomy;
    auto &locks = a.hair.locks;
    int knot = number(j, "knot", 1, locks.at(index).points.size() - 1);
    float radius = number(j, "radius", 1, 160) * headUnit(a);
    V delta = vec(j["delta"]) * headUnit(a);
    if (delta.isNull())
        return 0;
    V center = guidePoints(a, index).at(knot);
    int layer = locks.at(index).layer, changed = 0;
    for (int i = 0; i < locks.size(); ++i) {
        if (locks.at(i).protectedRoot || locks.at(i).layer != layer ||
            !s.meshes.at(firstLock(s) + i).visible)
            continue;
        auto pts = guidePoints(a, i);
        auto g = locks.at(i);
        for (int k = 1; k < pts.size(); ++k) {
            float r = pts[k].distanceToPoint(center) / radius;
            if (r >= 1)
                continue;
            float weight = (1 - r) * (1 - r) * (1 + 2 * r);
            g.points[k] = guidePosition(a, i, k, pts[k] + delta * weight);
        }
        if (g == locks.at(i))
            continue;
        locks[i] = parseGuide(guideData(g));
        replace(s, firstLock(s) + i, lockMesh(a, i));
        ++changed;
    }
    return changed;
}
} // namespace
J hairData(const Hair &h) {
    A list;
    for (const auto &g : h.locks)
        list << guideData(g);
    return {{"style", h.style}, {"values", options(h)}, {"guides", list}};
}
Hair readHair(const J &j) {
    Hair h;
    h.style = j["style"].toString();
    require(QStringList{"short", "long", "bob"}.contains(h.style) && j["values"].isObject(),
            "Peinado inválido");
    settings(h, j["values"].toObject());
    auto list = j["guides"].toArray();
    require(list.size() > 0 && list.size() <= maxLocks, "Cantidad de guías inválida");
    for (auto item : list)
        h.locks << parseGuide(item.toObject());
    return h;
}
void rebuildHair(Scene &s, int previousCount) {
    auto &a = s.anatomy;
    int count = s.meshes.size() - (previousCount ? previousCount + 1 : 0);
    int active = s.selection.object;
    QSet<QString> hidden;
    for (int i = count; i < s.meshes.size(); i++)
        if (!s.meshes.at(i).visible)
            hidden.insert(s.meshes.at(i).name);
    s.meshes.resize(count);
    a.rest.resize(count);
    a.evaluated.resize(count);
    a.transforms.resize(count);
    auto append = [&](Mesh m) {
        m.visible = !hidden.contains(m.name);
        a.rest << m.points;
        a.evaluated << m.points;
        a.transforms << m.transform.matrix();
        s.append(std::move(m));
    };
    if (!a.hair.locks.empty()) {
        append(hairCap(a));
        for (int i = 0; i < a.hair.locks.size(); i++)
            append(lockMesh(a, i));
    }
    s.selection = {active >= 0 && active < s.meshes.size() ? active : 0, {}};
    s.edit = false;
}
J strandsCommand(Scene &s, const J &j) {
    auto cmd = j["command"].toString();
    const auto &old = s.anatomy.hair;
    int n = old.locks.size();
    if (cmd == "strands.compare")
        return compareHair(s);
    if (cmd == "strands.stats") {
        J result{{"style", old.style},
                 {"count", n},
                 {"values", options(old)},
                 {"current", n > 0 && currentMaster(s)}};
        if (j.contains("index"))
            result["guide"] = guideData(old.locks[number(j, "index", 0, n - 1)]);
        return result;
    }
    Scene next = s;
    if (cmd == "strands.create" && next.meshes.empty())
        identityCommand(next, {{"command", "identity.create"}, {"profile", j["profile"]}});
    require(nativeBody(next) && currentMaster(next), "Usa un cuerpo nativo sin cambios manuales");
    if (cmd == "strands.coverage" || cmd == "strands.fill") {
        require(!j.contains("preview") || j["preview"].isBool(), "preview debe ser booleano");
        auto result = scalpCoverage(next, j);
        if (!j["preview"].toBool() && result["changed"].toInt())
            s = std::move(next);
        return result;
    }
    if (cmd == "strands.anchor" || cmd == "strands.fit" || cmd == "strands.hairline" ||
        cmd == "strands.diagnose") {
        require(!j.contains("preview") || j["preview"].isBool(), "preview debe ser booleano");
        auto result = fitRoots(next, j);
        if (cmd != "strands.diagnose" && !j["preview"].toBool())
            s = std::move(next);
        return result;
    }
    if (cmd == "strands.references") {
        for (QString side : {"front", "side", "back", "top"})
            next.refs.remove("mask_hair_" + side);
        const auto sheet = readPlate(j["path"].toString());
        const int split = j.contains("splitY") ? number(j, "splitY", 10, 90) : 50;
        const int x = sheet.width() / 2, y = qRound(sheet.height() * split / 100.);
        require(x > 0 && y > 0 && y < sheet.height(), "La lámina debe contener cuatro vistas");
        const float unit = headUnit(s.anatomy);
        const float crown = s.anatomy.params["height"].toDouble() * .01f;
        auto add = [&](QString key, QRect area) {
            Reference r;
            r.image = sheet.copy(area);
            require(!r.image.isNull(), "No se pudo extraer la vista de cabello");
            r.height = 350 * unit * area.height() / area.width();
            r.anchor = {0, crown - 110 * unit, 0};
            next.refs["hair_" + key] = r;
        };
        add("front", {0, 0, x, y});
        add("side", {x, 0, sheet.width() - x, y});
        add("back", {0, y, x, sheet.height() - y});
        add("top", {x, y, sheet.width() - x, sheet.height() - y});
        s.refs = std::move(next.refs);
        return {};
    }
    if (cmd == "strands.align") {
        QString key = "hair_" + j["view"].toString();
        require(s.refs.contains(key), "Falta la referencia del cabello");
        auto r = s.refs.value(key);
        r.scale = number(j, "scale", 50, 160) * .01f;
        r.x = number(j, "x", -50, 50) * .01f;
        r.y = number(j, "y", -50, 50) * .01f;
        s.refs[key] = r;
        return {};
    }
    if (cmd == "strands.frame") {
        frame(next);
        if (j.contains("view"))
            execute(next, {{"command", "camera.set"}, {"view", j["view"]}});
        s.cam = next.cam;
        s.style = next.style;
        s.quad = next.quad;
        return {};
    }
    Hair &h = next.anatomy.hair;
    int index = -1;
    bool single = false;
    if (cmd == "strands.create") {
        for (int i = firstLock(next) - 1; n && i < next.meshes.size(); ++i)
            next.meshes[i].visible = true;
        h = hairstyle(j["style"].toString());
        index = 0;
    } else {
        require(n > 0, "Crea un peinado primero");
        if (cmd == "strands.clear")
            h = {};
        else if (cmd == "strands.set") {
            require(j["values"].isObject(), "Falta values");
            settings(h, j["values"].toObject());
            index = selectedLock(next);
        } else if (cmd == "strands.layer") {
            index = addLayer(h, j);
        } else if (cmd == "strands.add") {
            J data = guideData({});
            for (auto key :
                 {"points", "width", "axis", "twist", "shade", "thickness", "taper", "follow"})
                if (j.contains(key))
                    data[key] = j[key];
            h.locks << parseGuide(data);
            index = n;
        } else {
            index = number(j, "index", 0, n - 1);
            if (cmd == "strands.comb") {
                int changed = comb(next, index, j);
                next.selection = {firstLock(next) + index, {}};
                next.edit = false;
                s = std::move(next);
                return {{"index", index}, {"changed", changed}};
            } else if (cmd == "strands.profile") {
                auto source = h.locks.at(index);
                for (auto &g : h.locks) {
                    if (g.protectedRoot || g.layer != source.layer)
                        continue;
                    g.thickness = source.thickness;
                    g.taper = source.taper;
                    g.follow = source.follow;
                }
            } else if (cmd == "strands.remove") {
                // Visibility follows the guide when numbered meshes are compacted.
                for (int k = firstLock(next) + index; k + 1 < next.meshes.size(); k++)
                    next.meshes[k].visible = next.meshes.at(k + 1).visible;
                h.locks.removeAt(index);
                if (n == 1)
                    h = {};
                index = qMin(index, n - 2);
            } else if (cmd == "strands.duplicate" || cmd == "strands.mirror") {
                auto g = h.locks.at(index);
                bool mirror = cmd == "strands.mirror";
                for (auto &p : g.points)
                    p.setX(mirror ? -p.x() : p.x() + 8);
                if (mirror) {
                    g.mirrored = !g.mirrored;
                    g.axis.setX(-g.axis.x());
                    g.twist = -g.twist;
                }
                h.locks << parseGuide(guideData(g));
                index = n;
            } else {
                require(cmd == "strands.edit" && j["values"].isObject(),
                        "Se espera strands.edit con values");
                auto data = guideData(h.locks.at(index));
                auto edits = j["values"].toObject();
                for (auto it = edits.begin(); it != edits.end(); ++it) {
                    require(it.key() != "anchored" && data.contains(it.key()) && it.key() != "layer",
                            "Propiedad de guía desconocida");
                    data[it.key()] = it.value();
                }
                h.locks[index] = parseGuide(data);
                single = true;
            }
        }
    }
    require(h.locks.size() <= maxLocks, QString("Máximo de %1 guías").arg(maxLocks));
    if (single)
        replace(next, firstLock(next) + index, lockMesh(next.anatomy, index));
    else
        rebuildHair(next, n);
    if (index >= 0)
        next.selection = {firstLock(next) + index, {}};
    if (cmd == "strands.create")
        frame(next);
    next.edit = false;
    s = std::move(next);
    return {{"index", index}, {"count", s.anatomy.hair.locks.size()}};
}
} // namespace deylam
