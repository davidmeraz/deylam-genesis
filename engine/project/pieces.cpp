#include "project/formats.h"
#include "project/pieces.h"
#include "wardrobe/atelier.h"
#include "appearance/identity.h"
#include "animation/motion.h"
#include "appearance/strands.h"
#include "anatomy/osteology.h"
#include <QBuffer>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
namespace deylam {
namespace {
constexpr const char *faceColors[] = {"skinColor", "irisColor", "inkColor"};
constexpr qint64 maxPiece = 64 * 1024 * 1024;
QString pieceName(const QString &text) {
    const auto name = text.trimmed();
    require(!name.isEmpty() && name.size() <= 60, "El nombre de la pieza admite de 1 a 60 caracteres");
    require(std::ranges::none_of(name, [](QChar c) { return c.category() == QChar::Other_Control; }),
            "El nombre de la pieza ocupa una sola línea");
    return name;
}
void set(Scene &s, const QString &command, const J &values) {
    execute(s, {{"command", command}, {"values", values}});
}
// Materials chosen by hand travel with the meshes that wear them.
J finishesOf(const Scene &s, const QString &prefix) {
    J found;
    for (auto it = s.materials.begin(); it != s.materials.end(); ++it)
        if (it.key().startsWith(prefix))
            found[it.key()] = it.value();
    return found;
}
void applyFinishes(Scene &s, const J &finishes, const QString &prefix) {
    for (const auto &key : s.materials.keys())
        if (key.startsWith(prefix))
            s.materials.remove(key);
    for (auto it = finishes.begin(); it != finishes.end(); ++it) {
        require(it.key().startsWith(prefix), "Material inválido en la pieza");
        if (std::ranges::contains(std::as_const(s.meshes), it.key(), &Mesh::name))
            execute(s, {{"command", "celestial.material"}, {"object", it.key()}, {"values", it.value()}});
    }
}
void applyFace(Scene &s, const J &data) {
    if (s.anatomy.identity.isEmpty())
        execute(s, {{"command", "identity.create"}});
    auto values = data["identity"].toObject();
    require(!values.isEmpty(), "Rostro inválido");
    // The skin covers the whole body, and the sculpted head belongs to it.
    values.remove("skinColor");
    values.remove("useSculptedHead");
    for (const auto &t : traits)
        if (!values.contains(t.key))
            values[t.key] = t.initial;
    set(s, "identity.set", values);
}
void applyHair(Scene &s, const J &data) {
    const int previous = s.anatomy.hair.locks.size();
    s.anatomy.hair = readHair(data["hair"].toObject());
    rebuildHair(s, previous);
    refitRoots(s);
    if (s.anatomy.hair.style == "vivo" && !s.motion.clip.isEmpty())
        s.motion.physics = s.motion.secondaryDynamics = true;
    applyFinishes(s, data["materials"].toObject(), "Hair.");
}
void applyOutfit(Scene &s, const J &data) {
    auto values = data["outfit"].toObject();
    execute(s, {{"command", "atelier.create"}, {"style", values.take("style")}});
    set(s, "atelier.set", values);
    applyFinishes(s, data["materials"].toObject(), "Wear.");
}
int applyColors(Scene &s, const J &data) {
    int applied = 0;
    J face, dyed;
    for (auto key : faceColors)
        if (data.contains(key) && !s.anatomy.identity.isEmpty())
            face[key] = data[key];
    for (auto key : dyes)
        if (data["outfit"].toObject().contains(key) && s.anatomy.outfit.contains(key))
            dyed[key] = data["outfit"][key];
    if (!face.isEmpty())
        set(s, "identity.set", face), ++applied;
    else if (data.contains("skinColor") && s.anatomy.identity.isEmpty()) {
        // Without a face, the skin waits on the body for it.
        const QColor skin(data["skinColor"].toString());
        require(skin.isValid(), "Color de piel inválido");
        s.meshes.first().color = skin, ++applied;
    }
    if (!dyed.isEmpty())
        set(s, "atelier.set", dyed), ++applied;
    if (data.contains("hair") && !s.anatomy.hair.locks.empty())
        set(s, "strands.set", {{"color", data["hair"]}}), ++applied;
    return applied;
}
QString applyClip(Scene &s, const J &data, const QString &name) {
    require(motionReady(s), "La animación requiere un cuerpo nativo activo");
    auto motion = readMotion(data["motion"].toObject());
    require(duration(motion) > 0, "Animación inválida");
    // Joints follow the body that receives the clip.
    motion.rig.pivots.clear();
    motion.rig.autoFit = true;
    auto unique = name;
    for (int n = 2; s.clips.contains(unique); ++n)
        unique = QString("%1 %2").arg(name.left(56)).arg(n);
    // The clip on screen stays, because it can be unsaved.
    const bool empty = !duration(s.motion);
    if (empty) {
        s.motion = motion;
        s.clipName.clear();
        execute(s, {{"command", "motion.store"}, {"name", unique}});
    } else {
        require(s.clips.size() < 64, "Demasiadas animaciones guardadas");
        s.clips[unique] = motion;
    }
    return unique;
}
} // namespace
QString pieceSuffix(const QString &kind) {
    for (const auto &item : pieceKinds)
        if (item.key == kind)
            return item.suffix;
    throw std::runtime_error("Tipo de pieza desconocido");
}
static void checkSuffix(const QString &path, const QString &kind) {
    const auto expected = pieceSuffix(kind);
    const auto suffix = QFileInfo(path).suffix().toLower();
    require(suffix == "dgpiece" || suffix == expected, "Extensión incorrecta para esta pieza. Usa ." + expected);
}
bool hasPiece(const Scene &s, const QString &kind) {
    const auto &a = s.anatomy;
    if (kind == "material")
        return s.selection.object >= 0 && s.selection.object < s.meshes.size();
    if (kind == "texture")
        return !s.refs.value("front").image.isNull();
    if (kind == "rig")
        return motionReady(s);
    if (kind == "face" || kind == "colors")
        return !a.identity.isEmpty();
    if (kind == "hair")
        return !a.hair.locks.empty();
    if (kind == "outfit")
        return !a.outfit.isEmpty();
    return kind == "clip" && duration(s.motion) > 0;
}
Piece takePiece(const Scene &s, const QString &kind, const QString &name) {
    require(std::ranges::any_of(pieceKinds, [&](const auto &k) { return kind == k.key; }),
            "Tipo de pieza desconocido");
    require(hasPiece(s, kind), "El personaje no tiene esa pieza");
    const auto &a = s.anatomy;
    Piece piece{kind, pieceName(name), {}, {}};
    if (kind == "material") {
        const auto &mesh = s.meshes.at(s.selection.object);
        piece.data = {{"color", mesh.color.name(QColor::HexArgb)}, {"finish", s.materials.value(mesh.name).toObject()}};
    } else if (kind == "texture") {
        QBuffer png;
        require(png.open(QIODevice::WriteOnly) && s.refs.value("front").image.save(&png, "PNG"), "Error PNG");
        piece.data = {{"png", QString::fromLatin1(png.data().toBase64())}};
    } else if (kind == "rig")
        piece.data = {{"rig", rigData(s.motion.rig)}};
    else if (kind == "face")
        piece.data = {{"identity", a.identity}};
    else if (kind == "hair")
        piece.data = {{"hair", hairData(a.hair)}, {"materials", finishesOf(s, "Hair.")}};
    else if (kind == "outfit")
        piece.data = {{"outfit", a.outfit}, {"materials", finishesOf(s, "Wear.")}};
    else if (kind == "clip")
        piece.data = {{"motion", motionData(s.motion)}};
    else {
        for (auto key : faceColors)
            piece.data[key] = a.identity[key];
        if (!a.hair.locks.empty())
            piece.data["hair"] = a.hair.color.name();
        J worn;
        for (auto key : dyes)
            if (a.outfit.contains(key))
                worn[key] = a.outfit[key];
        if (!worn.isEmpty())
            piece.data["outfit"] = worn;
    }
    return piece;
}
J applyPiece(Scene &s, const Piece &piece) {
    Scene next = s;
    if (piece.kind == "material") {
        const QColor color(piece.data["color"].toString());
        require(color.isValid() && piece.data["finish"].isObject(), "Material inválido");
        const auto object = next.active().name;
        next.active().color = color;
        next.materials.remove(object);
        const auto finish = piece.data["finish"].toObject();
        if (!finish.isEmpty())
            execute(next, {{"command", "celestial.material"}, {"object", object}, {"values", finish}});
    } else if (piece.kind == "texture") {
        const auto bytes = QByteArray::fromBase64(piece.data["png"].toString().toLatin1());
        QImage image;
        require(image.loadFromData(bytes, "PNG"), "Textura inválida");
        auto &ref = next.refs["front"];
        if (ref.image.isNull()) {
            ref.anchor = s.cam.target;
            ref.height = s.cam.span / 1.28f;
        }
        ref.image = image;
    } else {
        require(motionReady(s), "La pieza necesita un cuerpo nativo sin cambios manuales");
    }
    auto name = piece.name;
    if (piece.kind == "material" || piece.kind == "texture") {
        s = std::move(next);
        return {{"kind", piece.kind}, {"name", name}};
    }
    if (piece.kind == "rig") {
        const auto rig = piece.data["rig"].toObject();
        require(!rig.isEmpty(), "Esqueleto inválido");
        next.motion.rig = readRig(rig);
    } else if (piece.kind == "face")
        applyFace(next, piece.data);
    else if (piece.kind == "hair")
        applyHair(next, piece.data);
    else if (piece.kind == "outfit")
        applyOutfit(next, piece.data);
    else if (piece.kind == "colors")
        require(applyColors(next, piece.data), "El personaje no tiene dónde aplicar esos colores");
    else if (piece.kind == "clip")
        name = applyClip(next, piece.data, piece.name);
    else
        require(false, "Tipo de pieza desconocido");
    // Building a part frames it and selects it. The view does not change here.
    next.cam = s.cam;
    next.quad = s.quad;
    next.style = s.style;
    next.selection = {0, {}};
    next.edit = false;
    s = std::move(next);
    return {{"kind", piece.kind}, {"name", name}};
}
void writePiece(const Piece &piece, const QString &path) {
    checkSuffix(path, piece.kind);
    QSaveFile file(path);
    const auto bytes = QJsonDocument(J{{"format", 1},
                                       {"kind", piece.kind},
                                       {"name", pieceName(piece.name)},
                                       {"data", piece.data},
                                       {"preview", QString::fromLatin1(piece.preview.toBase64())}})
                           .toJson(QJsonDocument::Compact);
    require(bytes.size() <= maxPiece, "La pieza supera los 64 MiB");
    require(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit(),
            file.errorString());
}
Piece readPiece(const QString &path) {
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), "No se pudo abrir la pieza");
    require(file.size() <= maxPiece, "La pieza supera los 64 MiB");
    const auto j = QJsonDocument::fromJson(file.readAll()).object();
    require(j["format"].toInt() == 1 && j["data"].isObject(), "Pieza dañada o de otra versión");
    const auto kind = j["kind"].toString();
    require(std::ranges::any_of(pieceKinds, [&](const auto &k) { return kind == k.key; }),
            "Tipo de pieza desconocido");
    checkSuffix(path, kind);
    return {kind, pieceName(j["name"].toString()), j["data"].toObject(),
            QByteArray::fromBase64(j["preview"].toString().toLatin1())};
}
J pieceCommand(Scene &s, const J &j) {
    const auto cmd = j["command"].toString(), path = j["path"].toString();
    if (cmd == "piece.apply")
        return applyPiece(s, readPiece(path));
    require(cmd == "piece.save", "Comando de pieza desconocido");
    const auto piece = takePiece(s, j["kind"].toString(), j["name"].toString());
    writePiece(piece, path);
    return {{"kind", piece.kind}, {"name", piece.name}};
}
} // namespace deylam
