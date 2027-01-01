#include "animation/sequence.h"
#include "appearance/celestial.h"
#include "project/formats.h"
#include "wardrobe/wardrobe.h"
#include <QJsonDocument>
#include <QSaveFile>

namespace deylam {
Transform StageTrack::at(int frame) const {
    auto right = keys.lowerBound(frame);
    if (right == keys.end())
        return keys.last();
    if (right == keys.begin() || right.key() == frame)
        return right.value();
    auto left = std::prev(right);
    const float t = float(frame - left.key()) / (right.key() - left.key());
    auto mix = [t](V a, V b) { return a + (b - a) * t; };
    const auto &a = left.value(), &b = right.value();
    return {mix(a.position, b.position), mix(a.rotation, b.rotation), mix(a.scale, b.scale)};
}
QStringList StageTrack::clips() const {
    QStringList result{"Static"};
    if (!motionReady(source))
        return result;
    if (duration(source.motion))
        result << "Current";
    for (const auto &name : source.clips.keys())
        result << "Clip · " + name;
    return result << "Walk" << "Run" << "Wave";
}
void StageTrack::select(const QString &id) {
    require(clips().contains(id), "Missing clip: " + id);
    Scene trial = source;
    if (id.startsWith("Clip · "))
        trial.motion = source.clips.value(id.mid(7));
    else if (id != "Current" && id != "Static")
        execute(trial, {{"command", "motion.create"}, {"clip", id.toLower()}});

    // Clip settings determine the palette layout, including hair chains,
    // cloth and corrective joints. Replace poses and bindings together.
    QList<Pose> samples;
    QList<QList<Skin>> bindings;
    QList<V> pivots;
    if (motionReady(trial)) {
        const Rig rig = skeleton(trial);
        for (int i = 0; i < JointCount; ++i)
            pivots << rig[i];
        if (id != "Static") {
            require(duration(trial.motion) > 0, "Empty animation");
            samples = sampleClip(rig, trial.motion);
            std::optional<WardrobeBinding> clothes;
            if (!trial.anatomy.outfit.isEmpty())
                clothes.emplace(trial, trial.meshes.constFirst(), &rig);
            for (const auto &m : std::as_const(trial.meshes)) {
                if (!m.visible || m.points.isEmpty())
                    continue;
                bindings << (clothes ? clothes->skin(rig, m) : bindSkin(rig, m));
                require(bindings.last().size() == m.points.size(), "Incomplete skin binding");
            }
            require(bindings.size() == geometry.size(), "Mismatched animation geometry");
        }
    }
    poses = std::move(samples);
    skins = std::move(bindings);
    rest = std::move(pivots);
    clip = id;
}
StageTrack StageTrack::fromFile(const QString &path) {
    StageTrack t;
    t.file = QFileInfo(path).absoluteFilePath();
    t.name = QFileInfo(path).completeBaseName();
    auto &s = t.source;
    if (isDocument(path))
        s = load(path);
    else {
        require(QStringList{"obj", "glb", "gltf", "fbx"}.contains(QFileInfo(path).suffix().toLower()),
                "Unsupported asset type");
        execute(s, {{"command", "scene.import"}, {"path", path}});
    }
    std::optional<WardrobeBinding> clothes;
    if (motionReady(s) && !s.anatomy.outfit.isEmpty())
        clothes.emplace(s, s.meshes.constFirst());
    for (const auto &m : std::as_const(s.meshes)) {
        if (!m.visible || m.points.isEmpty())
            continue;
        Mesh mesh = m;
        mesh.parent.clear();
        mesh.color = surface(s, m).color;
        if (clothes && &m == &s.meshes.first()) {
            mesh.faces.clear();
            for (int i = 0; i < m.faces.size(); ++i)
                if (!clothes->hides(i))
                    mesh.faces << m.faces.at(i);
        }
        auto matrix = m.transform.matrix();
        mesh.transform = {};
        for (auto &p : mesh.points)
            p = matrix.map(p);
        auto normal = matrix.inverted().transposed();
        for (auto &n : mesh.normals)
            n = normal.mapVector(n).normalized();
        t.geometry << mesh;
    }
    require(!t.geometry.empty(), "No visible meshes in " + path);
    t.select(motionReady(s) && duration(s.motion) ? "Current" : "Static");
    return t;
}
const Pose *StageTrack::poseAt(int frame) const {
    const int local = frame - start;
    if (local < 0 || poses.empty())
        return nullptr;
    return &poses.at(loop ? local % poses.size() : std::min<int>(local, poses.size() - 1));
}
QList<V> StageTrack::jointsAt(int frame) const {
    if (!visible || frame < start || rest.empty())
        return {};
    const auto world = at(frame).matrix();
    const auto *pose = poseAt(frame);
    QList<V> result;
    for (int j = 0; j < rest.size(); ++j)
        result << world.map(pose ? pose->skin[j].map(rest[j]) : rest[j]);
    return result;
}
void StageTrack::draw(Scene &out, int frame, int index) const {
    if (!visible || frame < start)
        return;
    const Pose *pose = poseAt(frame);
    const auto transform = at(frame);
    for (int i = 0; i < geometry.size(); ++i) {
        const auto &base = geometry.at(i);
        Mesh m = base;
        m.name = QString("%1/%2/").arg(index).arg(i) + base.name;
        out.materials[m.name] = surface(source, base).settings();
        m.transform = transform;
        if (pose) {
            const auto &binding = skins.at(i);
            auto *points = m.points.data();
            auto *normals = m.normals.size() == m.points.size() ? m.normals.data() : nullptr;
            for (int j = 0; j < m.points.size(); ++j) {
                const auto &skin = binding.at(j);
                points[j] = SkinPoint{base.points.at(j), skin}.position(*pose);
                if (normals) {
                    const V normal = base.normals.at(j) + skin.normalDelta * pose->shapeWeights[int(skin.shape.w())];
                    V n;
                    if (skin.weights[0] == 255)
                        n = pose->skin[skin.joints[0]].mapVector(normal);
                    else if (pose->dualMix)
                        n = pose->transform(skin).mapVector(normal);
                    else
                        for (int k = 0; k < 4; ++k)
                            if (skin.weights[k])
                                n += pose->skin[skin.joints[k]].mapVector(normal) * skin.weights[k];
                    normals[j] = n.normalized();
                }
            }
        }
        out.meshes << std::move(m);
    }
}
void Sequence::draw(Scene &out, int frame) const {
    out.meshes.clear();
    out.materials = {};
    out.selection = {};
    for (int i = 0; i < tracks.size(); ++i)
        tracks.at(i).draw(out, frame, i);
}
void Sequence::write(const QString &path) const {
    const auto dir = QFileInfo(path).absoluteDir();
    A list;
    for (const auto &t : tracks) {
        A keys;
        for (auto it = t.keys.begin(); it != t.keys.end(); ++it)
            keys << J{{"frame", it.key()},
                      {"position", arr(it->position)},
                      {"rotation", arr(it->rotation)},
                      {"scale", arr(it->scale)}};
        list << J{{"source", dir.relativeFilePath(t.file)},
                  {"clip", t.clip},
                  {"start", t.start},
                  {"visible", t.visible},
                  {"loop", t.loop},
                  {"keys", keys}};
    }
    auto bytes = QJsonDocument(J{{"genesisSequence", 1}, {"frames", frames}, {"tracks", list}}).toJson();
    QSaveFile file(path);
    require(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit(), "Could not save sequence");
}
Sequence Sequence::read(const QString &path) {
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), "Could not open sequence");
    auto root = QJsonDocument::fromJson(file.readAll()).object();
    Sequence result;
    result.frames = root["frames"].toInt();
    require(root["genesisSequence"].toInt() == 1 && root["tracks"].isArray() && result.frames > 0 && result.frames <= limit,
            "Invalid sequence");
    for (auto item : root["tracks"].toArray()) {
        const auto obj = item.toObject();
        auto track = StageTrack::fromFile(QFileInfo(path).absoluteDir().absoluteFilePath(obj["source"].toString()));
        track.start = obj["start"].toInt(-1);
        require(track.start >= 0 && track.start < limit, "Invalid start frame");
        track.loop = obj["loop"].toBool();
        track.visible = obj["visible"].toBool();
        track.keys.clear();
        for (auto value : obj["keys"].toArray()) {
            auto key = value.toObject();
            const int f = key["frame"].toInt(-1);
            require(f >= 0 && f < limit && !track.keys.contains(f), "Invalid keyframe");
            track.keys[f] = {vec(key["position"]), vec(key["rotation"]), vec(key["scale"])};
        }
        require(!track.keys.empty(), "Missing transform");
        if (track.clip != obj["clip"].toString())
            track.select(obj["clip"].toString());
        result.tracks << std::move(track);
    }
    return result;
}
} // namespace deylam
