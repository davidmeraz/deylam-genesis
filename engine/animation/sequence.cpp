#include "animation/sequence.h"
#include "animation/locomotion.h"
#include "appearance/celestial.h"
#include "project/formats.h"
#include "wardrobe/wardrobe.h"
#include <QJsonDocument>
#include <QSaveFile>
#include <QtConcurrentMap>

namespace deylam {
Transform StageTrack::at(float frame) const {
    auto right = keys.lowerBound(int(std::ceil(frame)));
    if (right == keys.end())
        return keys.last();
    if (right == keys.begin() || right.key() == frame)
        return right.value();
    auto left = std::prev(right);
    const float t = (frame - left.key()) / (right.key() - left.key());
    auto mix = [t](V a, V b) { return a + (b - a) * t; };
    const auto &a = left.value(), &b = right.value();
    return {mix(a.position, b.position), mix(a.rotation, b.rotation), mix(a.scale, b.scale)};
}
// The saved run of a character, under the name its author gave it.
static QString savedRun(const Scene &s) {
    for (const auto name : {"Correr", "Run"})
        if (s.clips.contains(name) && duration(s.clips[name]))
            return name;
    return {};
}
QStringList StageTrack::clips() const {
    if (!motionReady(source))
        return {"Static"};
    return {duration(source.motion) ? "Idle" : "Static", "Run"};
}
void StageTrack::select(const QString &id) {
    require(clips().contains(id), "Missing clip: " + id);
    Scene trial = source;
    if (id == "Run") {
        if (const auto name = savedRun(source); !name.isEmpty())
            trial.motion = source.clips[name];
        else
            execute(trial, {{"command", "motion.create"}, {"clip", "run"}});
    }

    // Clip settings determine the palette layout, including hair chains,
    // cloth and corrective joints. Replace poses and bindings together.
    QList<Pose> samples;
    QList<QList<Skin>> bindings;
    QList<V> pivots;
    Rig bones;
    if (motionReady(trial)) {
        // The engine measures the stride from the planted feet, so the soles do not
        // slide, and the hair and cape react to the real speed. It needs ground contact,
        // which also prepares the soles of the skeleton.
        if (id != "Static" && isGait(trial.motion))
            trial.motion.rootMotion = trial.motion.rig.ground = true;
        bones = skeleton(trial);
        for (int i = 0; i < JointCount; ++i)
            pivots << bones[i];
        if (id != "Static") {
            require(duration(trial.motion) > 0, "Empty animation");
            samples = sampleClip(bones, trial.motion);
            std::optional<WardrobeBinding> clothes;
            if (!trial.anatomy.outfit.isEmpty())
                clothes.emplace(trial, trial.meshes.constFirst(), &bones);
            for (const auto &m : std::as_const(trial.meshes)) {
                if (!m.visible || m.points.isEmpty())
                    continue;
                bindings << (clothes ? clothes->skin(bones, m) : bindSkin(bones, m));
                require(bindings.last().size() == m.points.size(), "Incomplete skin binding");
            }
            require(bindings.size() == geometry.size(), "Mismatched animation geometry");
        }
    }
    poses = std::move(samples);
    skins = std::move(bindings);
    rest = std::move(pivots);
    rig = std::move(bones);
    stride = poses.empty() ? 0 : poses.last().distance + poses.last().travel;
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
        t.looks << surface(s, mesh).settings();
    }
    require(!t.geometry.empty(), "No visible meshes in " + path);
    t.select(t.clips().first());
    return t;
}
float StageTrack::distanceAt(float local) const {
    const int count = poses.size(), last = count - 1;
    if (local <= 0 || !count)
        return 0;
    const int whole = int(local);
    if (!loop && whole >= last)
        return poses.at(last).distance;
    const auto &pose = poses.at(whole % count);
    return whole / count * stride + pose.distance + pose.travel * (local - whole);
}
V StageTrack::advanceAt(float frame) const {
    if (!advance || !travels() || frame <= start)
        return {};
    const auto step = [this](float from, float to) {
        return at(from).matrix().mapVector(V(0, 0, distanceAt(to - start) - distanceAt(from - start)));
    };
    if (keys.size() == 1)
        return step(start, frame);
    // Turning changes the heading from here on. It must not swing the path already covered.
    V sum;
    int f = start;
    for (; f + 1 <= frame; ++f)
        sum += step(f, f + 1);
    return sum + step(f, frame);
}
Transform StageTrack::placeAt(float frame) const {
    auto place = at(frame);
    place.position += advanceAt(frame);
    return place;
}
std::optional<Pose> StageTrack::poseAt(float frame) const {
    const float local = frame - start;
    if (local < 0 || poses.empty())
        return {};
    const int whole = int(local), last = poses.size() - 1;
    if (!loop && whole >= last)
        return poses.at(last);
    return playbackPose(rig, poses, whole % poses.size(), local - whole);
}
QList<V> StageTrack::jointsAt(float frame) const {
    if (!visible || frame < start || rest.empty())
        return {};
    const auto world = placeAt(frame).matrix();
    const auto pose = poseAt(frame);
    QList<V> result;
    for (int j = 0; j < rest.size(); ++j)
        result << world.map(pose ? pose->skin[j].map(rest[j]) : rest[j]);
    return result;
}
void StageTrack::draw(Scene &out, float frame, int index) const {
    if (!visible || frame < start)
        return;
    const auto pose = poseAt(frame);
    const auto transform = placeAt(frame);
    struct Job {
        int mesh, from, to;
        V *points, *normals;
    };
    QList<Job> jobs;
    out.meshes.reserve(out.meshes.size() + geometry.size());
    for (int i = 0; i < geometry.size(); ++i) {
        const auto &base = geometry.at(i);
        Mesh m = base;
        m.name = QString("%1/%2/").arg(index).arg(i) + base.name;
        out.materials[m.name] = looks.at(i);
        m.transform = transform;
        if (pose) {
            const int count = base.points.size();
            m.points = QList<V>(count, Qt::Uninitialized);
            if (base.normals.size() == count)
                m.normals = QList<V>(count, Qt::Uninitialized);
            auto *points = m.points.data();
            auto *normals = base.normals.size() == count ? m.normals.data() : nullptr;
            constexpr int chunk = 4096;
            for (int from = 0; from < count; from += chunk)
                jobs << Job{i, from, std::min(count, from + chunk), points, normals};
        }
        out.meshes << std::move(m);
    }
    // Every vertex is independent, so a dense character is posed on all cores.
    QtConcurrent::blockingMap(jobs, [&](const Job &job) {
        const auto &base = geometry.at(job.mesh);
        const auto &binding = skins.at(job.mesh);
        for (int j = job.from; j < job.to; ++j) {
            const auto &skin = binding.at(j);
            job.points[j] = SkinPoint{base.points.at(j), skin}.position(*pose);
            if (!job.normals)
                continue;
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
            job.normals[j] = n.normalized();
        }
    });
}
void Sequence::draw(Scene &out, float frame) const {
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
                  {"advance", t.advance},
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
        track.advance = obj["advance"].toBool(true);
        track.keys.clear();
        for (auto value : obj["keys"].toArray()) {
            auto key = value.toObject();
            const int f = key["frame"].toInt(-1);
            require(f >= 0 && f < limit && !track.keys.contains(f), "Invalid keyframe");
            track.keys[f] = {vec(key["position"]), vec(key["rotation"]), vec(key["scale"])};
        }
        require(!track.keys.empty(), "Missing transform");
        // Scenes from before the list was reduced to Idle and Run keep opening.
        auto id = obj["clip"].toString();
        if (id == "Clip · Correr")
            id = "Run";
        if (track.clip != id && track.clips().contains(id))
            track.select(id);
        result.tracks << std::move(track);
    }
    return result;
}
} // namespace deylam
