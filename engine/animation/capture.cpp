#include "animation/capture.h"

namespace deylam {
void sampleCapture(Pose &p, const Motion &m, int frame) {
    const auto &take = m.capture;
    const int last = take.root.size() - 1;
    const float f = float(frame * last) / (duration(m) - 1);
    const int a = int(f), b = std::min(a + 1, last);
    p.hold = frame + 1 == duration(m);
    p.offset = take.root[a] + (take.root[b] - take.root[a]) * (f - a);
    if (take.inPlace) {
        p.offset.setX(0);
        p.offset.setZ(0);
    }
    for (auto it = take.rotations.cbegin(); it != take.rotations.cend(); ++it)
        p.rotations[it.key()] = QQuaternion::slerp(it->at(a), it->at(b), f - a);
}
J captureData(const Capture &take) {
    A root;
    for (V v : take.root)
        root.append(arr(v));
    J tracks;
    for (auto it = take.rotations.cbegin(); it != take.rotations.cend(); ++it) {
        A frames;
        for (auto q : *it)
            frames.append(A{q.scalar(), q.x(), q.y(), q.z()});
        tracks[boneNames.at(it.key())] = frames;
    }
    return {{"name", take.name},
            {"sourceFps", take.sourceFps},
            {"inPlace", take.inPlace},
            {"root", root},
            {"rotations", tracks}};
}
Capture readCapture(const J &data) {
    Capture take;
    take.name = data["name"].toString();
    take.sourceFps = data["sourceFps"].toDouble();
    require(take.name.size() <= 255 && !take.name.isEmpty() && take.sourceFps >= 1 &&
                take.sourceFps <= 1000 && data["inPlace"].isBool(),
            "Cabecera BVH inválida");
    take.inPlace = data["inPlace"].toBool();
    const auto root = data["root"].toArray();
    require(root.size() >= 12 && root.size() <= 600, "Duración de captura inválida");
    for (auto value : root) {
        auto point = vec(value);
        require(point.length() <= 1000, "Desplazamiento BVH fuera de rango");
        take.root << point;
    }
    const auto tracks = data["rotations"].toObject();
    require(tracks.contains("Hips") && tracks.size() >= 2 && tracks.size() <= JointCount,
            "Faltan pistas de captura");
    for (auto it = tracks.constBegin(); it != tracks.constEnd(); ++it) {
        const int joint = boneNames.indexOf(it.key());
        auto samples = it->toArray();
        require(joint >= 0 && samples.size() == root.size(), "Pista de captura inválida");
        auto &out = take.rotations[joint];
        for (auto k : samples) {
            auto a = k.toArray();
            require(a.size() == 4, "Giro de captura incompleto");
            QQuaternion q(a[0].toDouble(2), a[1].toDouble(2), a[2].toDouble(2), a[3].toDouble(2));
            require(std::abs(q.lengthSquared() - 1) < .0001f, "Cuaternión de captura inválido");
            out << q;
        }
    }
    return take;
}
} // namespace deylam
