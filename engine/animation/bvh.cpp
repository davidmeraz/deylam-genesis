#include "animation/capture.h"
#include <QFile>
#include <algorithm>
#include <array>
#include <cctype>

namespace deylam {
namespace {
struct Node {
    QString name;
    int parent = -1;
    V rest;
    QList<int> channels;
    V firstPosition;
};

// Keep the token cursor in the file buffer. Large takes need neither a
// string per number nor a second, full set of source poses in memory.
class Reader {
    QByteArray bytes;
    qsizetype cursor = 0;
    QByteArrayView token() {
        while (cursor < bytes.size() && std::isspace(static_cast<unsigned char>(bytes.at(cursor))))
            ++cursor;
        auto start = cursor;
        while (cursor < bytes.size()) {
            auto c = bytes.at(cursor);
            if (std::isspace(static_cast<unsigned char>(c)))
                break;
            if (c == '{' || c == '}') {
                if (cursor == start)
                    ++cursor;
                break;
            }
            ++cursor;
        }
        require(cursor - start <= 255, "Token BVH demasiado largo");
        return QByteArrayView(bytes).sliced(start, cursor - start);
    }
    void expect(QByteArrayView word) {
        auto value = token();
        require(value == word, "Se esperaba " + QString::fromUtf8(word) + " en el BVH");
    }
    void label(QByteArrayView word) {
        auto value = token();
        if (value == word)
            expect(":");
        else
            require(value.endsWith(':') && value.chopped(1) == word, "Etiqueta BVH inválida");
    }
    int count(int lo, int hi) {
        bool valid;
        int n = token().toInt(&valid);
        require(valid && n >= lo && n <= hi, "Cantidad fuera de rango en BVH");
        return n;
    }
    V offset() {
        expect("OFFSET");
        return {number(), number(), number()};
    }
    void joint(int parent, int depth) {
        require(depth < 64 && nodes.size() < 256, "Jerarquía BVH demasiado grande");
        auto name = QString::fromUtf8(token());
        require(!name.isEmpty() && !names.contains(name), "Hueso BVH vacío o repetido");
        expect("{");
        Node node;
        node.parent = parent;
        node.name = name;
        node.rest = offset() + (parent < 0 ? V{} : nodes[parent].rest);
        expect("CHANNELS");
        const int n = count(0, 6);
        for (int i = 0; i < n; ++i) {
            const auto c = token();
            int axis = c.isEmpty() ? -1 : QByteArrayView("XYZ").indexOf(c.front());
            require(axis >= 0 && (c.sliced(1) == "position" || c.sliced(1) == "rotation"),
                    "Canal BVH inválido");
            int id = axis + (c.sliced(1) == "rotation" ? 3 : 0);
            require(!node.channels.contains(id), "Canal BVH duplicado");
            node.channels << id;
            ++channels;
        }
        const int index = nodes.size();
        names.insert(name, index);
        nodes << node;
        while (true) {
            const auto child = token();
            if (child == "}")
                break;
            if (child == "JOINT")
                joint(index, depth + 1);
            else {
                require(child == "End", "Jerarquía BVH incompleta");
                expect("Site");
                expect("{");
                offset();
                expect("}");
            }
        }
    }

  public:
    QList<Node> nodes;
    QMap<QString, int> names;
    int frames = 0, channels = 0;
    double seconds = 0;
    float number() {
        bool valid;
        float v = token().toFloat(&valid);
        require(valid && std::abs(v) < 1.e6f, "Número inválido o truncado en BVH");
        return v;
    }
    explicit Reader(const QString &path) {
        constexpr int bound = 32 * 1024 * 1024;
        QFile file(path);
        require(QFileInfo(path).isFile() && file.open(QIODevice::ReadOnly) && file.size() <= bound,
                "No se puede abrir el BVH o supera 32 MiB");
        bytes = file.read(bound + 1);
        require(bytes.size() <= bound && !bytes.contains('\0'), "BVH binario o demasiado grande");
        if (bytes.startsWith("\xef\xbb\xbf"))
            cursor = 3;
        expect("HIERARCHY");
        expect("ROOT");
        joint(-1, 0);
        expect("MOTION");
        label("Frames");
        frames = count(2, 100000);
        expect("Frame");
        label("Time");
        bool valid;
        seconds = token().toDouble(&valid);
        require(valid && seconds >= .001 && seconds <= 1 && channels > 0 &&
                    qint64(frames) * channels <= 12000000,
                "Tiempo o número de muestras BVH fuera de rango");
    }
    void finish() { require(token().isEmpty(), "Sobran muestras en el BVH"); }
};

QString norm(QString s) {
    s = s.section(':', -1).toLower();
    s.remove('_').remove('-').remove('.');
    if (s.startsWith("mixamorig"))
        s.remove(0, 9);
    return s;
}
int alias(QString name) {
    const QString code = norm(name);
    for (int j = 0; j < JointCount; ++j)
        if (norm(boneNames[j]) == code)
            return j;
    static const QMap<QString, int> core{{"hip", Hips},        {"pelvis", Hips},      {"root", Hips},
                                         {"lowerback", Spine}, {"spine0", Spine},     {"abdomen", Spine},
                                         {"spine1", Chest},    {"spine2", Chest},     {"spine3", Chest},
                                         {"chest2", Chest},    {"upperchest", Chest}, {"neck1", Neck},
                                         {"neck01", Neck},     {"head1", Head}};
    if (core.contains(code))
        return core[code];
    for (bool left : {true, false}) {
        const QString side = left ? "left" : "right", letter = left ? "l" : "r";
        if (!code.startsWith(letter))
            continue;
        auto part = code.mid(code.startsWith(side) ? side.size() : 1);
        static const QMap<QString, int> limbs{
            {"clavicle", ClavicleL}, {"collar", ClavicleL},  {"shoulder", ClavicleL},
            {"arm", ArmL},           {"upperarm", ArmL},     {"forearm", ElbowL},
            {"lowerarm", ElbowL},    {"elbow", ElbowL},      {"hand", HandL},
            {"wrist", HandL},        {"upleg", ThighL},      {"upperleg", ThighL},
            {"thigh", ThighL},       {"leg", KneeL},         {"lowerleg", KneeL},
            {"shin", KneeL},         {"knee", KneeL},        {"foot", FootL},
            {"ankle", FootL},        {"toebase", ForefootL}, {"toe", ForefootL},
            {"toes", ForefootL}};
        if (limbs.contains(part)) {
            int id = limbs[part];
            if (left)
                return id;
            return id == ClavicleL || id == ForefootL ? id + 1 : id + 3;
        }
        if (part.startsWith("hand"))
            part.remove(0, 4);
        for (int d = 0; d < 5; ++d) {
            const auto digit = QStringList{"thumb", "index", "middle", "ring", "pinky"}[d];
            for (int k = 1; k <= 3; ++k)
                if (part == digit + QString::number(k) ||
                    (d == 4 && part == "little" + QString::number(k)))
                    return fingerJoint((left ? 0 : 5) + d, k - 1);
        }
    }
    return -1;
}
using Mapping = QMap<int, int>;
Mapping match(const Reader &file, const J &command) {
    require(!command.contains("mapping") || command["mapping"].isObject(), "mapping debe ser un objeto");
    const auto overrides = command["mapping"].toObject();
    Mapping map;
    QSet<int> used;
    for (auto it = overrides.begin(); it != overrides.end(); ++it) {
        const int joint = boneNames.indexOf(it.key()), source = file.names.value(it->toString(), -1);
        require(joint >= 0 && source >= 0 && !used.contains(source),
                "Correspondencia BVH inválida o repetida");
        map.insert(joint, source);
        used.insert(source);
    }
    for (int i = 0; i < file.nodes.size(); ++i) {
        if (used.contains(i))
            continue;
        int joint = alias(file.nodes[i].name);
        if (joint < 0 || overrides.contains(boneNames[joint]))
            continue;
        // Retain the topmost chest track in long chains (Spine1, Spine2…).
        // Its world orientation includes all intermediate rotations.
        if (!map.contains(joint) || joint == Chest || norm(file.nodes[i].name) == "hips")
            map.insert(joint, i);
    }
    if (!map.contains(Hips) && !used.contains(0))
        map.insert(Hips, 0);
    require(map.contains(Hips) && map.size() >= 2, "Asigna Hips y al menos otro hueso compatible");
    return map;
}
struct Retarget {
    QQuaternion basis;
    float scale = 1;
    std::array<QQuaternion, JointCount> align;
    Retarget(const Reader &file, const Mapping &map, const Rig &rig, const J &cmd) {
        QString up = cmd.value("up").toString("Y");
        require((!cmd.contains("up") || cmd["up"].isString()) && (up == "Y" || up == "Z"),
                "Usa Y o Z como eje vertical");
        if (up == "Z")
            basis = QQuaternion::fromAxisAndAngle(1, 0, 0, -90);
        auto direction = [&](int a, int b) -> V {
            return basis.rotatedVector(file.nodes[map[b]].rest - file.nodes[map[a]].rest);
        };
        for (auto pair : {std::pair{ArmR, ArmL}, std::pair{ThighR, ThighL}, std::pair{Hips, ArmL},
                          std::pair{ArmR, Hips}}) {
            if (!map.contains(pair.first) || !map.contains(pair.second))
                continue;
            auto v = direction(pair.first, pair.second);
            if (std::abs(v.x()) <= .001f)
                continue;
            if (v.x() < 0)
                basis = QQuaternion::fromAxisAndAngle(0, 1, 0, 180) * basis;
            break;
        }
        float src = 0, dst = 0;
        for (int root : {ThighL, ThighR, ArmL, ArmR}) {
            for (int j = root; j < root + 2; ++j) {
                if (!map.contains(j) || !map.contains(j + 1))
                    continue;
                const auto rest = direction(j, j + 1), target = rig[j + 1] - rig[j];
                if (rest.length() < 1.e-5f)
                    continue;
                src += rest.length();
                dst += target.length();
                align[j] = QQuaternion::rotationTo(target, rest);
                if (j == root + 1)
                    align[j + 1] = align[j];
            }
        }
        for (int foot : {FootL, FootR}) {
            int end = foot == FootL ? ForefootL : ForefootR;
            if (map.contains(foot) && map.contains(end) && direction(foot, end).length() > .0001f)
                align[foot] = align[end] =
                    QQuaternion::rotationTo(rig[end] - rig[foot], direction(foot, end));
        }
        for (int d = 0; d < 10; ++d)
            for (int k = 0; k < 3; ++k)
                align[fingerJoint(d, k)] = align[d < 5 ? HandL : HandR];
        if (src < 1.e-5f) {
            for (int j : {Head, Neck, Chest, Spine, FootL, FootR}) {
                if (!map.contains(j))
                    continue;
                src = direction(Hips, j).length();
                dst = (rig[Hips] - rig[j]).length();
                if (src > 1.e-5f)
                    break;
            }
        }
        scale = cmd.contains("scale") ? cmd["scale"].toDouble(-1) : (src > 1.e-5f ? dst / src : 1.f);
        require(scale >= .000001f && scale <= 100, "Escala BVH inválida");
    }
};

struct Sample {
    V root;
    std::array<QQuaternion, JointCount> local;
};
Sample readSample(Reader &file, int index, const Mapping &map, const Retarget &target) {
    std::array<QQuaternion, 256> world;
    Sample result;
    for (int j = 0; j < file.nodes.size(); ++j) {
        auto &node = file.nodes[j];
        V pos;
        QQuaternion rotation;
        for (int channel : std::as_const(node.channels)) {
            float value = file.number();
            if (channel < 3)
                pos[channel] = value;
            else {
                V axis;
                axis[channel - 3] = 1;
                rotation *= QQuaternion::fromAxisAndAngle(axis, value);
            }
        }
        if (index == 0)
            node.firstPosition = pos;
        if (j == 0)
            result.root = target.basis.rotatedVector(pos) * target.scale;
        else
            require((pos - node.firstPosition).lengthSquared() < 1.e-8f,
                    "Hay traslación animada fuera de la raíz en " + node.name);
        world[j] = (j == 0 ? rotation : world[node.parent] * rotation).normalized();
    }
    std::array<QQuaternion, JointCount> posed;
    for (int j = 0; j < JointCount; ++j) {
        QQuaternion parent = j == Hips ? QQuaternion{} : posed[parentJoint[j]];
        if (!map.contains(j)) {
            posed[j] = parent;
            continue;
        }
        // Convert from the source bind directions in world space before
        // recovering local channels. Unmapped intermediate joints still turn.
        posed[j] =
            (target.basis * world[map[j]] * target.basis.conjugated() * target.align[j]).normalized();
        result.local[j] = (parent.conjugated() * posed[j]).normalized();
    }
    return result;
}
} // namespace

J importBvh(Scene &s, const J &cmd) {
    auto path = cmd["path"].toString();
    Reader file(path);
    const auto map = match(file, cmd);
    const Retarget target(file, map, skeleton(s), cmd);
    const int start = cmd.contains("first") ? cmd["first"].toInt(-1) : 0;
    const int end = cmd.contains("last") ? cmd["last"].toInt(-1) : file.frames - 1;
    require(start >= 0 && end > start && end < file.frames, "Tramo BVH inválido");
    int count = qRound((end - start) * file.seconds * motionFps) + 1;
    require(count <= 600, "La toma supera 600 cuadros. Elige un tramo con first y last.");
    count = std::max(count, 2);
    require(!cmd.contains("inPlace") || cmd["inPlace"].isBool(), "inPlace requiere un booleano");
    Motion m;
    m.clip = "capture";
    m.frames = std::max(count, 12);
    m.preserveVolume = true;
    m.dualQuaternion = s.motion.dualQuaternion;
    m.correctives = s.motion.correctives;
    m.rig = s.motion.rig;
    m.rig.ground = false;
    m.rig.balance = 0;
    m.physics = false;
    m.secondaryDynamics = true;
    m.interpolation = "flow";
    auto &take = m.capture;
    take.inPlace = cmd.value("inPlace").toBool(true);
    take.name = QFileInfo(path).fileName();
    take.sourceFps = 1 / file.seconds;
    Sample prev;
    V origin;
    int f = 0;
    for (int i = 0; i < file.frames; ++i) {
        auto current = readSample(file, i, map, target);
        if (i == start)
            origin = current.root;
        if (i > start && i <= end) {
            while (f < count && qint64(f) * (end - start) <= qint64(i - start) * (count - 1)) {
                float t =
                    float(qint64(f) * (end - start) - qint64(i - 1 - start) * (count - 1)) / (count - 1);
                auto v = prev.root - origin + (current.root - prev.root) * t;
                require(v.length() <= 1000, "Desplazamiento BVH excesivo");
                take.root << v;
                for (auto it = map.cbegin(); it != map.cend(); ++it) {
                    int j = it.key();
                    take.rotations[j]
                        << QQuaternion::slerp(prev.local[j], current.local[j], t).normalized();
                }
                ++f;
            }
        }
        prev = current;
    }
    file.finish();
    require(f == count, "Toma BVH incompleta");
    while (take.root.size() < m.frames) {
        take.root.append(V(take.root.last()));
        for (auto &track : take.rotations)
            track.append(QQuaternion(track.last()));
    }
    J mapping;
    for (auto it = map.cbegin(); it != map.cend(); ++it)
        mapping[boneNames.at(it.key())] = file.nodes.at(it.value()).name;
    s.motion = m;
    return {{"clip", m.clip},     {"frames", m.frames},    {"sourceFps", take.sourceFps},
            {"mapping", mapping}, {"scale", target.scale}, {"inPlace", take.inPlace}};
}
} // namespace deylam
