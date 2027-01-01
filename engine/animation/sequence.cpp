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
// A walk or run saved with the character, under the name its author gave it.
static QString savedGait(const Scene &s, const QString &id) {
    const auto usable = [&](const QString &name) { return s.clips.contains(name) && duration(s.clips[name]) > 0; };
    for (const auto &name : id == "Run" ? QStringList{"Correr", "Run"} : QStringList{"Caminar", "Walk"})
        if (usable(name))
            return name;
    for (const auto &name : s.clips.keys())
        if (name.startsWith(id + "_") && usable(name))
            return name;
    return {};
}
QStringList StageTrack::motions() const {
    if (!motionReady(source))
        return {"Static"};
    return {duration(source.motion) ? "Idle" : "Static", "Walk", "Run"};
}
std::shared_ptr<const StageTrack::Take> StageTrack::bake(const QString &id) const {
    require(motions().contains(id), "Missing clip: " + id);
    Scene trial = source;
    if (id == "Walk" || id == "Run") {
        if (const auto name = savedGait(source, id); !name.isEmpty())
            trial.motion = source.clips[name];
        else
            execute(trial, {{"command", "motion.create"}, {"clip", id.toLower()}});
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
    auto result = std::make_shared<Take>();
    if (!samples.empty())
        result->stride = samples.last().distance + samples.last().travel;
    if (result->stride > 0) {
        // The main swing of the left foot against the right one marks the step.
        double x = 0, y = 0;
        for (int i = 0; i < samples.size(); ++i) {
            const auto &skin = samples.at(i).skin;
            const double lead = skin[FootL].map(bones[FootL]).z() - skin[FootR].map(bones[FootR]).z();
            const double angle = 2 * std::numbers::pi * i / samples.size();
            x += lead * std::cos(angle);
            y += lead * std::sin(angle);
        }
        result->phase = float(std::atan2(y, x) / (2 * std::numbers::pi));
    }
    result->rig = std::move(bones);
    result->rest = std::move(pivots);
    result->skins = std::move(bindings);
    result->poses = std::move(samples);
    return result;
}
void StageTrack::select(int index, const QString &id) {
    if (!takes.contains(id))
        takes[id] = bake(id);
    clips[index].id = id;
}
void StageTrack::place(int index, int start, int blend) {
    const bool last = index + 1 == clips.size();
    const int low = index ? clips.at(index - 1).start + std::max(clips.at(index - 1).blend, 1) : 0;
    const int high = last ? Sequence::limit - 1 : clips.at(index + 1).start - 1;
    require(low <= high, "There is no room for this clip");
    auto &c = clips[index];
    c.start = std::clamp(start, low, high);
    c.blend = index ? std::clamp(blend, 0, (last ? Sequence::limit : clips.at(index + 1).start) - c.start) : 0;
}
int StageTrack::insert(const QString &id, int start, int blend) {
    int index = 0;
    while (index < clips.size() && clips.at(index).start <= start)
        ++index;
    index = std::max(index, 1);
    auto trial = *this;
    trial.clips.insert(index, {});
    trial.select(index, id);
    trial.place(index, start, blend);
    *this = std::move(trial);
    return index;
}
void StageTrack::remove(int index) {
    require(clips.size() > 1, "A track needs at least one clip");
    clips.removeAt(index);
    clips.first().blend = 0;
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
    t.select(0, t.motions().first());
    return t;
}
bool StageTrack::travels() const {
    return std::ranges::any_of(clips, [this](const StageClip &c) { return takes[c.id]->stride > 0; });
}
float StageTrack::pace(int index) const {
    const auto &t = take(index);
    return t.stride > 0 ? t.stride / t.poses.size() * motionFps * clips.at(index).speed : 0;
}
int StageTrack::clipAt(float frame) const {
    int i = clips.size() - 1;
    while (i > 0 && clips.at(i).start > frame)
        --i;
    return i;
}
float StageTrack::weightAt(float frame) const {
    const int i = clipAt(frame);
    const auto &c = clips.at(i);
    if (!i || frame >= c.start + c.blend)
        return 1;
    const float u = (frame - c.start) / c.blend;
    return u * u * (3 - 2 * u);
}
// Two gaits that meet share one cadence while they blend, so both put the same foot down.
bool StageTrack::synced(int i) const {
    return i > 0 && i < clips.size() && clips.at(i).blend > 0 && clips.at(i).loop && clips.at(i - 1).loop &&
           take(i).stride > 0 && take(i - 1).stride > 0;
}
// Cycles played by a gait. During a blend the cadence follows the weight, and this is its integral.
float StageTrack::cyclesAt(int i, float frame) const {
    const auto cadence = [this](int k) { return clips.at(k).speed / take(k).poses.size(); };
    const auto shared = [&](int k, float moment) {
        const float length = clips.at(k).blend, x = moment - clips.at(k).start, u = std::min(x / length, 1.f);
        const float from = cadence(k - 1), to = cadence(k);
        return length * (from * u + (to - from) * (u * u * u - u * u * u * u / 2)) + std::max(0.f, x - length) * to;
    };
    if (synced(i + 1) && frame > clips.at(i + 1).start)
        return cyclesAt(i, clips.at(i + 1).start) + shared(i + 1, frame);
    if (!synced(i))
        return (frame - clips.at(i).start) * cadence(i);
    float base = cyclesAt(i - 1, clips.at(i).start) - take(i - 1).phase + take(i).phase;
    return base - std::floor(base) + shared(i, frame);
}
float StageTrack::localAt(int i, float frame) const {
    if (synced(i) || synced(i + 1))
        return cyclesAt(i, frame) * take(i).poses.size();
    return (frame - clips.at(i).start) * clips.at(i).speed;
}
float StageTrack::distanceAt(int i, float local) const {
    const auto &[rig, rest, skins, poses, stride, phase] = take(i);
    const int count = poses.size(), last = count - 1;
    if (local <= 0 || !count)
        return 0;
    const int whole = int(local);
    if (!clips.at(i).loop && whole >= last)
        return poses.at(last).distance;
    const auto &pose = poses.at(whole % count);
    return whole / count * stride + pose.distance + pose.travel * (local - whole);
}
V StageTrack::advanceAt(float frame) const {
    const int start = clips.first().start;
    if (!advance || !travels() || frame <= start)
        return {};
    const auto covered = [this](int i, float from, float to) {
        return take(i).stride > 0 ? distanceAt(i, localAt(i, to)) - distanceAt(i, localAt(i, from)) : 0;
    };
    const auto step = [&](float from, float to) {
        const float middle = (from + to) / 2, weight = weightAt(middle);
        const int i = clipAt(middle);
        float metres = covered(i, from, to) * weight;
        if (weight < 1)
            metres += covered(i - 1, from, to) * (1 - weight);
        return at(from).matrix().mapVector(V(0, 0, metres));
    };
    if (keys.size() == 1 && clips.size() == 1)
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
std::optional<Pose> StageTrack::poseOf(int i, float frame) const {
    const auto &poses = take(i).poses;
    const float local = std::max(0.f, localAt(i, frame));
    if (poses.empty())
        return {};
    const int whole = int(local), last = poses.size() - 1;
    if (!clips.at(i).loop && whole >= last)
        return poses.at(last);
    return playbackPose(take(i).rig, poses, whole % poses.size(), local - whole);
}
StageTrack::Blend StageTrack::blendAt(float frame) const {
    const int i = clipAt(frame);
    Blend result;
    result.to = result.from = &take(i);
    result.b = poseOf(i, frame);
    const float weight = weightAt(frame);
    if (weight == 1)
        return result;
    result.from = &take(i - 1);
    result.a = poseOf(i - 1, frame);
    const auto &a = result.from->rig, &b = result.to->rig;
    if (result.a && result.b && a.jointCount() == b.jointCount() && a.hairChains == b.hairChains &&
        bool(a.cloth) == bool(b.cloth) && a.dualMix == b.dualMix && a.muscle == b.muscle && a.twist == b.twist &&
        a.preserveVolume == b.preserveVolume && result.from->rest == result.to->rest) {
        // Same skeleton: turn the joints, which keeps the length of every limb.
        for (auto *pose : {&*result.a, &*result.b}) {
            pose->curves.clear();
            pose->hold = false;
            pose->supportInertia = 0;
        }
        result.b = playbackPose(b, {*result.a, *result.b}, 0, weight);
        result.from = result.to;
        return result;
    }
    result.weight = weight;
    return result;
}
QList<V> StageTrack::jointsAt(float frame) const {
    const auto &rest = take(clipAt(frame)).rest;
    if (!visible || frame < clips.first().start || rest.empty())
        return {};
    const auto world = placeAt(frame).matrix();
    const auto blend = blendAt(frame);
    const auto joint = [](const Take &t, const std::optional<Pose> &pose, int j) {
        return pose ? pose->skin[j].map(t.rest[j]) : t.rest[j];
    };
    QList<V> result;
    for (int j = 0; j < rest.size(); ++j) {
        V point = joint(*blend.to, blend.b, j);
        if (blend.weight < 1)
            point = point * blend.weight + joint(*blend.from, blend.a, j) * (1 - blend.weight);
        result << world.map(point);
    }
    return result;
}
void StageTrack::draw(Scene &out, float frame, int index) const {
    if (!visible || frame < clips.first().start)
        return;
    const auto blend = blendAt(frame);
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
        if (blend.a || blend.b) {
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
    const auto place = [&](const Job &job, int j, const Take &t, const std::optional<Pose> &pose, V &point, V &n) {
        const auto &base = geometry.at(job.mesh);
        point = base.points.at(j);
        if (job.normals)
            n = base.normals.at(j);
        if (!pose)
            return;
        const auto &skin = t.skins.at(job.mesh).at(j);
        point = SkinPoint{point, skin}.position(*pose);
        if (!job.normals)
            return;
        const V normal = n + skin.normalDelta * pose->shapeWeights[int(skin.shape.w())];
        n = {};
        if (skin.weights[0] == 255)
            n = pose->skin[skin.joints[0]].mapVector(normal);
        else if (pose->dualMix)
            n = pose->transform(skin).mapVector(normal);
        else
            for (int k = 0; k < 4; ++k)
                if (skin.weights[k])
                    n += pose->skin[skin.joints[k]].mapVector(normal) * skin.weights[k];
        n.normalize();
    };
    // Every vertex is independent, so a dense character is posed on all cores.
    QtConcurrent::blockingMap(jobs, [&](const Job &job) {
        for (int j = job.from; j < job.to; ++j) {
            V point, normal;
            place(job, j, *blend.to, blend.b, point, normal);
            if (blend.weight < 1) {
                V before, side;
                place(job, j, *blend.from, blend.a, before, side);
                point = point * blend.weight + before * (1 - blend.weight);
                normal = (normal * blend.weight + side * (1 - blend.weight)).normalized();
            }
            job.points[j] = point;
            if (job.normals)
                job.normals[j] = normal;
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
        A parts;
        for (const auto &c : t.clips)
            parts << J{{"clip", c.id}, {"start", c.start}, {"blend", c.blend}, {"speed", c.speed}, {"loop", c.loop}};
        list << J{{"source", dir.relativeFilePath(t.file)},
                  {"clips", parts},
                  {"visible", t.visible},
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
        // Scenes from before tracks had several clips describe the only one in the track itself.
        const auto parts = obj.contains("clips") ? obj["clips"].toArray() : A{obj};
        require(!parts.empty(), "Missing clips");
        for (int i = 0; i < parts.size(); ++i) {
            const auto part = parts.at(i).toObject();
            if (i)
                track.clips << StageClip{track.clips.first().id};
            auto &c = track.clips.last();
            c.start = part["start"].toInt(-1);
            c.blend = part["blend"].toInt();
            c.speed = part["speed"].toDouble(1);
            c.loop = part["loop"].toBool();
            require(c.start >= 0 && c.start < limit && c.blend >= 0 && c.blend <= limit, "Invalid start frame");
            require(c.speed >= .1f && c.speed <= 4, "Invalid clip speed");
            const auto *before = i ? &track.clips.at(i - 1) : nullptr;
            require(before ? c.start >= before->start + std::max(before->blend, 1) : !c.blend, "Overlapping clips");
            // Names from before the list of motions was reduced.
            auto id = part["clip"].toString();
            if (id == "Clip · Correr")
                id = "Run";
            if (track.motions().contains(id))
                track.select(i, id);
        }
        result.tracks << std::move(track);
    }
    return result;
}
} // namespace deylam
