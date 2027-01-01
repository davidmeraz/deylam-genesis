#include "project/formats.h"
#include "appearance/strands.h"
#include "session.h"
#include <QStandardPaths>
#include "anatomy/polish.h"
#include "anatomy/volume.h"
#include <QPainter>
#include "anatomy/anatomy.h"
#include "references/intelligence.h"
#include "animation/motion.h"
#include "anatomy/handvolume.h"
#include "anatomy/feet.h"
#include "anatomy/torso.h"
#include "anatomy/reach.h"
#include <QBuffer>
#include <QDir>
#include <QJsonDocument>

using namespace deylam;
namespace {
const QStringList edits{"anatomy.detail", "anatomy.sculpt",  "anatomy.create", "anatomy.refine",
                        "anatomy.set",    "identity.create", "identity.set",   "identity.expression", "identity.clear",
                        "strands.create", "strands.layer",   "strands.set",    "atelier.create",
                        "strands.edit", "strands.comb", "strands.profile", "strands.align",
                        "strands.fit", "strands.anchor", "strands.hairline", "strands.fill",
                        "atelier.set",    "celestial.apply", "celestial.set",  "celestial.material",
                        "motion.ik", "motion.removeIK", "motion.rig", "motion.pivot", "motion.preset",
                        "motion.create",  "motion.key", "motion.tangent",      "motion.set",     "motion.seek",
                        "motion.remove",  "motion.transfer", "motion.handPose", "motion.footPose",
                        "motion.store",   "motion.recall",   "motion.forget"};
A tools(bool attached) {
    A list;
    auto add = [&](QString name, QString description, J properties = J{}, A required = A{}) {
        J schema{{"type", "object"},
                 {"properties", properties},
                 {"required", required},
                 {"additionalProperties", false}};
        list.append(J{{"name", name}, {"description", description}, {"inputSchema", schema}});
    };
    const J str{{"type", "string"}}, profile{{"type", "string"}, {"enum", A{"male", "female"}}};
    const J body{{"type", "boolean"},
                 {"description", "Usar la base sin identidad y sus vistas independientes"}};
    add("genesis_hair_roots",
        "Mide raíces o cobertura frontal (coverage) y simula anchor, hairline, fit o fill sin editar.",
        {{"operation", J{{"type", "string"}, {"enum", A{"diagnose", "anchor", "hairline", "fit", "coverage", "fill"}}}},
         {"replaceFill", J{{"type", "boolean"}}},
         {"index", J{{"type", "integer"}, {"minimum", 0}, {"maximum", maxLocks - 1}}},
         {"lowerMm", J{{"type", "integer"}, {"minimum", -25}, {"maximum", 25}}},
         {"peakMm", J{{"type", "integer"}, {"minimum", 0}, {"maximum", 20}}},
         {"width", J{{"type", "integer"}, {"minimum", 75}, {"maximum", 125}}},
         {"coverage", J{{"type", "integer"}}},
         {"adhesion", J{{"type", "integer"}}}});
    add("genesis_inspect", "Consulta las mallas, referencias, anatomía y animación de esta sesión.");
    add("genesis_foot_rig", "Comprueba los pivotes y las alturas de apoyo en ambos pies sin editar.",
        {{"rest", J{{"type", "boolean"}}}, {"frame", J{{"type", "integer"}, {"minimum", 0}}},
         {"fraction", J{{"type", "number"}, {"minimum", 0}, {"exclusiveMaximum", 1}}}});
    add("genesis_motion_quality",
        "Revisa el clip sin editar. Mide apoyos, giros, pelvis, huesos y piel. Por defecto devuelve "
        "un resumen. Activa frames para ver cada cuadro.",
        {{"frames", J{{"type", "boolean"}}}});
    J views{{"body", body}};
    for (const auto &view : bodyViews)
        views[view] = str;
    add("genesis_views",
        "Carga frente, perfil izquierdo y espalda. Las demás vistas son opcionales: arriba (top), abajo "
        "(bottom), perfil derecho (sideRight) y tres cuartos (quarterFront, quarterBack). Rutas relativas "
        "a la carpeta de trabajo.",
        views, A::fromStringList(plateNames));
    add("genesis_head_sheet",
        "Carga un PNG o JPEG sin cabello en cuadrantes. Frente y espalda arriba, perfil y vista "
        "superior abajo. Conserva las vistas con cabello.",
        {{"path", str}}, {"path"});
    const J tpose{{"type", "boolean"},
                  {"description", "Levantar los brazos del modelo para medir dibujos en T"}};
    J comparisonOptions{{"body", body},
                        {"head", J{{"type", "boolean"},
                                   {"description", "Comparar sin cabello usando la lámina craneal"}}},
                        {"outfit", J{{"type", "boolean"}}},
                        {"motion", J{{"type", "boolean"}}},
                        {"tpose", tpose}};
    if (attached) {
        comparisonOptions["headNeck"] =
            J{{"type", "boolean"}, {"description", "Cabeza y cuello con los recortes del torso."}};
        comparisonOptions["torso"] =
            J{{"type", "boolean"}, {"description", "Siluetas del torso de frente, espalda y ambos perfiles disponibles."}};
        comparisonOptions["arms"] =
            J{{"type", "boolean"},
              {"description", "Brazo activo en T, por tramos en mm. PNG front, back, top y bottom."}};
        comparisonOptions["legs"] =
            J{{"type", "boolean"},
              {"description", "Piernas por tramos en mm. PNG front, back, side y sideRight."}};
        comparisonOptions["feet"] =
            J{{"type", "boolean"},
              {"description", "Pie activo. PNG de empeine, planta, perfil interno y externo."}};
        comparisonOptions["hands"] =
            J{{"type", "boolean"},
              {"description", "Mano activa en el espacio Manos. PNG de dorso, palma, perfil del pulgar "
                              "y perfil del meñique."}};
        comparisonOptions["show"] =
            J{{"type", "boolean"}, {"description", "Mostrar en el panel Comparación"}};
    }
    comparisonOptions["hair"] =
        J{{"type", "boolean"}, {"description", "Compara el cabello visible en las cuatro vistas."}};
    add("genesis_compare",
        "Compara el modelo con cada vista cargada. Devuelve los PNG en el orden front, side, back, top, "
        "sideRight, bottom, quarterFront y quarterBack, el porcentaje de intersección sobre unión y el "
        "error medio en milímetros. Turquesa solo modelo, coral solo referencia. Usa tpose si el informe "
        "indica referenceTpose.",
        comparisonOptions);
    add("genesis_analyze", "Estima proporciones en las tres vistas sin modificar la escena.",
        {{"profile", profile}, {"body", body}});
    add("genesis_fit",
        "Crea o ajusta un cuerpo editable. height en cm, strength en porcentaje. pose añade un clip de "
        "referencia si no hay otro.",
        {{"profile", profile},
         {"body", body},
         {"height", J{{"type", "number"}, {"minimum", 130}, {"maximum", 220}}},
         {"strength", J{{"type", "integer"}, {"minimum", 0}, {"maximum", 100}}},
         {"pose", J{{"type", "boolean"}}}});
    add("genesis_refine",
        "Afina la base editable por regiones en la pose actual. preview calcula las puntuaciones sin "
        "editar. head usa la lámina sin cabello. top ajusta los brazos.",
        {{"body", body},
         {"region",
          J{{"type", "string"}, {"enum", A{"all", "torso", "arms", "legs", "head", "shoulders"}}}},
         {"iterations", J{{"type", "integer"}, {"minimum", 1}, {"maximum", 6}}},
         {"strength", J{{"type", "integer"}, {"minimum", 1}, {"maximum", 100}}},
         {"top", J{{"type", "boolean"}}},
         {"motion", J{{"type", "boolean"}}},
         {"tpose", tpose},
         {"preview", J{{"type", "boolean"}}}});
    J region{{"type", "string"}, {"enum", A::fromStringList(bodyRegions)}};
    add("genesis_diagnose",
        "Mide el relieve de la región en reposo y la irregularidad según ocho direcciones.",
        {{"region", region}});
    J polish{{"region", region},
             {"strength", J{{"type", "integer"}, {"minimum", 0}, {"maximum", 100}}},
             {"definition", J{{"type", "integer"}, {"minimum", -100}, {"maximum", 100}}},
             {"iterations", J{{"type", "integer"}, {"minimum", 1}, {"maximum", 8}}},
             {"preview", J{{"type", "boolean"}, {"default", true}}},
             {"protect", J{{"type", "boolean"}, {"default", true}}}};
    if (attached) {
        polish["review"] =
            J{{"type", "boolean"}, {"description", "Ocho pares de capturas antes y después en Cuerpo"}};
        add("genesis_turntable",
            "Captura ocho PNG ortográficos del visor a intervalos de 45 grados y restaura la cámara.");
    }
    add("genesis_polish",
        "Simula el pulido por defecto. Usa preview=false para aplicar y protect=true para rechazar "
        "retrocesos.",
        polish);
    auto volume = polish;
    volume.remove("definition");
    volume.remove("protect");
    volume["strength"] = J{{"type", "integer"}, {"minimum", 1}, {"maximum", 100}};
    volume["fuse"] = J{{"type", "boolean"}};
    volume["structure"] = J{{"type", "boolean"}};
    volume["jawShadow"] = J{{"type", "integer"}, {"minimum", 0}, {"maximum", 100}};
    for (auto key : jawControls)
        volume[key] = J{{"type", "integer"}, {"minimum", -100}, {"maximum", 100}};
    volume["separate"] = J{{"type", "boolean"}};
    for (auto key :
         {"jawEdge", "jawAngle", "chinTaper", "underChin", "border", "recess", "throat", "muscle"})
        volume[key] = J{{"type", "integer"}, {"minimum", 0}, {"maximum", 100}};
    for (auto key : {"chinProjection", "chinHeight", "chinRoundness", "chinDefinition", "jawBlend",
                     "jawUnderside", "cheekProjection", "cheekPlane"})
        volume[key] = J{{"type", "integer"}, {"minimum", -100}, {"maximum", 100}};
    add("genesis_volume",
        "Simula un suavizado con conservación de volumen. En neckBase fusiona la garganta por defecto. "
        "En jaw elige structure=true para las cinco capas, fuse=true para contorno o separate=true para "
        "separar el cuello. "
        "En chin usa fuse=true para ajustar el perfil del mentón. "
        "En headNeck usa fuse=true para ajustar los pómulos y planos de la mandíbula.",
        volume);
    add("genesis_section",
        "Usa heightMm para un corte horizontal u offsetMm para un corte sagital de mandíbula en "
        "milímetros.",
        {{"heightMm", J{{"type", "number"}}},
         {"offsetMm", J{{"type", "number"}, {"minimum", -35}, {"maximum", 35}}}});
    add("genesis_edit",
        "Aplica en orden de 1 a 16 comandos de Genesis. Se descartan todos los cambios si uno falla.",
        {{"commands",
          J{{"type", "array"},
            {"minItems", 1},
            {"maxItems", 16},
            {"items",
             J{{"type", "object"},
               {"properties", J{{"command", J{{"type", "string"}, {"enum", A::fromStringList(edits)}}}}},
               {"required", A{"command"}}}}}}},
        {"commands"});
    add("genesis_open", "Reemplaza la escena de esta sesión por un documento local .dgp, .dgs, .dgc, .dgx, .dgo o .dgen.",
        {{"path", str}}, {"path"});
    add("genesis_save", "Guarda un documento .dgp, .dgs, .dgc, .dgx, .dgo o .dgen nuevo sin sobrescribir archivos.", {{"path", str}},
        {"path"});
    add("genesis_export", "Escribe un GLB nuevo. Usa animated para incluir el clip Motion, y además allClips para todas las animaciones guardadas.",
        {{"path", str}, {"bodyOnly", J{{"type", "boolean"}}}, {"animated", J{{"type", "boolean"}}}, {"allClips", J{{"type", "boolean"}}}},
        {"path"});
    add("genesis_piece",
        "Guarda o aplica una pieza: hair .dgh, outfit .dgw, clip .dga, rig .dgr, material .dgm, texture .dgt, face y colors .dgpiece.",
        {{"operation", J{{"type", "string"}, {"enum", A{"save", "apply"}}}},
         {"path", str},
         {"kind", J{{"type", "string"}, {"enum", A{"face", "hair", "outfit", "colors", "clip", "rig", "material", "texture"}}}},
         {"name", str}},
        {"operation", "path"});
    if (attached) {
        add("genesis_capture", "Devuelve un PNG del visor actual del editor, sin guardar archivos.");
        add("genesis_view", "Encuadra la escena en el editor sin modificar la geometría.",
            {{"reliefMap", J{{"type", "boolean"}}},
             {"workspace", J{{"type", "string"},
                             {"enum", A{"body", "torso", "headNeck", "arms", "hands", "legs", "feet", "face", "hair", "expression", "outfit",
                                        "material", "rig", "animation", "preview", "objects", "characters"}}}},
             {"headNeckView", J{{"type", "string"}, {"enum", A::fromStringList(torsoViews)}}},
             {"headNeckOverlay", J{{"type", "boolean"}}},
             {"torsoView", J{{"type", "string"}, {"enum", A::fromStringList(torsoViews)}}},
             {"torsoOverlay", J{{"type", "boolean"}}},
             {"armsSide", J{{"type", "string"}, {"enum", A{"left", "right"}}}},
             {"armsView", J{{"type", "string"}, {"enum", A::fromStringList(armViews)}}},
             {"armsOverlay", J{{"type", "boolean"}, {"description", "Solo se ve en la pose del dibujo."}}},
             {"legsView", J{{"type", "string"}, {"enum", A::fromStringList(torsoViews)}}},
             {"legsOverlay", J{{"type", "boolean"}, {"description", "Solo se ve de pie."}}},
             {"footSide", J{{"type", "string"}, {"enum", A{"left", "right"}}}},
             {"footView",
              J{{"type", "string"}, {"enum", A::fromStringList(footViews + footVolumeViews)}}},
             {"footSlice",
              J{{"type", "integer"},
                {"minimum", 5},
                {"maximum", 98},
                {"description", "Corte desde el talón en porcentaje de la longitud del pie."}}},
             {"footOverlay", J{{"type", "boolean"}}},
             {"handSide", J{{"type", "string"}, {"enum", A{"left", "right"}}}},
             {"handView", J{{"type", "string"}, {"enum", A::fromStringList(handViews + volumeViews)}}},
             {"handSlice", J{{"type", "integer"},
                             {"minimum", 5},
                             {"maximum", 98},
                             {"description", "Activa Volumen. Corte desde la muñeca en porcentaje de la "
                                             "longitud de la mano en reposo."}}},
             {"handOverlay", J{{"type", "boolean"}}},
             {"legTest", J{{"type", "string"},
                           {"enum", A::fromStringList(legTests)},
                           {"description", "Prueba temporal en Cuerpo. normal restaura la vista."}}},
             {"armTest", J{{"type", "string"},
                           {"enum", A::fromStringList(armTests)},
                           {"description", "Prueba temporal en Cuerpo. normal restaura la vista."}}},
             {"bodyPose",
              J{{"type", "boolean"},
                {"description", "Mostrar la pose del clip en Cuerpo. Escultura usa reposo"}}},
             {"faceOverlay", J{{"type", "boolean"}}},
             {"hideHair", J{{"type", "boolean"}, {"description", "Ocultar el pelo solo en el visor"}}},
             {"hairXray", J{{"type", "string"}, {"enum", A{"off", "character", "hair"}},
                            {"description", "Transparencia de inspección en Cabello"}}},
             {"xrayOpacity", J{{"type", "integer"}, {"minimum", 5}, {"maximum", 95}}},
             {"hairOnly", J{{"type", "boolean"}, {"description", "Aislar el peinado en Cabello"}}},
             {"region",
              J{{"type", "string"},
                {"enum", A{"current", "full", "portrait", "face", "shoulders", "neckBase", "pelvis",
                           "legs", "handLeft", "handRight", "footLeft", "footRight"}}}},
             {"view", J{{"type", "string"}, {"enum", A{"front", "side", "sideRight", "back", "top", "orbit"}}}}});
    }
    return list;
}
J error(QJsonValue id, int code, QString message) {
    return {{"jsonrpc", "2.0"}, {"id", id}, {"error", J{{"code", code}, {"message", message}}}};
}
class Session {
    QDir root;
    Scene scene;
    PreviewStep publish;
    EditorHooks editor;
    McpHandler forward;
    bool initialized = false, ready = false;
    QString path(QString relative, QStringList suffixes, bool output = false) const {
        require(!relative.isEmpty() && QDir::isRelativePath(relative) &&
                    !relative.contains(QChar::Null) && !relative.split('/').contains(".."),
                "Usa una ruta relativa dentro de la carpeta de trabajo");
        QFileInfo file(root.filePath(relative));
        require(suffixes.contains(file.suffix().toLower()), "Extensión no admitida");
        auto parent = file.dir().canonicalPath();
        require(!parent.isEmpty() && (parent == root.path() || parent.startsWith(root.path() + "/")) &&
                    !file.isSymLink(),
                "Carpeta inexistente o fuera del espacio de trabajo");
        if (output)
            require(!file.exists(), "El destino ya existe");
        else
            require(file.isFile(), "Falta el archivo");
        return QDir(parent).filePath(file.fileName());
    }
    J call(QString name, J args) {
        if (name == "genesis_foot_rig") {
            auto query = args;
            query["command"] = "motion.footRig";
            return execute(scene, query);
        }
        if (name == "genesis_motion_quality")
            return execute(scene, {{"command", "motion.quality"}, {"summary", !args["frames"].toBool()}});
        if (name == "genesis_hair_roots") {
            args["command"] = "strands." + args.take("operation").toString("diagnose");
            args["preview"] = true;
            return execute(scene, args);
        }
        if (name == "genesis_inspect") {
            J info{{"scene", scene.stats()},
                   {"identity", scene.anatomy.identity},
                   {"anatomy", scene.anatomy.params},
                   {"detailLevel", scene.anatomy.detailLevel},
                   {"views", A::fromStringList(scene.refs.keys())},
                   {"motion", motionData(scene.motion)},
                   {"clipName", scene.clipName},
                   {"clips", A::fromStringList(scene.clips.keys())}};
            if (editor.status)
                info["editor"] = editor.status();
            return info;
        }
        if (name == "genesis_section")
            return sectionReport(scene, args);
        if (name == "genesis_diagnose") {
            args["command"] = "anatomy.diagnose";
            return execute(scene, args);
        }
        if (name == "genesis_view") {
            bool arms = args.value("armTest").toString("normal") != "normal";
            bool legs = args.value("legTest").toString("normal") != "normal";
            require(!arms || !legs, "Elige una sola prueba de pose");
            auto current = editor.status ? editor.status()["workspace"].toString() : QString{};
            auto space = args.value("workspace").toString(current);
            if (args.contains("hairXray") || args.contains("xrayOpacity")) {
                require(space == "hair", "La transparencia de inspección requiere Cabello");
                require(!scene.anatomy.hair.locks.isEmpty(), "Crea un peinado primero");
            }
            if (args.contains("hairOnly")) {
                require(space == "hair" && args["hairOnly"].isBool(), "Usa hairOnly en Cabello");
                require(!args["hairOnly"].toBool() || !scene.anatomy.hair.locks.empty(),
                        "Crea un peinado primero");
            }
            if (space != "face")
                require(!args.contains("faceOverlay"), "Abre Rostro para superponer sus referencias");
            if (space != "headNeck")
                require(!args.contains("headNeckView") && !args.contains("headNeckOverlay"),
                        "Abre Cabeza y cuello para elegir su referencia");
            if (space != "torso")
                require(!args.contains("torsoView") && !args.contains("torsoOverlay"),
                        "Abre Torso para elegir la referencia del torso");
            if (space != "arms")
                require(!args.contains("armsView") && !args.contains("armsSide") && !args.contains("armsOverlay"),
                        "Abre Brazos para elegir una vista del brazo");
            if (space != "legs")
                require(!args.contains("legsView") && !args.contains("legsOverlay"),
                        "Abre Piernas para elegir una vista de las piernas");
            if (space != "feet")
                require(!args.contains("footSide") && !args.contains("footView") &&
                            !args.contains("footSlice") && !args.contains("footOverlay"),
                        "Abre Pies para elegir una vista del pie");
            if (space == "hands") {
                require(!args.contains("handSlice") || !args.contains("handView") ||
                            volumeViews.contains(args["handView"].toString()),
                        "El corte requiere una vista de volumen");
                require(motionReady(scene) && !legs &&
                            handTests.contains(args.value("armTest").toString("normal")) &&
                            !args.contains("bodyPose") && !args.contains("view") &&
                            args.value("region").toString("current") == "current",
                        "En Manos usa handView, handSide y una prueba de dedos o muñeca");
            } else {
                require(!args.contains("handSide") && !args.contains("handView") &&
                            !args.contains("handOverlay") && !args.contains("handSlice"),
                        "Abre Manos para elegir una vista de mano");
                if (space == "feet") {
                    require(motionReady(scene) && !args.contains("armTest") &&
                                !args.contains("bodyPose") && !args.contains("view") &&
                                args.value("region").toString("current") == "current",
                            "En Pies usa footView, footSide y legTest");
                    require(!args.contains("footSlice") || !args.contains("footView") ||
                                footVolumeViews.contains(args["footView"].toString()),
                            "El corte requiere una vista de volumen");
                } else if (space == "headNeck") {
                    require(motionReady(scene) && !args.contains("legTest") && !args.contains("armTest") &&
                                !args.contains("bodyPose") && !args.contains("view") &&
                                args.value("region").toString("current") == "current" &&
                                torsoViews.contains(args.value("headNeckView").toString("front")),
                            "En Cabeza y cuello usa headNeckView con el cuerpo en reposo");
                } else if (space == "arms" || space == "legs") {
                    require(motionReady(scene) && !args.contains(space == "arms" ? "legTest" : "armTest") &&
                                !args.contains("bodyPose") && !args.contains("view") &&
                                args.value("region").toString("current") == "current",
                            "En Brazos usa armsView, armsSide y armTest. En Piernas, legsView y legTest");
                } else if (space == "torso") {
                    require(motionReady(scene) && !args.contains("legTest") &&
                            !args.contains("bodyPose") && !args.contains("view") &&
                            args.value("region").toString("current") == "current" &&
                            armTests.mid(0,5).contains(args.value("armTest").toString("normal")) &&
                            torsoViews.contains(args.value("torsoView").toString("front")),
                            "En Torso usa torsoView y una prueba de hombros");
                } else if (arms || legs)
                    require(space == "body" && motionReady(scene),
                            "Abre Cuerpo con una base nativa para probar una pose");
            }
            auto region = args.value("region").toString("current");
            if (region == "face")
                execute(scene, {{"command", "identity.frame"}});
            else if (region != "current")
                execute(scene, {{"command", "celestial.frame"}, {"region", region}});
            if (args.contains("view")) {
                execute(scene, {{"command", "camera.set"}, {"view", args["view"]}});
                scene.quad = false;
            }
            return {{"region", region}, {"view", scene.cam.side}};
        }
        if (name == "genesis_head_sheet") {
            return execute(scene, {{"command", "intelligence.headSheet"},
                                   {"path", path(args["path"].toString(), {"png", "jpg", "jpeg"})}});
        }
        if (name == "genesis_views") {
            for (const auto &view : bodyViews)
                if (plateNames.contains(view) || args.contains(view))
                    args[view] = path(args.value(view).toString(), {"png", "jpg", "jpeg"});
            args["command"] = "intelligence.load";
            return execute(scene, args);
        }
        if (name == "genesis_refine") {
            args["command"] = "intelligence.refine";
            return execute(scene, args);
        }
        if (name == "genesis_fit" || name == "genesis_analyze") {
            args["command"] = name == "genesis_fit" ? "intelligence.fit" : "intelligence.analyze";
            return execute(scene, args);
        }
        if (name == "genesis_edit") {
            auto cmds = args["commands"].toArray();
            applyEdits(scene, cmds, publish);
            return {{"applied", cmds.size()}, {"scene", scene.stats()}};
        }
        auto file = args["path"].toString();
        if (name == "genesis_open") {
            scene = load(path(file, documentSuffixes));
            return scene.stats();
        }
        if (name == "genesis_piece") {
            const bool saving = args["operation"] == "save";
            require(saving || args["operation"] == "apply", "Usa save o apply");
            auto result = execute(scene, {{"command", saving ? "piece.save" : "piece.apply"},
                                          {"kind", args["kind"]},
                                          {"name", args["name"]},
                                          {"path", path(file, pieceSuffixes, saving)}});
            if (!saving && publish)
                publish(scene, name);
            result["path"] = file;
            return result;
        }
        if (name == "genesis_save")
            save(scene, path(file, documentSuffixes, true), {});
        else if (name == "genesis_export") {
            auto dest = path(file, {"glb"}, true);
            if (args["bodyOnly"].toBool()) {
                require(!args["animated"].toBool(), "El cuerpo base se exporta en reposo");
                exportModel(bodyStudy(scene), dest);
            } else if (args["animated"].toBool())
                exportMotion(scene, dest, args["allClips"].toBool());
            else
                exportModel(scene, dest);
        } else
            require(false, "Herramienta desconocida");
        return {{"path", file}};
    }

  public:
    Session(QString folder, PreviewStep sink, McpHandler relay = {}, EditorHooks hooks = {})
        : root(folder), publish(std::move(sink)), editor(std::move(hooks)), forward(std::move(relay)) {
        ready = initialized = bool(editor.read);
    }
    J reply(const J &request) {
        auto id = request.value("id");
        auto method = request["method"].toString();
        auto params = request["params"].toObject();
        if (request["jsonrpc"] != "2.0" || method.isEmpty() ||
            (!id.isUndefined() && !id.isDouble() && !id.isString()))
            return error(QJsonValue::Null, -32600, "Invalid request");
        if (id.isUndefined()) {
            if (method == "notifications/initialized" && initialized)
                ready = true;
            return {};
        }
        J result;
        if (method == "initialize") {
            if (initialized || !params["protocolVersion"].isString())
                return error(id, -32602, "Invalid initialization");
            QStringList versions{"2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05"};
            auto requested = params["protocolVersion"].toString();
            result = {{"protocolVersion", versions.contains(requested) ? requested : versions.first()},
                      {"capabilities", J{{"tools", J{}}}},
                      {"serverInfo", J{{"name", "deylam-genesis"}, {"version", GENESIS_VERSION}}}};
            initialized = true;
        } else if (method == "ping")
            result = {};
        else if (!ready)
            return error(id, -32002, "Server not initialized");
        else if (method == "tools/list")
            result = {{"tools", tools(bool(forward) || bool(editor.read))}};
        else if (method == "tools/call") {
            auto name = params["name"].toString();
            auto args = params.value("arguments").toObject();
            J schema;
            for (auto tool : tools(bool(forward) || bool(editor.read)))
                if (tool.toObject()["name"] == name)
                    schema = tool.toObject()["inputSchema"].toObject();
            if (schema.empty() || (params.contains("arguments") && !params["arguments"].isObject()))
                return error(id, -32602, "Invalid tool or arguments");
            try {
                auto fields = schema["properties"].toObject();
                for (auto key : schema["required"].toArray())
                    require(args.contains(key.toString()), "Falta " + key.toString());
                for (auto it = args.constBegin(); it != args.constEnd(); ++it) {
                    auto type = fields[it.key()].toObject()["type"].toString();
                    auto v = it.value();
                    auto options = fields[it.key()].toObject()["enum"].toArray();
                    require(options.empty() || options.contains(v), "Opción desconocida en " + it.key());
                    if (type == "integer") {
                        auto field = fields[it.key()].toObject();
                        require(v.isDouble() && v.toDouble() == v.toInt() &&
                                    v.toInt() >= field["minimum"].toInt(0) &&
                                    v.toInt() <= field["maximum"].toInt(100),
                                "Entero fuera de rango");
                        continue;
                    }
                    require((type == "string" && v.isString()) || (type == "number" && v.isDouble()) ||
                                (type == "boolean" && v.isBool()) || (type == "array" && v.isArray()),
                            "Argumento inválido: " + it.key());
                }
                if (forward) {
                    auto reply = QJsonDocument::fromJson(
                                     forward(QJsonDocument(request).toJson(QJsonDocument::Compact)))
                                     .object();
                    require(reply["id"] == id && reply.contains("result"),
                            "Respuesta del editor inválida");
                    return reply;
                }
                if (editor.read)
                    scene = editor.read(name);
                if (name == "genesis_turntable" || name == "genesis_capture" ||
                    name == "genesis_compare" || name == "genesis_polish" || name == "genesis_volume") {
                    A content;
                    auto appendImage = [&](const QImage &img) {
                        QByteArray bytes;
                        QBuffer out(&bytes);
                        require(out.open(QIODevice::WriteOnly) && img.save(&out, "PNG"),
                                "No se pudo generar el PNG");
                        content.append(J{{"type", "image"},
                                         {"mimeType", "image/png"},
                                         {"data", QString::fromLatin1(bytes.toBase64())}});
                    };
                    auto report = [&](const J &data) {
                        result["structuredContent"] = data;
                        content.append(J{{"type", "text"},
                                         {"text", QString::fromUtf8(QJsonDocument(data).toJson(
                                                      QJsonDocument::Compact))}});
                    };
                    if (name == "genesis_turntable") {
                        require(bool(editor.turntable), "Giro no disponible");
                        for (const auto &frame : editor.turntable(nullptr))
                            appendImage(frame);
                    } else if (name == "genesis_polish" || name == "genesis_volume") {
                        bool volume = name == "genesis_volume";
                        args["command"] = volume ? "anatomy.volume" : "anatomy.polish";
                        if (!args.contains("preview"))
                            args["preview"] = true;
                        bool review = args["review"].toBool();
                        Scene candidate;
                        auto data = (volume ? volumeBody : polishBody)(scene, args,
                                                                       review ? &candidate : nullptr);
                        report(data);
                        if (review) {
                            require(bool(editor.turntable), "Giro no disponible");
                            auto before = editor.turntable(nullptr),
                                 after = editor.turntable(&candidate);
                            require(before.size() == 8 && after.size() == 8, "Giro incompleto");
                            for (int i = 0; i < 8; i++) {
                                auto size = before[i].size();
                                require(!size.isEmpty() && after[i].size() == size,
                                        "Cambió el tamaño del visor");
                                QImage pair(2 * size.width(), size.height(), QImage::Format_RGB32);
                                QPainter canvas(&pair);
                                canvas.drawImage(0, 0, before[i]);
                                canvas.drawImage(size.width(), 0, after[i]);
                                canvas.end();
                                appendImage(pair);
                            }
                        }
                        if (data["applied"].toBool()) {
                            if (editor.commit)
                                editor.commit(scene, name, args);
                            if (publish)
                                publish(scene, name);
                        }
                    } else if (name == "genesis_capture")
                        appendImage(editor.capture());
                    else if (args["hair"].toBool()) {
                        for (QString key : {"hands", "feet", "torso", "headNeck", "arms", "legs"})
                            require(!args[key].toBool(), "Elige una sola zona para comparar");
                        QMap<QString, QImage> images;
                        report(compareHair(scene, &images));
                        for (QString k : {"front", "side", "back", "top"})
                            if (images.contains(k))
                                appendImage(images[k]);
                    } else if (args["hands"].toBool() || args["feet"].toBool() ||
                               args["torso"].toBool() || args["headNeck"].toBool() ||
                               args["arms"].toBool() || args["legs"].toBool()) {
                        const bool headNeck = args["headNeck"].toBool();
                        const bool torso = args["torso"].toBool();
                        const bool foot = args["feet"].toBool();
                        const bool arms = args["arms"].toBool(), legs = args["legs"].toBool();
                        require(foot + torso + headNeck + arms + legs + args["hands"].toBool() == 1,
                                "Elige una sola zona para comparar");
                        auto &compare = headNeck ? editor.compareHeadNeck : torso ? editor.compareTorso
                                       : arms ? editor.compareArms : legs ? editor.compareLegs
                                       : foot ? editor.compareFeet : editor.compareHands;
                        require(bool(compare), "La comparación requiere el editor conectado");
                        require(!args["body"].toBool() && !args["head"].toBool() &&
                                    !args["outfit"].toBool() && !args.contains("motion") &&
                                    !args.contains("tpose"),
                                "La comparación usa la pose activa del visor");
                        auto comparison = compare(args["show"].toBool());
                        report(comparison.report);
                        for (const auto &name : ((torso || headNeck || legs) ? torsoViews : arms ? armViews : foot ? footViews : handViews))
                            if (comparison.images.contains(name))
                                appendImage(comparison.images.value(name));
                    } else {
                        auto comparison = compareSelection(scene, args);
                        if (args.value("show").toBool() && editor.commit)
                            editor.commit(scene, name, args);
                        report(comparison.report);
                        for (const auto &view : bodyViews)
                            if (comparison.images.contains(view))
                                appendImage(comparison.images.value(view));
                    }
                    result["content"] = content;
                    result["isError"] = false;
                    return {{"jsonrpc", "2.0"}, {"id", id}, {"result", result}};
                }
                auto data = call(name, args);
                bool refined = (name == "genesis_refine" && data["applied"].toBool()) ||
                               name == "genesis_head_sheet" ||
                               (name == "genesis_piece" && args["operation"] == "apply");
                if (editor.commit &&
                    (refined || name == "genesis_edit" || name == "genesis_view" ||
                     name == "genesis_open" || name == "genesis_views" || name == "genesis_fit")) {
                    if (name == "genesis_open")
                        args["path"] = path(args["path"].toString(), documentSuffixes);
                    editor.commit(scene, name, args);
                }
                if (name == "genesis_view" && editor.status) {
                    auto state = editor.status();
                    data["workspace"] = state["workspace"];
                    if (state["workspace"] == "hair") {
                        data["hairOnly"] = state["hairOnly"];
                        data["hairXray"] = state["hairXray"];
                        data["xrayOpacity"] = state["xrayOpacity"];
                    }
                    if (state["workspace"] == "feet")
                        data["footSide"] = state["footSide"];
                    if (state.contains("footSection"))
                        data["footSection"] = state["footSection"];
                    if (state["workspace"] == "hands")
                        data["handSide"] = state["handSide"];
                    if (state.contains("handSection"))
                        data["handSection"] = state["handSection"];
                    data["armTest"] = state["armTest"];
                    data["legTest"] = state["legTest"];
                    data["view"] = state["view"];
                }
                if (publish && (refined || name == "genesis_open" || name == "genesis_fit" ||
                                name == "genesis_views"))
                    publish(scene, name);
                result = {{"content", A{J{{"type", "text"},
                                          {"text", QString::fromUtf8(QJsonDocument(data).toJson(
                                                       QJsonDocument::Compact))}}}},
                          {"structuredContent", data},
                          {"isError", false}};
            } catch (std::exception &e) {
                result = {{"content", A{J{{"type", "text"}, {"text", QString::fromUtf8(e.what())}}}},
                          {"isError", true}};
            }
        } else
            return error(id, -32601, "Method not found");
        return {{"jsonrpc", "2.0"}, {"id", id}, {"result", result}};
    }
};
} // namespace

namespace deylam {
void applyEdits(Scene &scene, const A &cmds, const PreviewStep &publish) {
    require(cmds.size() >= 1 && cmds.size() <= 16, "Se requieren de 1 a 16 comandos");
    Scene next = scene;
    QList<Scene> steps;
    for (auto entry : cmds) {
        const auto j = entry.toObject();
        require(edits.contains(j["command"].toString()), "Comando no admitido");
        require(!j["preview"].toBool() || !j["command"].toString().startsWith("strands."),
                "Usa genesis_hair_roots para simular sin editar");
        execute(next, j);
        if (publish)
            steps.append(next);
    }
    // Only expose intermediate states once the entire edit batch has succeeded.
    scene = next;
    for (int i = 0; i < steps.size(); i++)
        publish(steps.at(i), cmds.at(i).toObject()["command"].toString());
}
McpHandler editorSession(QString root, EditorHooks hooks) {
    return [root, hooks](const QByteArray &line) {
        auto request = QJsonDocument::fromJson(line).object();
        if (request["method"] != "tools/call")
            return QByteArray{};
        auto reply = Session(root, {}, {}, hooks).reply(request);
        return QJsonDocument(reply).toJson(QJsonDocument::Compact);
    };
}
McpHandler mcpSession(QString root, PreviewStep publish, McpHandler forward) {
    auto path = QDir(root).canonicalPath();
    require(QFileInfo(root).isDir() && path.size() > 1, "Carpeta MCP inválida");
    return [server =
                Session(path, std::move(publish), std::move(forward))](const QByteArray &line) mutable {
        auto doc = QJsonDocument::fromJson(line);
        auto response =
            doc.isNull() ? error(QJsonValue::Null, -32700, "Parse error") : server.reply(doc.object());
        return response.empty() ? QByteArray{} : QJsonDocument(response).toJson(QJsonDocument::Compact);
    };
}
QString projectsDirectory() {
    auto path = qEnvironmentVariable("GENESIS_PROJECTS");
    if (path.isEmpty())
        path = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/Genesis Projects";
    require(QDir().mkpath(path), "No se pudo crear la carpeta de proyectos");
    return QDir(path).canonicalPath();
}
} // namespace deylam
