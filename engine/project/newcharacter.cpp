#include "project/newcharacter.h"
#include "appearance/identity.h"
#include "project/pieces.h"
namespace deylam {
namespace {
constexpr QStringView stylePrefix = u"style:";
void add(Scene &s, const QString &kind, const QString &part, const char *command) {
    if (part.isEmpty())
        return;
    if (part == "none") {
        require(command, "Un personaje necesita colores");
        if (hasPiece(s, kind))
            execute(s, {{"command", QString(command) + ".clear"}});
    } else if (part.startsWith(stylePrefix)) {
        require(command, "Esta parte no tiene estilos incluidos");
        const auto style = part.mid(stylePrefix.size());
        if (kind != "face")
            return execute(s, {{"command", QString(command) + ".create"}, {"style", style}}), void();
        require(style == "base", "Rostro incluido desconocido");
        execute(s, {{"command", QString(command) + (hasPiece(s, kind) ? ".reset" : ".create")}});
    } else {
        const auto piece = readPiece(part);
        require(piece.kind == kind, "La pieza elegida no corresponde a esa parte");
        applyPiece(s, piece);
    }
}
} // namespace
Scene characterBase(const QString &base, bool withFace) {
    Scene s;
    if (base == "male" || base == "female")
        execute(s, {{"command", "anatomy.create"}, {"profile", base}});
    else {
        s = load(base);
        require(nativeBody(s) && currentMaster(s),
                "La base necesita un cuerpo nativo sin cambios manuales en la malla");
        s.refs.clear();
        if (!withFace && !s.anatomy.identity.isEmpty())
            execute(s, {{"command", "identity.clear"}});
    }
    return s;
}
Scene buildCharacter(const CharacterPlan &plan, const Scene &base) {
    Scene s = base;
    add(s, "face", plan.face, "identity");
    add(s, "hair", plan.hair, "strands");
    add(s, "outfit", plan.outfit, "atelier");
    add(s, "colors", plan.colors, nullptr);
    // A color for a part that the character does not have is ignored.
    auto palette = plan.palette;
    if (s.anatomy.hair.locks.empty())
        palette.remove("hair");
    if (s.anatomy.outfit.isEmpty())
        palette.remove("outfit");
    if (!palette.isEmpty())
        applyPiece(s, {"colors", "Paleta", palette, {}});
    for (const auto &clip : plan.clips) {
        const auto piece = readPiece(clip);
        require(piece.kind == "clip", "La pieza elegida no es una animación");
        applyPiece(s, piece);
    }
    s.selection = {0, {}};
    s.edit = false;
    execute(s, {{"command", "celestial.frame"}, {"region", "full"}});
    return s;
}
J characterCommand(Scene &s, const J &j) {
    require(j["command"] == "character.create", "Comando de personaje desconocido");
    require(s.meshes.isEmpty(), "Abre un proyecto nuevo antes de crear el personaje");
    CharacterPlan plan;
    plan.base = j["base"].toString("male");
    plan.face = j["face"].toString();
    plan.hair = j["hair"].toString();
    plan.outfit = j["outfit"].toString();
    plan.colors = j["colors"].toString();
    plan.palette = j["palette"].toObject();
    for (const auto &clip : j["clips"].toArray())
        plan.clips << clip.toString();
    const auto base = characterBase(plan.base, true);
    if (plan.face.isEmpty() && base.anatomy.identity.isEmpty())
        plan.face = "style:base"; // A command always gave a face
    s = buildCharacter(plan, base);
    return s.stats();
}
} // namespace deylam
