#include "handvolume.h"
#include "master.h"
#include "feet.h"
#include <algorithm>
namespace deylam {
HandSection HandVolume::Surface::section(float distance) const {
    HandSection result;
    for (auto ids : triangles) {
        QPointF hits[2];
        int count = 0;
        for (int j = 0; j < 3; ++j) {
            const auto &a = points[ids[j]], &b = points[ids[(j + 1) % 3]];
            // Half-open intervals also cover cuts exactly through a vertex.
            if ((a.y() < distance) == (b.y() < distance))
                continue;
            V p = a + (b - a) * ((distance - a.y()) / (b.y() - a.y()));
            hits[count++] = {p.x(), -p.z()};
        }
        if (count != 2 || hits[0] == hits[1])
            continue;
        if (result.lines.empty())
            result.bounds = QRectF(hits[0], hits[1]).normalized();
        for (auto p : hits) {
            auto &r = result.bounds;
            r.setCoords(std::min(r.left(), p.x()), std::min(r.top(), p.y()), std::max(r.right(), p.x()),
                        std::max(r.bottom(), p.y()));
        }
        result.lines.append(QLineF(hits[0], hits[1]));
    }
    return result;
}

V HandVolume::world(QPointF p, float distance) const {
    return wrist + (across * p.x() + reach * distance - dorsal * p.y()) * .001f;
}

HandVolume handVolume(const Scene &study, bool left, int test, bool foot) {
    require(motionReady(study) && study.meshes.size() == 1 &&
                (foot ? test >= 0 && test < legTests.size() : handTests.contains(armTests.value(test))),
            "Se necesita una extremidad nativa y una pose de prueba válida");
    const auto &m = study.meshes.first();
    const auto rig = skeleton(study);
    const auto pose = test ? (foot ? legTestPose(rig, test) : armTestPose(rig, test)) : Pose{};
    const auto weights = test ? bindSkin(rig, m) : QList<Skin>{};
    const auto matrix = m.transform.matrix();
    const auto &digits = fingerMap(m);
    auto mask = foot ? footMask(m, study.anatomy.detailLevel, "feet", left, true)
                     : handMask(m, study.anatomy.detailLevel, "hands", left, true);
    auto wrists = foot ? mask : handMask(m, study.anatomy.detailLevel, "wrists", left, true);
    HandVolume volume;
    for (bool side : {left, !left}) {
        auto &surface = side == left ? volume.active : volume.opposite;
        const int joint = foot ? (side ? FootL : FootR) : (side ? HandL : HandR);
        const auto &motion = pose.skin[joint];
        auto frame = foot ? footFrame(rig, side, 0) : handFrame(rig, side, 0);
        V reach = frame.orientation * V(0, 1, 0), dorsal = frame.orientation * V(0, 0, 1);
        V across = foot ? V(side ? 1 : -1, 0, 0) : handFrame(rig, side, 3).orientation * V(0, 0, 1);
        auto local = [&](V p) {
            return V(V::dotProduct(p, across), V::dotProduct(p, reach), V::dotProduct(p, dorsal)) * 1000;
        };
        const auto inverse = motion.inverted();
        QList<int> indices(m.points.size(), -1);
        float heel = 0;
        for (int i = 0; i < m.points.size(); ++i) {
            if ((!mask[i] && !wrists[i]) || (m.points[i].x() > 0) != side)
                continue;
            V point = matrix.map(m.points[i]);
            auto neutral = local(point - rig[joint]);
            if (foot)
                heel = std::min(heel, neutral.y());
            if (side == left) {
                volume.rest.points << neutral;
                if (foot || digits[i].digit == (side ? 2 : 7))
                    volume.length = std::max(volume.length, neutral.y());
            }
            indices[i] = surface.points.size();
            if (test) {
                V deformed;
                for (int j = 0; j < 4; ++j)
                    deformed +=
                        pose.skin[weights[i].joints[j]].map(point) * (weights[i].weights[j] / 255.f);
                surface.points << local(inverse.map(deformed) - rig[joint]);
            } else
                surface.points << neutral;
        }
        if (foot) {
            // Use each heel as longitudinal origin, in the neutral bone frame.
            for (auto &p : surface.points)
                p.setY(p.y() - heel);
            if (side == left)
                for (auto &p : volume.rest.points)
                    p.setY(p.y() - heel);
        }
        for (const auto &f : m.faces) {
            if (indices[f.first()] < 0 ||
                std::any_of(f.begin(), f.end(), [&](int i) { return indices[i] < 0; }))
                continue;
            for (int j = 2; j < f.size(); ++j)
                surface.triangles.append({indices[f[0]], indices[f[j - 1]], indices[f[j]]});
        }
        if (side != left)
            continue;
        volume.indices = std::move(indices);
        volume.rest.triangles = surface.triangles;
        volume.wrist = motion.map(rig[joint] + reach * (heel * .001f));
        volume.length -= heel;
        volume.across = motion.mapVector(across);
        volume.reach = motion.mapVector(reach);
        volume.dorsal = motion.mapVector(dorsal);
        for (int i = 0; i < 4; ++i) {
            if (foot) {
                auto dir = std::array{volume.reach - volume.across + volume.dorsal,
                                      volume.reach + volume.across + volume.dorsal, volume.reach,
                                      -volume.reach}[i];
                volume.cameras[i] = {motion.map(frame.center),
                                     QQuaternion::fromDirection(dir, volume.dorsal),
                                     frame.span * (i < 2 ? 1.f : footEndScale)};
                continue;
            }
            const auto palm = -volume.dorsal;
            auto direction = std::array{palm - volume.across, palm + volume.across, volume.reach,
                                        volume.reach + palm}[i]
                                 .normalized();
            auto up = i < 2 ? volume.reach : i == 2 ? volume.dorsal : (volume.reach - palm).normalized();
            auto center = motion.map(frame.center) +
                          palm * (frame.span * (armTests.at(test) == "grip" ? .11f : .04f));
            volume.cameras[i] = {center, QQuaternion::fromDirection(direction, up),
                                 frame.span * (i == 2 ? .58f : .94f)};
        }
    }
    require(volume.length > 0, "No se encontró la extremidad");
    return volume;
}
} // namespace deylam
