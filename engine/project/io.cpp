#include "project/formats.h"
#include "animation/motion.h"
#include "anatomy/osteology.h"
#include "appearance/celestial.h"
#include "wardrobe/atelier.h"
#include "appearance/strands.h"
#include "appearance/identity.h"
#include "scene.h"
#include "project/projectsize.h"
#include "wardrobe/wardrobe.h"
#include "anatomy/anatomy.h"
#include <QJsonDocument>
#include <QSaveFile>
#include <QBuffer>
#include <QCache>
#include <QMutex>
#include <atomic>
#include <thread>
#include <archive.h>
#include <functional>
#include <archive_entry.h>
#include <assimp/Importer.hpp>
#include <assimp/Exporter.hpp>
#include <assimp/GltfMaterial.h>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
namespace deylam {
QList<Mesh> loadModel(QString path, bool &rig) {
    Assimp::Importer importer;
    auto *scene = importer.ReadFile(path.toStdString(),
                                    aiProcess_JoinIdenticalVertices | aiProcess_ValidateDataStructure);
    require(scene, importer.GetErrorString());
    rig = scene->HasAnimations();
    QList<Mesh> list;
    auto visit = [&](auto &&self, aiNode *n, aiMatrix4x4 mat, QString parent) -> void {
        mat *= n->mTransformation;
        for (unsigned i = 0; i < n->mNumMeshes; i++) {
            auto *src = scene->mMeshes[n->mMeshes[i]];
            Mesh m;
            m.name = src->mName.C_Str();
            m.parent = parent;
            rig |= src->HasBones() || src->mNumAnimMeshes;
            aiColor3D c;
            if (scene->mMaterials[src->mMaterialIndex]->Get(AI_MATKEY_COLOR_DIFFUSE, c) == AI_SUCCESS)
                m.color = QColor::fromRgbF(qBound(0.f, c.r, 1.f), qBound(0.f, c.g, 1.f),
                                           qBound(0.f, c.b, 1.f));
            for (unsigned k = 0; k < src->mNumVertices; k++) {
                auto v = mat * src->mVertices[k];
                m.points << V(v.x, v.y, v.z);
            }
            for (unsigned k = 0; k < src->mNumFaces; k++) {
                auto &f = src->mFaces[k];
                if (f.mNumIndices < 3)
                    continue;
                Face face;
                for (unsigned j = 0; j < f.mNumIndices; j++)
                    face << int(f.mIndices[j]);
                m.faces << face;
            }
            if (!m.faces.empty())
                list << m;
        }
        for (unsigned i = 0; i < n->mNumChildren; i++)
            self(self, n->mChildren[i], mat, parent + "/" + QString(n->mName.C_Str()));
    };
    visit(visit, scene->mRootNode, aiMatrix4x4(), {});
    require(!list.empty(), "Sin superficies");
    return list;
}
void exportModel(const Scene &s, QString path) {
    require(!s.meshes.empty(), "Escena vacía");
    bool glb = path.endsWith(".glb", Qt::CaseInsensitive);
    require(glb || path.endsWith(".obj", Qt::CaseInsensitive), "Usa .obj o .glb");
    // A slim cut lies inside the body, so the covered skin stays out of the file.
    const bool slim = s.anatomy.outfit["slim"].toInt() > 0;
    const WardrobeBinding fit(slim ? s : Scene{}, slim ? s.meshes.first() : Mesh{});
    aiScene a;
    a.mRootNode = new aiNode("Genesis");
    auto n = s.meshes.size();
    a.mNumMeshes = a.mNumMaterials = a.mRootNode->mNumChildren = n;
    a.mMeshes = new aiMesh *[n] {};
    a.mMaterials = new aiMaterial *[n] {};
    a.mRootNode->mChildren = new aiNode *[n] {};
    for (int i = 0; i < n; i++) {
        auto &m = s.meshes[i];
        auto child = a.mRootNode->mChildren[i] = new aiNode(m.name.toStdString());
        child->mParent = a.mRootNode;
        child->mNumMeshes = 1;
        child->mMeshes = new unsigned[1]{unsigned(i)};
        auto *b = a.mMeshes[i] = new aiMesh;
        b->mMaterialIndex = i;
        b->mName.Set(m.name.toStdString());
        auto *material = a.mMaterials[i] = new aiMaterial;
        const auto finish = surface(s, m);
        bool enabled = s.celestial.value("enabled").toBool();
        QColor color = enabled ? finish.color : m.color;
        aiColor3D c(color.redF(), color.greenF(), color.blueF());
        if (glb && enabled) {
            aiString name((m.name + "." + finishes.at(finish.role)).toStdString());
            material->AddProperty(&name, AI_MATKEY_NAME);
            float metal = (finish.role == 3 || finish.role == polishedRole) ? 1.f : 0.f;
            float roughness = 1.f - finish.shine * .009f;
            auto glow = c * (finish.emission * .01f);
            material->AddProperty(&metal, 1, AI_MATKEY_METALLIC_FACTOR);
            material->AddProperty(&roughness, 1, AI_MATKEY_ROUGHNESS_FACTOR);
            material->AddProperty(&glow, 1, AI_MATKEY_COLOR_EMISSIVE);
            if (const float opacity = exportOpacity(finish.role); opacity < 1) {
                aiString mode("BLEND");
                material->AddProperty(&mode, AI_MATKEY_GLTF_ALPHAMODE);
                material->AddProperty(&opacity, 1, AI_MATKEY_OPACITY);
            }
        }
        material->AddProperty(&c, 1, AI_MATKEY_COLOR_DIFFUSE);
        b->mNumVertices = m.points.size();
        b->mVertices = new aiVector3D[b->mNumVertices];
        auto mat = m.transform.matrix();
        for (int j = 0; j < m.points.size(); j++) {
            auto p = mat.map(m.points[j]);
            b->mVertices[j] = {p.x(), p.y(), p.z()};
        }
        b->mFaces = new aiFace[m.faces.size()];
        for (int j = 0; j < m.faces.size(); j++) {
            if (i == 0 && slim && fit.hides(j))
                continue;
            auto &f = b->mFaces[b->mNumFaces++];
            f.mNumIndices = m.faces[j].size();
            f.mIndices = new unsigned[f.mNumIndices];
            std::copy(m.faces[j].begin(), m.faces[j].end(), f.mIndices);
            b->mPrimitiveTypes |=
                f.mNumIndices == 3 ? aiPrimitiveType_TRIANGLE : aiPrimitiveType_POLYGON;
        }
    }
    Assimp::Exporter exporter;
    auto status = exporter.Export(&a, glb ? "glb2" : "obj", path.toStdString(),
                                  aiProcess_GenSmoothNormals | (glb ? unsigned(aiProcess_Triangulate) : 0u));
    require(status == AI_SUCCESS, exporter.GetErrorString());
}
static QByteArray png(QImage image) {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    require(image.save(&buffer, "PNG"), "Error PNG");
    return bytes;
}
// PNG bytes of the drawings, by QImage::cacheKey: copies share the key and any edit changes it.
// Encoding is lossless but slow, so a drawing is encoded once and its file bytes are written again.
class EncodedDrawings {
    QMutex mutex;
    QCache<qint64, QByteArray> bytes{256 * 1024 * 1024};

  public:
    void keep(const QImage &image, const QByteArray &data) {
        QMutexLocker lock(&mutex);
        bytes.insert(image.cacheKey(), new QByteArray(data), data.size());
    }
    QByteArray find(const QImage &image) {
        QMutexLocker lock(&mutex);
        const auto *data = bytes.object(image.cacheKey());
        return data ? *data : QByteArray{};
    }
};
static EncodedDrawings &encodedDrawings() {
    static EncodedDrawings drawings;
    return drawings;
}
static QMap<QString, QByteArray> drawingFiles(const QMap<QString, Reference> &refs) {
    QMap<QString, QByteArray> files;
    QList<std::pair<QImage, QByteArray>> missing;
    QStringList names;
    for (auto it = refs.begin(); it != refs.end(); ++it) {
        require(!it->image.isNull(), "Error PNG");
        files[it.key()] = encodedDrawings().find(it->image);
        if (files[it.key()].isEmpty()) {
            names << it.key();
            missing.append({it->image, {}});
        }
    }
    auto *jobs = missing.data();
    const int count = missing.size();
    std::atomic<int> next = 0;
    {
        std::vector<std::jthread> workers;
        const int limit = std::min<int>(count, std::max(1u, std::thread::hardware_concurrency()));
        for (int i = 0; i < limit; ++i)
            workers.emplace_back([&] {
                for (int k; (k = next++) < count;) {
                    QBuffer buffer(&jobs[k].second);
                    if (!buffer.open(QIODevice::WriteOnly) || !jobs[k].first.save(&buffer, "PNG"))
                        jobs[k].second.clear();
                }
            });
    }
    for (int i = 0; i < count; ++i) {
        require(!jobs[i].second.isEmpty(), "Error PNG");
        encodedDrawings().keep(jobs[i].first, jobs[i].second);
        files[names[i]] = jobs[i].second;
    }
    return files;
}
static QByteArray json(J j) { return QJsonDocument(j).toJson(); }
static void validateDocument(const Scene &s, const QString &suffix) {
    if (suffix == "dgo")
        require(s.meshes.size() == 1 && s.anatomy.profile.isEmpty(),
                "Un .dgo requiere un solo objeto sin personaje. Para varias mallas usa .dgx o .dgs");
    if (suffix == "dgx")
        require(s.meshes.size() >= 2 && s.anatomy.profile.isEmpty(),
                "Una pieza .dgx requiere al menos dos objetos sin personaje");
    if (suffix == "dgc")
        require(!s.anatomy.profile.isEmpty() && currentMaster(s),
                "Un .dgc requiere un personaje vinculado. Usa .dgs para una escena libre");
}
void save(const Scene &s, QString path, QImage preview) {
    const auto suffix = QFileInfo(path).suffix().toLower();
    require(isDocument(path), "Extensión de documento Genesis desconocida");
    validateDocument(s, suffix);
    QSaveFile file(path);
    require(file.open(QIODevice::WriteOnly), file.errorString());
    std::unique_ptr<archive, decltype(&archive_write_free)> writer(archive_write_new(),
                                                                   archive_write_free);
    auto *w = writer.get();
    archive_write_set_format_zip(w);
    require(archive_write_open(
                w, &file, nullptr,
                [](archive *, void *f, const void *p, size_t n) -> la_ssize_t {
                    return static_cast<QSaveFile *>(f)->write((const char *)p, n);
                },
                nullptr) == ARCHIVE_OK,
            "Error de escritura");
    ProjectSize projectSize;
    auto put = [&](QString name, QByteArray data) {
        // PNG is already compressed.
        name.endsWith(".png") ? archive_write_zip_set_compression_store(w)
                              : archive_write_zip_set_compression_deflate(w);
        projectSize.add(data.size());
        auto *e = archive_entry_new();
        archive_entry_set_pathname(e, name.toUtf8());
        archive_entry_set_filetype(e, AE_IFREG);
        archive_entry_set_perm(e, 0644);
        archive_entry_set_size(e, data.size());
        int ok = archive_write_header(w, e);
        archive_entry_free(e);
        require(ok == ARCHIVE_OK && archive_write_data(w, data.data(), data.size()) == data.size(),
                "Error ZIP");
    };
    if (!s.motion.clip.isEmpty())
        put("motion.json", json(motionData(s.motion)));
    else if (s.motion.rig != RigOptions{})
        put("rig.json", json(rigData(s.motion.rig)));
    if (!s.clips.empty())
        put("clips.json", json(clipData(s)));
    if (!s.celestial.empty() || !s.materials.empty())
        put("celestial.json", json({{"lighting", lighting(s)}, {"materials", s.materials}}));
    J manifest{{"format", 1}, {"version", GENESIS_VERSION}};
    if (suffix != "dgen")
        manifest["type"] = suffix;
    put("manifest.json", json(manifest));
    if (!preview.isNull())
        put("preview.png", png(preview.scaledToWidth(480)));
    const auto &a = s.anatomy;
    if (currentMaster(s)) {
        if (!a.outfit.empty())
            put("anatomy/atelier.json", json(a.outfit));
        if (!a.hair.locks.empty())
            put("anatomy/strands.json", json(hairData(a.hair)));
        for (int i = 0; i < 2; i++) {
            const auto &layer = a.detail[i];
            if (layer.empty())
                continue;
            QByteArray bytes;
            QDataStream out(&bytes, QIODevice::WriteOnly);
            out.setFloatingPointPrecision(QDataStream::SinglePrecision);
            for (auto p : layer)
                out << p.x() << p.y() << p.z();
            put(QString("anatomy/detail%1.bin").arg(i + 1), bytes);
        }
        put("anatomy/profile.json", json({{"detailLevel", a.detailLevel},
                                          {"profile", a.profile},
                                          {"values", a.params},
                                          {"identity", a.identity},
                                          {"origin", arr(a.origin)},
                                          {"height", a.height},
                                          {"heads", a.heads},
                                          {"legs", a.legs}}));
        for (int i = 0; i < a.rest.size(); i++) {
            QByteArray bytes;
            QDataStream stream(&bytes, QIODevice::WriteOnly);
            stream.setVersion(QDataStream::Qt_6_0);
            stream << a.rest[i];
            put("anatomy/" + QString::number(i) + ".bin", bytes);
        }
    }
    A meshes, refs;
    for (auto &m : s.meshes) {
        QString key = QString::number(meshes.size());
        QByteArray data;
        QDataStream stream(&data, QIODevice::WriteOnly);
        stream.setVersion(QDataStream::Qt_6_0);
        stream << m.points << m.faces;
        put("meshes/" + key + ".bin", data);
        put("materials/" + key + ".json", json({{"color", m.color.name()}}));
        auto &t = m.transform;
        meshes.append(J{{"name", m.name},
                        {"parent", m.parent},
                        {"source", m.source},
                        {"position", arr(t.position)},
                        {"rotation", arr(t.rotation)},
                        {"scale", arr(t.scale)},
                        {"visible", m.visible}});
    }
    const auto drawings = drawingFiles(s.refs);
    for (auto it = s.refs.begin(); it != s.refs.end(); ++it) {
        auto &r = it.value();
        put("references/" + it.key() + ".png", drawings[it.key()]);
        refs.append(J{{"anchor", arr(r.anchor)},
                      {"height", r.height},
                      {"side", it.key()},
                      {"x", r.x},
                      {"y", r.y},
                      {"opacity", r.opacity},
                      {"scale", r.scale}});
    }
    auto &c = s.cam;
    put("scene.json", json({{"meshes", meshes},
                            {"references", refs},
                            {"atlas", s.atlas},
                            {"target", arr(c.target)},
                            {"yaw", c.yaw},
                            {"pitch", c.pitch},
                            {"span", c.span},
                            {"side", c.side},
                            {"ortho", c.ortho},
                            {"grid", s.grid},
                            {"axes", s.axes},
                            {"style", s.style},
                            {"quad", s.quad},
                            {"guides", s.guides},
                            {"divisions", s.divisions},
                            {"sym", s.sym},
                            {"active", s.selection.object}}));
    require(archive_write_close(w) == ARCHIVE_OK && file.commit(), "No se pudo guardar");
}
namespace {
// Goes through the names until one is enough.
void eachName(const QString &path, const std::function<bool(const QString &)> &enough) {
    std::unique_ptr<archive, decltype(&archive_read_free)> reader(archive_read_new(), archive_read_free);
    auto *r = reader.get();
    archive_read_support_format_zip(r);
    if (archive_read_open_filename(r, path.toUtf8(), 10240) != ARCHIVE_OK)
        return;
    archive_entry *e;
    while (archive_read_next_header(r, &e) == ARCHIVE_OK)
        if (enough(archive_entry_pathname(e)))
            return;
}
} // namespace
bool hasCharacter(const QString &path) {
    bool found = false;
    eachName(path, [&](const QString &name) { return found = name.startsWith("anatomy/"); });
    return found;
}
Dress dressOf(const QString &path) {
    Dress dress;
    eachName(path, [&](const QString &name) {
        dress.outfit |= name == "anatomy/atelier.json";
        dress.hair |= name == "anatomy/strands.json";
        return dress.outfit && dress.hair;
    });
    return dress;
}
Scene load(QString path) {
    std::unique_ptr<archive, decltype(&archive_read_free)> reader(archive_read_new(), archive_read_free);
    auto *r = reader.get();
    archive_read_support_format_zip(r);
    require(archive_read_open_filename(r, path.toUtf8(), 10240) == ARCHIVE_OK, "Proyecto ilegible");
    QHash<QString, QByteArray> files;
    archive_entry *e;
    int status;
    ProjectSize projectSize;
    while ((status = archive_read_next_header(r, &e)) == ARCHIVE_OK) {
        auto size = archive_entry_size(e);
        projectSize.add(size);
        QByteArray data(size, Qt::Uninitialized);
        require(archive_read_data(r, data.data(), size) == size, "ZIP incompleto");
        files.insert(archive_entry_pathname(e), data);
    }
    require(status == ARCHIVE_EOF, "ZIP dañado");
    auto get = [&](QString key) {
        auto doc = QJsonDocument::fromJson(files.value(key + ".json"));
        require(doc.isObject(), "JSON inválido");
        return doc.object();
    };
    const auto manifest = get("manifest");
    require(manifest["format"].toInt() == 1, "Versión incompatible");
    const auto type = manifest["type"].toString();
    const auto suffix = QFileInfo(path).suffix().toLower();
    if (manifest.contains("type"))
        require(documentSuffixes.contains(type) && (suffix == "dgen" || type == suffix),
                "El tipo de documento no coincide con la extensión");
    auto j = get("scene");
    Scene s;
    if (files.contains("motion.json"))
        s.motion = readMotion(get("motion"));
    else if (files.contains("rig.json"))
        s.motion.rig = readRig(get("rig"));
    if (files.contains("clips.json"))
        readClips(s, get("clips"));
    if (files.contains("celestial.json"))
        loadCelestial(s, get("celestial"));
    auto &c = s.cam;
    c.target = vec(j["target"]);
    c.yaw = j["yaw"].toDouble();
    c.pitch = j["pitch"].toDouble();
    c.span = j["span"].toDouble();
    require(c.span > 0 && c.span <= 1e7, "Cámara inválida");
    c.side = j["side"].toString();
    c.ortho = j["ortho"].toBool();
    s.grid = j["grid"].toBool();
    s.axes = j["axes"].toBool();
    s.style = j["style"].toString();
    s.quad = j["quad"].toBool();
    s.guides = j["guides"].toBool();
    s.divisions = qBound(2, j["divisions"].toInt(), 16);
    s.sym = j["sym"].toBool();
    require(j["meshes"].isArray(), "Faltan mallas");
    for (auto item : j["meshes"].toArray()) {
        auto o = item.toObject();
        Mesh m;
        m.name = o["name"].toString();
        m.parent = o["parent"].toString();
        m.source = o["source"].toString();
        m.transform = {vec(o["position"]), vec(o["rotation"]), vec(o["scale"])};
        m.visible = o["visible"].toBool();
        QString k = QString::number(s.meshes.size());
        m.color = QColor(get("materials/" + k)["color"].toString());
        QDataStream in(files.value("meshes/" + k + ".bin"));
        in.setVersion(QDataStream::Qt_6_0);
        in >> m.points >> m.faces;
        require(in.status() == QDataStream::Ok && !m.faces.empty(), "Malla dañada");
        s.append(m);
    }
    if (files.contains("anatomy/profile.json")) {
        auto &a = s.anatomy;
        auto config = get("anatomy/profile");
        a.profile = config["profile"].toString();
        a.params = config["values"].toObject();
        checkProportions(a.params);
        int bodyParts = s.meshes.size();
        if (files.contains("anatomy/strands.json")) {
            a.hair = readHair(get("anatomy/strands"));
            bodyParts = firstLock(s) - 1;
            require(nativeBody(s) && bodyParts >= 1 && s.meshes.at(bodyParts).name == "Hair.Cap",
                    "Falta el casquete");
            for (int i = 0; i < a.hair.locks.size(); i++) {
                // Validate the evaluated knot distances before the guide can be drawn.
                guideCurve(a, i);
                require(s.meshes.at(bodyParts + 1 + i).name ==
                            QString("Hair.%1").arg(i + 1, 3, 10, QChar('0')),
                        "Mechón inválido");
            }
        }
        if (files.contains("anatomy/atelier.json")) {
            a.outfit = get("anatomy/atelier");
            fillFabricDefaults(a.outfit);
            checkOutfit(a.outfit);
            const int first = wardrobeStart(s);
            require(nativeBody(s) && first < bodyParts, "Vestuario incompleto");
            bodyParts = first;
        }
        if (config.contains("identity")) {
            require(config["identity"].isObject(), "Identidad inválida");
            a.identity = config["identity"].toObject();
            if (!a.identity.isEmpty()) {
                // Earlier portraits store evaluated meshes. Add only missing controls.
                for (auto t : traits)
                    if (!a.identity.contains(t.key) && (refinementTrait(QString::fromLatin1(t.key)) ||
                                                        cranialTrait(QString::fromLatin1(t.key))))
                        a.identity[t.key] = t.initial;
                checkIdentity(a.identity);
                require(nativeBody(s) && bodyParts > 1, "Base facial inválida");
                for (int i = 1; i < bodyParts; ++i)
                    require(s.meshes[i].name.startsWith("Face."), "Pieza facial inválida");
            }
        }
        require((a.hair.locks.empty() && a.outfit.empty()) || !a.identity.isEmpty() || bodyParts == 1,
                "Base de cabello inválida");
        a.detailLevel = config.value("detailLevel").toInt(-1);
        if (!config.contains("detailLevel"))
            a.detailLevel = 0;
        require(a.detailLevel >= 0 && a.detailLevel <= 2 && (!a.detailLevel || nativeBody(s)),
                "Nivel de detalle inválido");
        // A closed genus-zero quad cage has F+2 vertices. Each pass quadruples F.
        for (int i = 0; i < 2; ++i) {
            auto key = QString("anatomy/detail%1.bin").arg(i + 1);
            if (!files.contains(key))
                continue;
            auto bytes = files.value(key);
            qsizetype count = s.meshes.first().faces.size() * (i ? 16 : 4) + 2;
            require(nativeBody(s) && count <= 400002 && bytes.size() == 12 * count,
                    "Tamaño de capa incorrecto");
            QDataStream in(bytes);
            in.setFloatingPointPrecision(QDataStream::SinglePrecision);
            auto &layer = a.detail[i];
            layer.resize(count);
            for (auto &p : layer) {
                float x, y, z;
                in >> x >> y >> z;
                p = {x, y, z};
                require(std::isfinite(p.lengthSquared()), "Detalle inválido");
            }
            require(in.status() == QDataStream::Ok, "Capa truncada");
        }
        a.origin = vec(config["origin"]);
        a.height = config["height"].toDouble();
        a.heads = config["heads"].toDouble();
        a.legs = config["legs"].toDouble();
        require(!s.meshes.isEmpty() && QStringList{"male", "female", "custom"}.contains(a.profile) &&
                    a.height >= 1.29999 && a.height <= 2.20001 && a.heads >= 6 && a.heads <= 9 &&
                    a.legs >= 44 && a.legs <= 56,
                "Base anatómica inválida");
        for (int i = 0; i < s.meshes.size(); i++) {
            const auto &m = s.meshes.at(i);
            QDataStream in(files.value("anatomy/" + QString::number(i) + ".bin"));
            in.setVersion(QDataStream::Qt_6_0);
            QList<V> points;
            in >> points;
            require(in.status() == QDataStream::Ok && points.size() == m.points.size() &&
                        m.transform.matrix().determinant() != 0,
                    "Datos anatómicos incompletos");
            for (auto p : std::as_const(points))
                require(std::isfinite(p.lengthSquared()), "Punto anatómico inválido");
            a.rest << points;
            a.evaluated << m.points;
            a.transforms << m.transform.matrix();
        }
    }
    s.atlas = j["atlas"].toObject();
    int id = j["active"].toInt(-1);
    if (id >= -1 && id < s.meshes.size())
        s.selection.object = id;
    for (auto v : j["references"].toArray()) {
        auto o = v.toObject();
        QString k = o["side"].toString();
        auto &r = s.refs[k];
        const auto drawing = files.value("references/" + k + ".png");
        require(r.image.loadFromData(drawing), "Referencia dañada");
        if (drawing.startsWith("\x89PNG"))
            encodedDrawings().keep(r.image, drawing);
        r.anchor = vec(o["anchor"]);
        r.height = o["height"].toDouble();
        r.x = o["x"].toDouble();
        r.y = o["y"].toDouble();
        r.scale = o["scale"].toDouble();
        r.opacity = o["opacity"].toDouble();
    }
    validateDocument(s, type.isEmpty() ? suffix : type);
    return s;
}
} // namespace deylam
