#include "animation/motion.h"
#include "wardrobe/wardrobe.h"
#include "appearance/celestial.h"
#include "anatomy/anatomy.h"
#include <QJsonDocument>
#include <QSaveFile>
#include <bit>

namespace deylam {
namespace {
// glTF 2.0 with one shared skin. Preserve the same vertex order, joint IDs
// and normalized byte weights as the Vulkan input.
struct Glb {
    QByteArray bin;
    A views, accessors, nodes, meshes, materials, roots;
    struct Take {
        QString name;
        A channels, samplers;
        int clock = -1;
        QList<std::array<float, shapeCount>> factors;
    };
    QList<Take> takes;
    template <class T> int view(const QList<T> &data, int target = 0) {
        static_assert(std::endian::native == std::endian::little);
        auto size = data.size() * qsizetype(sizeof(T));
        while (bin.size() % 4)
            bin.append(char(0));
        J item{{"buffer", 0}, {"byteOffset", bin.size()}, {"byteLength", size}};
        if (target)
            item["target"] = target;
        views.append(item);
        bin.append(reinterpret_cast<const char *>(data.constData()), size);
        return views.size() - 1;
    }
    template <class T>
    int stream(const QList<T> &data, QString type, int components, int componentType = 5126,
               J extra = {}, int target = 0) {
        extra["bufferView"] = view(data, target);
        extra["componentType"] = componentType;
        extra["count"] = data.size() / components;
        extra["type"] = type;
        accessors.append(extra);
        return accessors.size() - 1;
    }
    void morphs(const QList<Skin> &weights, J &mesh, J &primitive) {
        if (std::ranges::all_of(takes, [](const Take &take) { return take.factors.empty(); }))
            return;
        A targets, names, rest;
        QList<int> active;
        for (int id = 0; id < shapeCount; ++id) {
            QList<quint32> indices;
            QList<float> positions, normals;
            V lo, hi;
            for (int i = 0; i < weights.size(); ++i) {
                const auto &w = weights[i];
                if (int(w.shape.w()) != id || w.shape.toVector3D().isNull())
                    continue;
                indices << i;
                for (int axis = 0; axis < 3; ++axis) {
                    positions << w.shape[axis];
                    normals << w.normalDelta[axis];
                    lo[axis] = std::min(lo[axis], w.shape[axis]);
                    hi[axis] = std::max(hi[axis], w.shape[axis]);
                }
            }
            if (indices.empty())
                continue;
            // Accessors without a base view are zero away from the joint.
            const int ids = view(indices);
            auto sparse = [&](const QList<float> &data, J item = J{}) {
                item["type"] = "VEC3";
                item["componentType"] = 5126;
                item["count"] = weights.size();
                item["sparse"] = J{{"count", indices.size()},
                                   {"indices", J{{"bufferView", ids}, {"componentType", 5125}}},
                                   {"values", J{{"bufferView", view(data)}}}};
                accessors.append(item);
                return int(accessors.size() - 1);
            };
            targets.append(J{{"POSITION", sparse(positions, {{"min", arr(lo)}, {"max", arr(hi)}})},
                             {"NORMAL", sparse(normals)}});
            names.append(QString(correctiveRegions[id / 2]) + (id % 2 ? ".R" : ".L"));
            rest.append(0);
            active << id;
        }
        if (active.isEmpty())
            return;
        mesh["weights"] = rest;
        mesh["extras"] = J{{"targetNames", names}};
        primitive["targets"] = targets;
        for (auto &take : takes) {
            QList<float> output;
            for (const auto &frame : std::as_const(take.factors))
                for (int i : std::as_const(active))
                    output << frame[i];
            take.channels.append(J{{"sampler", take.samplers.size()},
                                   {"target", J{{"node", nodes.size()}, {"path", "weights"}}}});
            take.samplers.append(J{{"input", take.clock},
                                   {"output", stream(output, "SCALAR", 1)},
                                   {"interpolation", "LINEAR"}});
        }
    }
    void geometry(const Scene &s, const Mesh &m, const Rig &rig, const WardrobeBinding &fit) {
        auto weights = fit.skin(rig, m);
        QList<float> points, normals;
        QList<quint8> ids, influences;
        QList<quint32> indices;
        V lo(1e9, 1e9, 1e9), hi = -lo;
        auto transform = m.transform.matrix(), normal = transform.inverted().transposed();
        for (int i = 0; i < m.points.size(); i++) {
            V p = transform.map(m.points[i]), n = normal.mapVector(m.normals[i]).normalized();
            if (n.isNull())
                n = V(0, 1, 0);
            for (int k = 0; k < 3; k++) {
                points << p[k];
                normals << n[k];
                lo[k] = std::min(lo[k], p[k]);
                hi[k] = std::max(hi[k], p[k]);
            }
            for (int k = 0; k < 4; k++) {
                ids << (weights.at(i).weights[k] ? weights.at(i).joints[k] : 0);
                influences << weights.at(i).weights[k];
            }
        }
        for (int f = 0; f < m.faces.size(); ++f) {
            if (&m == &s.meshes.first() && fit.hides(f))
                continue;
            const auto &face = m.faces.at(f);
            for (int i = 2; i < face.size(); i++)
                indices << face[0] << face[i - 1] << face[i];
        }
        J attributes{
            {"POSITION", stream(points, "VEC3", 3, 5126, {{"min", arr(lo)}, {"max", arr(hi)}}, 34962)},
            {"NORMAL", stream(normals, "VEC3", 3, 5126, {}, 34962)},
            {"JOINTS_0", stream(ids, "VEC4", 4, 5121, {}, 34962)},
            {"WEIGHTS_0", stream(influences, "VEC4", 4, 5121, {{"normalized", true}}, 34962)}};
        auto finish = surface(s, m);
        bool cel = s.celestial.value("enabled").toBool();
        QColor c = cel ? finish.color : m.color;
        // glTF baseColorFactor is linear RGB.
        auto linear = [](double x) {
            return x <= .04045 ? x / 12.92 : std::pow((x + .055) / 1.055, 2.4);
        };
        double r = linear(c.redF()), g = linear(c.greenF()), b = linear(c.blueF()),
               e = cel ? finish.emission * .01 : 0;
        const double opacity = cel ? exportOpacity(finish.role) : 1;
        J pbr{{"baseColorFactor", A{r, g, b, opacity}},
              {"metallicFactor", cel && (finish.role == 3 || finish.role == polishedRole) ? 1 : 0},
              {"roughnessFactor", cel ? 1 - .009 * finish.shine : 1}};
        J primitive{{"attributes", attributes},
                    {"indices", stream(indices, "SCALAR", 1, 5125, {}, 34963)},
                    {"material", materials.size()}};
        J material{{"name", m.name + "." + finishes.at(finish.role)},
                   {"pbrMetallicRoughness", pbr},
                   {"emissiveFactor", A{r * e, g * e, b * e}},
                   {"doubleSided", true}};
        if (opacity < 1)
            material["alphaMode"] = "BLEND";
        materials.append(material);
        J mesh{{"name", m.name}};
        morphs(weights, mesh, primitive);
        roots.append(nodes.size());
        nodes.append(J{{"name", m.name}, {"mesh", meshes.size()}, {"skin", 0}});
        mesh["primitives"] = A{primitive};
        meshes.append(mesh);
    }
    static V restOffset(const Rig &rig, int joint) {
        return rig.jointPosition(joint) - (joint == Hips ? V() : rig.jointPosition(rig.driverParent(joint)));
    }
    J joints(const Rig &rig) {
        A joints;
        QList<float> matrices;
        roots.append(Hips);
        const int count = rig.jointCount();
        for (int i = 0; i < count; i++) {
            const V rest = restOffset(rig, i);
            const QString name = i >= rig.clothStart()
                                     ? QString("Cloth.%1.%2")
                                           .arg((i - rig.clothStart()) % rig.clothWidth() + 1)
                                           .arg((i - rig.clothStart()) / rig.clothWidth() + 1)
                                     : paletteName(i);
            J joint{{"name", name}, {"translation", arr(rest)}};
            A children;
            for (int k = 0; k < count; k++)
                if (rig.driverParent(k) == i)
                    children.append(k);
            if (!children.empty())
                joint["children"] = children;
            nodes.append(joint);
            joints.append(i);
            QMatrix4x4 inverse;
            inverse.translate(-rig.jointPosition(i));
            for (int k = 0; k < 16; k++)
                matrices << inverse.constData()[k];
        }
        for (int d = 0; d < int(rig.tips.size()); ++d) {
            int distal = tipParent(d);
            auto parent = nodes.at(distal).toObject();
            parent["children"] = A{nodes.size()};
            nodes[distal] = parent;
            nodes.append(J{{"name", boneNames.at(distal) + ".Tip"},
                           {"translation", arr(rig.tips[d] - rig[distal])}});
        }
        return {{"joints", joints},
                {"skeleton", Hips},
                {"inverseBindMatrices", stream(matrices, "MAT4", 16)}};
    }
    void animation(const Rig &rig, const Motion &motion, const QString &name) {
        Take take{name, {}, {}, -1, {}};
        auto &[label, channels, samplers, clockInput, factors] = take;
        auto poses = sampleClip(rig, motion);
        // Subframe tangent edits must survive export even between adjacent keys.
        const bool layerCurves = motion.layer.source && motion.layer.amount &&
                                 !motion.layer.source->tangents.empty();
        const bool smoothContact =
            std::ranges::any_of(poses, [](const Pose &p) { return p.supportInertia > 0; });
        const int density = motion.tangents.empty() && !layerCurves && !smoothContact ? 1 : 4;
        if (density > 1) {
            QList<Pose> dense;
            dense.reserve(poses.size() * density);
            for (int i = 0; i < poses.size(); ++i)
                for (int k = 0; k < density; ++k)
                    dense << playbackPose(rig, poses, i, float(k) / density);
            poses.swap(dense);
        }
        const int end = poses.size() - (poses.last().hold ? density : 0);
        QList<float> times;
        for (int i = 0; i <= end; i++)
            times << float(i) / (motionFps * density);
        int input = stream(times, "SCALAR", 1, 5126, {{"min", A{0}}, {"max", A{times.last()}}});
        clockInput = input;
        if (rig.correctives != CorrectiveAmounts{}) {
            for (int i = 0; i <= end; i++)
                factors.append(poses.at(i % poses.size()).shapeWeights);
        }
        auto channel = [&](int bone, QString path, int output, int clock = -1) {
            channels.append(
                J{{"sampler", samplers.size()}, {"target", J{{"node", bone}, {"path", path}}}});
            samplers.append(J{
                {"input", clock < 0 ? input : clock}, {"output", output}, {"interpolation", "LINEAR"}});
        };
        const int count = rig.jointCount();
        for (int i = 0; i < count; i++) {
            const V rest = restOffset(rig, i);
            QList<float> rotations, positions;
            for (int k = 0; k <= end; k++) {
                auto &pose = poses.at(k % poses.size());
                auto q = pose.rotations[i].normalized();
                rotations << q.x() << q.y() << q.z() << q.scalar();
                if (i == Hips || muscleChannel(i) || i >= rig.clothStart()) {
                    V p = rest + pose.translation(rig, i);
                    positions << p.x() << p.y() << p.z();
                }
            }
            channel(i, "rotation", stream(rotations, "VEC4", 4));
            if (i == Hips && (motion.rig.ground || motion.rootMotion)) {
                // Densify only the corrected root; rotations retain their original key times.
                const int rate = 4 / density;
                QList<float> ticks;
                positions.clear();
                for (int k = 0; k <= end * rate; ++k) {
                    auto pose =
                        playbackPose(rig, poses, (k / rate) % poses.size(), float(k % rate) / rate);
                    auto root = rest + pose.offset;
                    // Use elapsed time for the duplicate last key, not wrapped phase.
                    if (motion.rootMotion)
                        root += V(0, 0, k == poses.size() * rate
                                            ? poses.last().distance + poses.last().travel / density
                                            : pose.distance);
                    positions << root.x() << root.y() << root.z();
                    ticks << float(k) / (motionFps * rate * density);
                }
                int clock = stream(ticks, "SCALAR", 1, 5126, {{"min", A{0}}, {"max", A{ticks.last()}}});
                channel(i, "translation", stream(positions, "VEC3", 3), clock);
            } else if (i == Hips || muscleChannel(i) || i >= rig.clothStart())
                channel(i, "translation", stream(positions, "VEC3", 3));
        }
        takes.append(take);
    }
    void write(QString path, J skin) {
        A animations;
        for (const auto &take : std::as_const(takes))
            animations.append(J{{"name", take.name}, {"channels", take.channels}, {"samplers", take.samplers}});
        J doc{{"asset", J{{"version", "2.0"}, {"generator", "Deylam Genesis " GENESIS_VERSION}}},
              {"scene", 0},
              {"scenes", A{J{{"nodes", roots}}}},
              {"nodes", nodes},
              {"meshes", meshes},
              {"materials", materials},
              {"skins", A{skin}},
              {"animations", animations},
              {"accessors", accessors},
              {"bufferViews", views},
              {"buffers", A{J{{"byteLength", bin.size()}}}}};
        auto json = QJsonDocument(doc).toJson(QJsonDocument::Compact);
        while (json.size() % 4)
            json.append(' ');
        QSaveFile file(path);
        require(file.open(QIODevice::WriteOnly), file.errorString());
        QDataStream out(&file);
        out.setByteOrder(QDataStream::LittleEndian);
        out << quint32(0x46546c67) << quint32(2) << quint32(28 + json.size() + bin.size())
            << quint32(json.size()) << quint32(0x4e4f534a);
        out.writeRawData(json.constData(), json.size());
        out << quint32(bin.size()) << quint32(0x004e4942);
        out.writeRawData(bin.constData(), bin.size());
        require(out.status() == QDataStream::Ok && file.commit(), "Error al escribir GLB animado");
    }
};
} // namespace
QStringList exportMotion(const Scene &source, QString path, bool all) {
    const auto s = characterPreview(source);
    require(path.endsWith(".glb", Qt::CaseInsensitive), "Motion exporta en .glb");
    auto rig = skeleton(s);
    Glb file;
    const auto skin = file.joints(rig);
    QStringList names{s.clipName.isEmpty() ? s.motion.clip : s.clipName};
    file.animation(rig, s.motion, names.first());
    for (auto it = s.clips.cbegin(); all && it != s.clips.cend(); ++it) {
        if (it.key() == s.clipName || !duration(it.value()))
            continue;
        auto name = it.key();
        for (int copy = 2; names.contains(name); ++copy)
            name = QString("%1 %2").arg(it.key()).arg(copy);
        file.animation(rig, it.value(), name);
        names << name;
    }
    WardrobeBinding fit(source, s.meshes.first(), &rig);
    for (auto &mesh : s.meshes)
        if (mesh.visible)
            file.geometry(s, mesh, rig, fit);
    require(!file.meshes.empty(), "No hay mallas visibles");
    file.write(path, skin);
    return names;
}
} // namespace deylam
